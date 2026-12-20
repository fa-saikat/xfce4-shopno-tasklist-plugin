/*
 * Copyright (C) 2026 FA Saikat
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 */

/*
 * With a compositor running, the X server draws every window on screen
 * into a pixmap of its own. This file keeps a reference to the pixmap of
 * each window, which costs nothing as the server has it anyway, and scales
 * it down on the server when an image is needed.
 *
 * The server drops its own reference when a window is minimized or on
 * another workspace. Ours keeps the last frame just long enough to take an
 * image of it, so there is no need to refresh images in the background.
 */

#include "config.h"

#include <cairo-xlib.h>
#include <gdk/gdkx.h>
#include <libxfce4windowing/xfw-x11.h>
#include <X11/Xatom.h>
#include <X11/extensions/Xcomposite.h>
#include <X11/extensions/Xdamage.h>

#include "shopno-tasks-capture.h"

/* At most this often: 15 frames a second */
#define FRAME_INTERVAL (G_USEC_PER_SEC / 15)

struct _ShopnoTasksCapture
{
  GObject          __parent__;

  Display         *display;

  /* The application's window, and the window manager's frame around it: the
   * child of the root window, which is what has a pixmap. The same window
   * if there is no frame. */
  Window           client;
  Window           frame;

  gboolean         mapped;
  Pixmap           pixmap;
  gint             frame_width;
  gint             frame_height;

  /* How many previews are showing the window */
  gint             live;
  Damage           damage;
  guint            frame_id;
  gint64           frame_time;

  cairo_surface_t *image;
  gint             width;
  gint             height;
};

enum
{
  CHANGED,
  N_SIGNALS
};

static guint signals[N_SIGNALS];

/* X window → ShopnoTasksCapture, by client and by frame */
static GHashTable *captures = NULL;
static gint        damage_event_base = 0;

G_DEFINE_FINAL_TYPE (ShopnoTasksCapture, shopno_tasks_capture, G_TYPE_OBJECT)



/* The windows belong to other programs and can go away at any time, and an
 * X error that is not trapped would take the panel down */
static void
trap_push (void)
{
  gdk_x11_display_error_trap_push (gdk_display_get_default ());
}



static void
trap_pop (void)
{
  gdk_x11_display_error_trap_pop_ignored (gdk_display_get_default ());
}



/*
 * Images
 */

static void
shopno_tasks_capture_drop_image (ShopnoTasksCapture *self)
{
  g_clear_pointer (&self->image, cairo_surface_destroy);
}



static void
shopno_tasks_capture_drop_pixmap (ShopnoTasksCapture *self)
{
  if (self->pixmap == None)
    return;

  trap_push ();
  XFreePixmap (self->display, self->pixmap);
  trap_pop ();
  self->pixmap = None;
}



/* The server gives a window a new pixmap when it is shown or resized, and
 * when a compositor starts */
static void
shopno_tasks_capture_update_pixmap (ShopnoTasksCapture *self)
{
  shopno_tasks_capture_drop_pixmap (self);

  if (self->frame == None || !self->mapped || !gdk_screen_is_composited (gdk_screen_get_default ()))
    return;

  /* Whether this worked shows when the pixmap is used */
  trap_push ();
  self->pixmap = XCompositeNameWindowPixmap (self->display, self->frame);
  trap_pop ();
}



/* The part of the frame's pixmap to show: the application's window, without
 * the title bar around it, nor the shadow that applications which draw
 * their own title bar have around theirs */
static void
shopno_tasks_capture_get_area (ShopnoTasksCapture    *self,
                               cairo_rectangle_int_t *area)
{
  cairo_rectangle_int_t  client = *area;
  Window                 root, child;
  int                    x, y, format;
  unsigned int           width, height, border, depth;
  unsigned long          n_items, bytes_after;
  unsigned char         *data = NULL;
  Atom                   type;

  if (self->client != self->frame
      && XGetGeometry (self->display, self->client, &root, &x, &y, &width, &height, &border, &depth)
      && XTranslateCoordinates (self->display, self->client, self->frame, 0, 0, &x, &y, &child))
    {
      client.x = x;
      client.y = y;
      client.width = width;
      client.height = height;
    }

  if (XGetWindowProperty (self->display, self->client,
                          gdk_x11_get_xatom_by_name ("_GTK_FRAME_EXTENTS"), 0, 4, False, XA_CARDINAL,
                          &type, &format, &n_items, &bytes_after, &data) == Success
      && type == XA_CARDINAL && format == 32 && n_items == 4)
    {
      /* left, right, top, bottom */
      const long *extents = (const long *) (gpointer) data;

      client.x += extents[0];
      client.y += extents[2];
      client.width -= extents[0] + extents[1];
      client.height -= extents[2] + extents[3];
    }
  if (data != NULL)
    XFree (data);

  /* The window may have changed since the pixmap was made */
  if (client.width > 0 && client.height > 0)
    gdk_rectangle_intersect (area, &client, &client);
  if (client.width > 0 && client.height > 0)
    *area = client;
}



/* Takes a new image from the pixmap. All drawing happens on the X server:
 * the window's contents are never copied into the panel. */
static gboolean
shopno_tasks_capture_render (ShopnoTasksCapture *self)
{
  XWindowAttributes      attributes;
  cairo_rectangle_int_t  area = { 0, 0, 0, 0 };
  cairo_surface_t       *surface, *next;
  cairo_t               *cr;
  Window                 root;
  int                    x, y;
  unsigned int           width, height, border, depth;
  gint                   scale, to_width, to_height, next_width, next_height;
  gdouble                offset_x, offset_y, from_width, from_height, factor;
  gboolean               last;

  if (self->pixmap == None)
    return FALSE;

  trap_push ();

  if (!XGetGeometry (self->display, self->pixmap, &root, &x, &y, &width, &height, &border, &depth)
      || !XGetWindowAttributes (self->display, self->frame, &attributes)
      || attributes.depth != (int) depth)
    {
      trap_pop ();
      return FALSE;
    }

  area.width = width;
  area.height = height;
  shopno_tasks_capture_get_area (self, &area);

  scale = gdk_window_get_scale_factor (gdk_get_default_root_window ());
  factor = MIN ((gdouble) SHOPNO_TASKS_CAPTURE_WIDTH * scale / area.width,
                (gdouble) SHOPNO_TASKS_CAPTURE_HEIGHT * scale / area.height);
  factor = MIN (factor, 1.0);
  to_width = MAX (1, (gint) (area.width * factor + 0.5));
  to_height = MAX (1, (gint) (area.height * factor + 0.5));

  surface = cairo_xlib_surface_create (self->display, self->pixmap, attributes.visual, width, height);
  offset_x = area.x;
  offset_y = area.y;
  from_width = area.width;
  from_height = area.height;

  /* The server's bilinear filter looks at four pixels only, so scaling down
   * in one go would skip most of the window. Halving it until it is small
   * enough takes every pixel into account. */
  do
    {
      last = from_width < 2 * to_width || from_height < 2 * to_height;
      next_width = last ? to_width : (gint) from_width / 2;
      next_height = last ? to_height : (gint) from_height / 2;

      next = cairo_surface_create_similar (surface, CAIRO_CONTENT_COLOR_ALPHA, next_width, next_height);
      cr = cairo_create (next);
      cairo_scale (cr, next_width / from_width, next_height / from_height);
      cairo_set_source_surface (cr, surface, -offset_x, -offset_y);
      cairo_pattern_set_filter (cairo_get_source (cr), CAIRO_FILTER_BILINEAR);
      cairo_pattern_set_extend (cairo_get_source (cr), CAIRO_EXTEND_PAD);
      cairo_set_operator (cr, CAIRO_OPERATOR_SOURCE);
      cairo_paint (cr);
      cairo_destroy (cr);

      /* Done with the pixmap before anything can free it */
      cairo_surface_finish (surface);
      cairo_surface_destroy (surface);

      surface = next;
      offset_x = offset_y = 0;
      from_width = next_width;
      from_height = next_height;
    }
  while (!last);

  cairo_surface_flush (surface);
  trap_pop ();

  if (cairo_surface_status (surface) != CAIRO_STATUS_SUCCESS)
    {
      cairo_surface_destroy (surface);
      return FALSE;
    }

  cairo_surface_set_device_scale (surface, scale, scale);
  shopno_tasks_capture_drop_image (self);
  self->image = surface;
  self->width = (to_width + scale - 1) / scale;
  self->height = (to_height + scale - 1) / scale;

  return TRUE;
}



/*
 * Live images
 */

static gboolean
shopno_tasks_capture_next_frame (gpointer data)
{
  ShopnoTasksCapture *self = data;

  self->frame_id = 0;
  self->frame_time = g_get_monotonic_time ();

  /* First, so that a change while the image is taken is reported again */
  trap_push ();
  XDamageSubtract (self->display, self->damage, None, None);
  trap_pop ();

  if (shopno_tasks_capture_render (self))
    g_signal_emit (self, signals[CHANGED], 0);

  return G_SOURCE_REMOVE;
}



static void
shopno_tasks_capture_damaged (ShopnoTasksCapture *self)
{
  gint64 wait;

  if (self->damage == None || self->frame_id != 0)
    return;

  wait = self->frame_time + FRAME_INTERVAL - g_get_monotonic_time ();
  self->frame_id = g_timeout_add (MAX (wait, 0) / 1000, shopno_tasks_capture_next_frame, self);
}



static void
shopno_tasks_capture_stop (ShopnoTasksCapture *self)
{
  if (self->frame_id != 0)
    {
      g_source_remove (self->frame_id);
      self->frame_id = 0;
    }

  if (self->damage != None)
    {
      trap_push ();
      XDamageDestroy (self->display, self->damage);
      trap_pop ();
      self->damage = None;
    }
}



static void
shopno_tasks_capture_start (ShopnoTasksCapture *self)
{
  if (self->damage != None || self->frame == None)
    return;

  trap_push ();
  self->damage = XDamageCreate (self->display, self->frame, XDamageReportNonEmpty);
  trap_pop ();
}



/*
 * Following the window
 */

static void
shopno_tasks_capture_select_input (ShopnoTasksCapture *self,
                                   Window              window,
                                   XWindowAttributes  *attributes)
{
  /* The panel has one mask per window, which libxfce4windowing uses too */
  XSelectInput (self->display, window, attributes->your_event_mask | StructureNotifyMask);
}



static void
shopno_tasks_capture_forget_frame (ShopnoTasksCapture *self)
{
  shopno_tasks_capture_stop (self);
  shopno_tasks_capture_drop_pixmap (self);

  if (self->frame != None && self->frame != self->client
      && g_hash_table_lookup (captures, GSIZE_TO_POINTER (self->frame)) == self)
    g_hash_table_remove (captures, GSIZE_TO_POINTER (self->frame));

  self->frame = None;
  self->mapped = FALSE;
}



static void
shopno_tasks_capture_find_frame (ShopnoTasksCapture *self)
{
  XWindowAttributes  attributes;
  Window             window = self->client;
  Window             root, parent;
  Window            *children;
  unsigned int       n_children;

  shopno_tasks_capture_forget_frame (self);

  trap_push ();

  while (TRUE)
    {
      children = NULL;
      if (!XQueryTree (self->display, window, &root, &parent, &children, &n_children))
        {
          window = None;
          break;
        }
      if (children != NULL)
        XFree (children);
      if (parent == root || parent == None)
        break;
      window = parent;
    }

  if (window != None && XGetWindowAttributes (self->display, window, &attributes))
    {
      self->frame = window;
      self->frame_width = attributes.width;
      self->frame_height = attributes.height;
      self->mapped = attributes.map_state != IsUnmapped;
      shopno_tasks_capture_select_input (self, window, &attributes);
      g_hash_table_insert (captures, GSIZE_TO_POINTER (window), self);
    }

  trap_pop ();

  shopno_tasks_capture_update_pixmap (self);
  if (self->live)
    shopno_tasks_capture_start (self);
}



static GdkFilterReturn
shopno_tasks_capture_filter (GdkXEvent *gdk_xevent,
                             GdkEvent  *event,
                             gpointer   data)
{
  XEvent             *xevent = gdk_xevent;
  ShopnoTasksCapture *self;
  Window              window;

  if (xevent->type == damage_event_base + XDamageNotify)
    {
      self = g_hash_table_lookup (captures, GSIZE_TO_POINTER (((XDamageNotifyEvent *) xevent)->drawable));
      if (self != NULL)
        shopno_tasks_capture_damaged (self);
      return GDK_FILTER_CONTINUE;
    }

  switch (xevent->type)
    {
    case ConfigureNotify:
      window = xevent->xconfigure.window;
      break;
    case MapNotify:
      window = xevent->xmap.window;
      break;
    case UnmapNotify:
      window = xevent->xunmap.window;
      break;
    case ReparentNotify:
      window = xevent->xreparent.window;
      break;
    default:
      return GDK_FILTER_CONTINUE;
    }

  self = g_hash_table_lookup (captures, GSIZE_TO_POINTER (window));
  if (self == NULL)
    return GDK_FILTER_CONTINUE;

  if (xevent->type == ReparentNotify)
    {
      /* A window manager started or quit */
      if (window == self->client)
        shopno_tasks_capture_find_frame (self);
    }
  else if (window == self->frame)
    {
      switch (xevent->type)
        {
        case ConfigureNotify:
          if (xevent->xconfigure.width != self->frame_width || xevent->xconfigure.height != self->frame_height)
            {
              self->frame_width = xevent->xconfigure.width;
              self->frame_height = xevent->xconfigure.height;
              shopno_tasks_capture_update_pixmap (self);
            }
          break;

        case MapNotify:
          self->mapped = TRUE;
          shopno_tasks_capture_update_pixmap (self);
          if (!self->live)
            shopno_tasks_capture_drop_image (self);
          break;

        case UnmapNotify:
          /* Keep the last frame, small, and let go of the large one */
          self->mapped = FALSE;
          shopno_tasks_capture_render (self);
          shopno_tasks_capture_drop_pixmap (self);
          break;
        }
    }

  /* libxfce4windowing follows the same windows */
  return GDK_FILTER_CONTINUE;
}



static void
shopno_tasks_capture_composited_changed (GdkScreen          *screen,
                                         ShopnoTasksCapture *self)
{
  shopno_tasks_capture_update_pixmap (self);
}



static gboolean
shopno_tasks_capture_supported (void)
{
  static gint  supported = -1;
  GdkDisplay  *display = gdk_display_get_default ();
  Display     *xdisplay;
  int          event_base, error_base, major, minor;

  if (supported >= 0)
    return supported;

  supported = FALSE;
  if (!GDK_IS_X11_DISPLAY (display))
    return FALSE;

  /* Asking for the version is also how a program tells the server which
   * version it speaks, without which requests fail */
  xdisplay = gdk_x11_display_get_xdisplay (display);
  major = 0;
  minor = 2;
  if (!XCompositeQueryExtension (xdisplay, &event_base, &error_base)
      || !XCompositeQueryVersion (xdisplay, &major, &minor)
      || (major == 0 && minor < 2))
    return FALSE;

  major = 1;
  minor = 1;
  if (!XDamageQueryExtension (xdisplay, &damage_event_base, &error_base)
      || !XDamageQueryVersion (xdisplay, &major, &minor))
    return FALSE;

  supported = TRUE;

  return TRUE;
}



/*
 * GObject
 */

static void
shopno_tasks_capture_finalize (GObject *object)
{
  ShopnoTasksCapture *self = SHOPNO_TASKS_CAPTURE (object);

  if (self->client != None)
    {
      g_signal_handlers_disconnect_by_data (gdk_screen_get_default (), self);
      shopno_tasks_capture_forget_frame (self);

      if (g_hash_table_lookup (captures, GSIZE_TO_POINTER (self->client)) == self)
        g_hash_table_remove (captures, GSIZE_TO_POINTER (self->client));
      if (g_hash_table_size (captures) == 0)
        {
          gdk_window_remove_filter (NULL, shopno_tasks_capture_filter, NULL);
          g_clear_pointer (&captures, g_hash_table_destroy);
        }
    }

  shopno_tasks_capture_drop_image (self);

  G_OBJECT_CLASS (shopno_tasks_capture_parent_class)->finalize (object);
}



static void
shopno_tasks_capture_class_init (ShopnoTasksCaptureClass *klass)
{
  G_OBJECT_CLASS (klass)->finalize = shopno_tasks_capture_finalize;

  signals[CHANGED] = g_signal_new ("changed", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                                   0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}



static void
shopno_tasks_capture_init (ShopnoTasksCapture *self)
{
}



ShopnoTasksCapture *
shopno_tasks_capture_get (XfwWindow *window)
{
  ShopnoTasksCapture *self;
  XWindowAttributes   attributes;
  Window              client;

  g_return_val_if_fail (XFW_IS_WINDOW (window), NULL);

  /* Without support, one that never has an image */
  if (!shopno_tasks_capture_supported ())
    return g_object_new (SHOPNO_TYPE_TASKS_CAPTURE, NULL);

  client = xfw_window_x11_get_xid (window);
  if (captures != NULL)
    {
      self = g_hash_table_lookup (captures, GSIZE_TO_POINTER (client));
      if (self != NULL)
        return g_object_ref (self);
    }

  self = g_object_new (SHOPNO_TYPE_TASKS_CAPTURE, NULL);
  self->display = gdk_x11_display_get_xdisplay (gdk_display_get_default ());
  self->client = client;

  if (captures == NULL)
    {
      captures = g_hash_table_new (g_direct_hash, g_direct_equal);
      gdk_window_add_filter (NULL, shopno_tasks_capture_filter, NULL);
    }
  g_hash_table_insert (captures, GSIZE_TO_POINTER (self->client), self);

  trap_push ();
  if (XGetWindowAttributes (self->display, self->client, &attributes))
    shopno_tasks_capture_select_input (self, self->client, &attributes);
  trap_pop ();

  g_signal_connect (gdk_screen_get_default (), "composited-changed",
                    G_CALLBACK (shopno_tasks_capture_composited_changed), self);
  shopno_tasks_capture_find_frame (self);

  return self;
}



void
shopno_tasks_capture_set_live (ShopnoTasksCapture *capture,
                               gboolean            live)
{
  g_return_if_fail (SHOPNO_IS_TASKS_CAPTURE (capture));

  if (!live)
    {
      g_return_if_fail (capture->live > 0);

      if (--capture->live > 0)
        return;

      shopno_tasks_capture_stop (capture);

      /* There is a fresh one to be had next time */
      if (capture->mapped)
        shopno_tasks_capture_drop_image (capture);
      return;
    }

  if (capture->live++ > 0)
    return;

  shopno_tasks_capture_start (capture);
  if (capture->mapped)
    {
      shopno_tasks_capture_update_pixmap (capture);
      capture->frame_time = g_get_monotonic_time ();
      shopno_tasks_capture_render (capture);
    }
}



cairo_surface_t *
shopno_tasks_capture_get_image (ShopnoTasksCapture *capture,
                                gint               *width,
                                gint               *height)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_CAPTURE (capture), NULL);

  *width = capture->width;
  *height = capture->height;

  return capture->image;
}
