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

#include "config.h"

#include <glib/gi18n-lib.h>
#include <libxfce4panel/libxfce4panel.h>

#include "shopno-tasks-preview.h"

/* How long the pointer rests on a button before the preview opens, and how
 * long it has to get from the button to the preview before that closes */
#define OPEN_DELAY 400
#define CLOSE_DELAY 250

/* Between the preview and the panel, and the edges of the screen: the same
 * as for the flyouts of the other Shopno plugins */
#define GAP 12

/* Around the contents: windows take no padding from CSS */
#define MARGIN 8

/* Room for some of the title over the image of a narrow window */
#define IMAGE_MIN_WIDTH 160

#define ICON_SIZE 16

/* Without an image, a larger icon and more of the title */
#define ICON_SIZE_NO_IMAGE 48
#define TITLE_CHARS_NO_IMAGE 40

struct _ShopnoTasksPreview
{
  GtkWindow           __parent__;

  GtkWidget          *icon;
  GtkWidget          *title;
  GtkWidget          *image;

  ShopnoTasksEdge     edge;

  /* The button the preview is open for, and what it shows */
  GtkWidget          *button;
  XfwWindow          *window;
  ShopnoTasksCapture *capture;
  XfcePanelPlugin    *plugin;

  /* The button the preview is about to open for */
  GtkWidget          *next_button;
  guint               open_id;
  guint               close_id;
};

G_DEFINE_FINAL_TYPE (ShopnoTasksPreview, shopno_tasks_preview, GTK_TYPE_WINDOW)



/*
 * Contents
 */

/* Next to the middle of the button, outside the panel */
static void
shopno_tasks_preview_place (ShopnoTasksPreview *self)
{
  GtkWidget      *toplevel = gtk_widget_get_toplevel (self->button);
  GdkWindow      *panel = gtk_widget_get_window (toplevel);
  GdkMonitor     *monitor;
  GdkRectangle    area;
  GtkRequisition  size;
  gint            panel_x, panel_y, button_x, button_y, x, y;

  if (panel == NULL || !gtk_widget_translate_coordinates (self->button, toplevel, 0, 0, &button_x, &button_y))
    return;

  gdk_window_get_origin (panel, &panel_x, &panel_y);
  gtk_widget_get_preferred_size (GTK_WIDGET (self), NULL, &size);

  x = panel_x + button_x + (gtk_widget_get_allocated_width (self->button) - size.width) / 2;
  y = panel_y + button_y + (gtk_widget_get_allocated_height (self->button) - size.height) / 2;

  switch (self->edge)
    {
    case SHOPNO_TASKS_EDGE_TOP:
      y = panel_y + gdk_window_get_height (panel) + GAP;
      break;

    case SHOPNO_TASKS_EDGE_LEFT:
      x = panel_x + gdk_window_get_width (panel) + GAP;
      break;

    case SHOPNO_TASKS_EDGE_RIGHT:
      x = panel_x - size.width - GAP;
      break;

    default:
      y = panel_y - size.height - GAP;
      break;
    }

  monitor = gdk_display_get_monitor_at_window (gtk_widget_get_display (self->button), panel);
  gdk_monitor_get_geometry (monitor, &area);
  x = MAX (area.x + GAP, MIN (x, area.x + area.width - size.width - GAP));
  y = MAX (area.y + GAP, MIN (y, area.y + area.height - size.height - GAP));

  gtk_window_move (GTK_WINDOW (self), x, y);
}



/* Returns whether the preview may have changed size */
static gboolean
shopno_tasks_preview_update_image (ShopnoTasksPreview *self)
{
  gboolean had_image = gtk_widget_get_visible (self->image);
  gboolean has_image;
  gint     width, height, old_width, old_height;

  has_image = shopno_tasks_capture_get_image (self->capture, &width, &height) != NULL;
  gtk_widget_set_visible (self->image, has_image);

  if (has_image)
    {
      width = MAX (width, IMAGE_MIN_WIDTH);
      gtk_widget_get_size_request (self->image, &old_width, &old_height);
      gtk_widget_set_size_request (self->image, width, height);
      gtk_widget_queue_draw (self->image);

      return !had_image || width != old_width || height != old_height;
    }

  return had_image;
}



static void
shopno_tasks_preview_update_header (ShopnoTasksPreview *self)
{
  gboolean has_image = gtk_widget_get_visible (self->image);

  shopno_tasks_window_set_image (self->window, GTK_IMAGE (self->icon),
                                 has_image ? ICON_SIZE : ICON_SIZE_NO_IMAGE);
  gtk_label_set_text (GTK_LABEL (self->title), shopno_tasks_window_get_title (self->window));

  /* Under an image, the title takes the width of that */
  gtk_label_set_max_width_chars (GTK_LABEL (self->title), has_image ? 1 : TITLE_CHARS_NO_IMAGE);
}



static void
shopno_tasks_preview_window_changed (ShopnoTasksPreview *self)
{
  shopno_tasks_preview_update_header (self);
  shopno_tasks_preview_place (self);
}



static void
shopno_tasks_preview_capture_changed (ShopnoTasksPreview *self)
{
  if (shopno_tasks_preview_update_image (self))
    shopno_tasks_preview_window_changed (self);
}



static gboolean
shopno_tasks_preview_draw_image (GtkWidget          *widget,
                                 cairo_t            *cr,
                                 ShopnoTasksPreview *self)
{
  cairo_surface_t *surface;
  gint             width, height;

  if (self->capture == NULL)
    return GDK_EVENT_PROPAGATE;

  surface = shopno_tasks_capture_get_image (self->capture, &width, &height);
  if (surface != NULL)
    {
      cairo_set_source_surface (cr, surface,
                                (gtk_widget_get_allocated_width (widget) - width) / 2,
                                (gtk_widget_get_allocated_height (widget) - height) / 2);
      cairo_paint (cr);
    }

  return GDK_EVENT_PROPAGATE;
}



/*
 * Opening and closing
 */

static void
shopno_tasks_preview_cancel (guint *id)
{
  if (*id != 0)
    {
      g_source_remove (*id);
      *id = 0;
    }
}



/* Lets go of the window, without hiding the preview */
static void
shopno_tasks_preview_clear (ShopnoTasksPreview *self)
{
  if (self->capture != NULL)
    {
      g_signal_handlers_disconnect_by_data (self->capture, self);
      shopno_tasks_capture_set_live (self->capture, FALSE);
      g_clear_object (&self->capture);
    }

  if (self->window != NULL)
    {
      g_signal_handlers_disconnect_by_data (self->window, self);
      g_clear_object (&self->window);
    }

  self->button = NULL;
}



static void
shopno_tasks_preview_close (ShopnoTasksPreview *self)
{
  shopno_tasks_preview_cancel (&self->open_id);
  shopno_tasks_preview_cancel (&self->close_id);
  self->next_button = NULL;

  gtk_widget_hide (GTK_WIDGET (self));
  shopno_tasks_preview_clear (self);

  if (self->plugin != NULL)
    {
      xfce_panel_plugin_block_autohide (self->plugin, FALSE);
      g_clear_object (&self->plugin);
    }
}



static void
shopno_tasks_preview_open (ShopnoTasksPreview *self,
                           GtkWidget          *button)
{
  GtkWidget *plugin;

  shopno_tasks_preview_cancel (&self->open_id);
  shopno_tasks_preview_cancel (&self->close_id);
  self->next_button = NULL;

  if (button == self->button)
    return;

  shopno_tasks_preview_clear (self);

  self->button = button;
  self->window = g_object_ref (shopno_tasks_button_get_window (SHOPNO_TASKS_BUTTON (button)));
  g_signal_connect_swapped (self->window, "name-changed",
                            G_CALLBACK (shopno_tasks_preview_window_changed), self);
  g_signal_connect_swapped (self->window, "icon-changed",
                            G_CALLBACK (shopno_tasks_preview_window_changed), self);

  self->capture = g_object_ref (shopno_tasks_button_get_capture (SHOPNO_TASKS_BUTTON (button)));
  shopno_tasks_capture_set_live (self->capture, TRUE);
  g_signal_connect_swapped (self->capture, "changed",
                            G_CALLBACK (shopno_tasks_preview_capture_changed), self);

  shopno_tasks_preview_update_image (self);
  shopno_tasks_preview_window_changed (self);

  /* The pointer leaves the panel to get to the preview: an autohiding panel
   * stays meanwhile */
  if (self->plugin == NULL)
    {
      plugin = gtk_widget_get_ancestor (button, XFCE_TYPE_PANEL_PLUGIN);
      if (plugin != NULL)
        {
          self->plugin = g_object_ref (XFCE_PANEL_PLUGIN (plugin));
          xfce_panel_plugin_block_autohide (self->plugin, TRUE);
        }
    }

  gtk_widget_show (GTK_WIDGET (self));
}



static gboolean
shopno_tasks_preview_open_timeout (gpointer data)
{
  ShopnoTasksPreview *self = data;

  self->open_id = 0;

  /* Not over a menu */
  if (gtk_grab_get_current () == NULL)
    shopno_tasks_preview_open (self, self->next_button);

  return G_SOURCE_REMOVE;
}



static gboolean
shopno_tasks_preview_close_timeout (gpointer data)
{
  ShopnoTasksPreview *self = data;

  self->close_id = 0;
  shopno_tasks_preview_close (self);

  return G_SOURCE_REMOVE;
}



static void
shopno_tasks_preview_close_soon (ShopnoTasksPreview *self)
{
  shopno_tasks_preview_cancel (&self->open_id);
  self->next_button = NULL;

  if (self->button != NULL && self->close_id == 0)
    self->close_id = g_timeout_add (CLOSE_DELAY, shopno_tasks_preview_close_timeout, self);
}



/*
 * The buttons
 */

static gboolean
shopno_tasks_preview_button_enter (GtkWidget          *button,
                                   GdkEventCrossing   *event,
                                   ShopnoTasksPreview *self)
{
  /* Not when a menu closes over the button */
  if (event->mode != GDK_CROSSING_NORMAL)
    return GDK_EVENT_PROPAGATE;

  /* From one button to the next there is no delay */
  if (self->button != NULL)
    {
      shopno_tasks_preview_open (self, button);
      return GDK_EVENT_PROPAGATE;
    }

  shopno_tasks_preview_cancel (&self->open_id);
  self->next_button = button;
  self->open_id = g_timeout_add (OPEN_DELAY, shopno_tasks_preview_open_timeout, self);

  return GDK_EVENT_PROPAGATE;
}



static gboolean
shopno_tasks_preview_button_leave (GtkWidget          *button,
                                   GdkEventCrossing   *event,
                                   ShopnoTasksPreview *self)
{
  shopno_tasks_preview_close_soon (self);

  return GDK_EVENT_PROPAGATE;
}



/* A click does what it does without the preview in the way */
static gboolean
shopno_tasks_preview_button_press (GtkWidget          *button,
                                   GdkEventButton     *event,
                                   ShopnoTasksPreview *self)
{
  shopno_tasks_preview_close (self);

  return GDK_EVENT_PROPAGATE;
}



/* The window closed, or its button went away with the workspace */
static void
shopno_tasks_preview_button_unmap (GtkWidget          *button,
                                   ShopnoTasksPreview *self)
{
  if (button == self->button || button == self->next_button)
    shopno_tasks_preview_close (self);
}



/*
 * The preview itself
 */

static gboolean
shopno_tasks_preview_draw (GtkWidget *widget,
                           cairo_t   *cr)
{
  GtkStyleContext *context = gtk_widget_get_style_context (widget);
  gint             width = gtk_widget_get_allocated_width (widget);
  gint             height = gtk_widget_get_allocated_height (widget);

  /* GTK leaves what was there before in the rounded corners, which shows
   * after the preview changes size */
  cairo_save (cr);
  cairo_set_operator (cr, CAIRO_OPERATOR_CLEAR);
  cairo_paint (cr);
  cairo_restore (cr);

  gtk_render_background (context, cr, 0, 0, width, height);
  gtk_render_frame (context, cr, 0, 0, width, height);

  return GTK_WIDGET_CLASS (shopno_tasks_preview_parent_class)->draw (widget, cr);
}



static gboolean
shopno_tasks_preview_enter_notify_event (GtkWidget        *widget,
                                         GdkEventCrossing *event)
{
  shopno_tasks_preview_cancel (&SHOPNO_TASKS_PREVIEW (widget)->close_id);

  return GDK_EVENT_PROPAGATE;
}



static gboolean
shopno_tasks_preview_leave_notify_event (GtkWidget        *widget,
                                         GdkEventCrossing *event)
{
  /* Not onto the close button */
  if (event->detail != GDK_NOTIFY_INFERIOR)
    shopno_tasks_preview_close_soon (SHOPNO_TASKS_PREVIEW (widget));

  return GDK_EVENT_PROPAGATE;
}



static gboolean
shopno_tasks_preview_button_release_event (GtkWidget      *widget,
                                           GdkEventButton *event)
{
  ShopnoTasksPreview *self = SHOPNO_TASKS_PREVIEW (widget);
  XfwWindow          *window;
  GError             *error = NULL;

  if (event->button != GDK_BUTTON_PRIMARY || self->window == NULL)
    return GDK_EVENT_PROPAGATE;

  window = g_object_ref (self->window);
  shopno_tasks_preview_close (self);

  if (!xfw_window_activate (window, NULL, event->time, &error))
    {
      g_warning ("Could not switch to window \"%s\": %s",
                 xfw_window_get_name (window), error->message);
      g_error_free (error);
    }
  g_object_unref (window);

  return GDK_EVENT_STOP;
}



static void
shopno_tasks_preview_close_clicked (GtkButton          *button,
                                    ShopnoTasksPreview *self)
{
  XfwWindow *window;
  GError    *error = NULL;

  if (self->window == NULL)
    return;

  window = g_object_ref (self->window);
  shopno_tasks_preview_close (self);

  if (!xfw_window_close (window, gtk_get_current_event_time (), &error))
    {
      g_warning ("Could not close window \"%s\": %s",
                 xfw_window_get_name (window), error->message);
      g_error_free (error);
    }
  g_object_unref (window);
}



/* Rounded corners need a compositor */
static void
shopno_tasks_preview_composited_changed (GtkWidget *widget)
{
  GtkStyleContext *context = gtk_widget_get_style_context (widget);

  if (gdk_screen_is_composited (gtk_widget_get_screen (widget)))
    gtk_style_context_add_class (context, "composited");
  else
    gtk_style_context_remove_class (context, "composited");
}



/*
 * GObject
 */

static void
shopno_tasks_preview_dispose (GObject *object)
{
  shopno_tasks_preview_close (SHOPNO_TASKS_PREVIEW (object));

  G_OBJECT_CLASS (shopno_tasks_preview_parent_class)->dispose (object);
}



static void
shopno_tasks_preview_class_init (ShopnoTasksPreviewClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose = shopno_tasks_preview_dispose;

  widget_class->draw = shopno_tasks_preview_draw;
  widget_class->enter_notify_event = shopno_tasks_preview_enter_notify_event;
  widget_class->leave_notify_event = shopno_tasks_preview_leave_notify_event;
  widget_class->button_release_event = shopno_tasks_preview_button_release_event;
  widget_class->composited_changed = shopno_tasks_preview_composited_changed;
}



static void
shopno_tasks_preview_init (ShopnoTasksPreview *self)
{
  GtkWidget *widget = GTK_WIDGET (self);
  GtkWidget *box, *header, *close;
  GdkVisual *visual;

  gtk_window_set_type_hint (GTK_WINDOW (self), GDK_WINDOW_TYPE_HINT_TOOLTIP);
  /* As large as its contents, always */
  gtk_window_set_resizable (GTK_WINDOW (self), FALSE);
  gtk_widget_add_events (widget, GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK
                                 | GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK);
  gtk_style_context_add_class (gtk_widget_get_style_context (widget), "shopno-tasks-preview");

  visual = gdk_screen_get_rgba_visual (gtk_widget_get_screen (widget));
  if (visual != NULL)
    gtk_widget_set_visual (widget, visual);
  shopno_tasks_preview_composited_changed (widget);
  /* See shopno_tasks_preview_draw () */
  gtk_widget_set_app_paintable (widget, TRUE);

  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_container_set_border_width (GTK_CONTAINER (box), MARGIN);
  gtk_container_add (GTK_CONTAINER (self), box);

  header = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (box), header, FALSE, FALSE, 0);

  self->icon = gtk_image_new ();
  gtk_box_pack_start (GTK_BOX (header), self->icon, FALSE, FALSE, 0);

  self->title = gtk_label_new (NULL);
  gtk_label_set_ellipsize (GTK_LABEL (self->title), PANGO_ELLIPSIZE_END);
  gtk_label_set_xalign (GTK_LABEL (self->title), 0.0);
  gtk_box_pack_start (GTK_BOX (header), self->title, TRUE, TRUE, 0);

  close = gtk_button_new_from_icon_name ("window-close-symbolic", GTK_ICON_SIZE_MENU);
  gtk_button_set_relief (GTK_BUTTON (close), GTK_RELIEF_NONE);
  gtk_widget_set_focus_on_click (close, FALSE);
  gtk_widget_set_valign (close, GTK_ALIGN_CENTER);
  atk_object_set_name (gtk_widget_get_accessible (close), _("Close window"));
  g_signal_connect (close, "clicked", G_CALLBACK (shopno_tasks_preview_close_clicked), self);
  gtk_box_pack_start (GTK_BOX (header), close, FALSE, FALSE, 0);

  self->image = gtk_drawing_area_new ();
  g_signal_connect (self->image, "draw", G_CALLBACK (shopno_tasks_preview_draw_image), self);
  gtk_box_pack_start (GTK_BOX (box), self->image, TRUE, TRUE, 0);

  gtk_widget_show_all (box);

  self->edge = SHOPNO_TASKS_EDGE_BOTTOM;
}



GtkWidget *
shopno_tasks_preview_new (void)
{
  return g_object_new (SHOPNO_TYPE_TASKS_PREVIEW, "type", GTK_WINDOW_POPUP, NULL);
}



void
shopno_tasks_preview_add_button (ShopnoTasksPreview *preview,
                                 ShopnoTasksButton  *button)
{
  g_return_if_fail (SHOPNO_IS_TASKS_PREVIEW (preview));
  g_return_if_fail (SHOPNO_IS_TASKS_BUTTON (button));

  g_signal_connect_object (button, "enter-notify-event",
                           G_CALLBACK (shopno_tasks_preview_button_enter), preview, 0);
  g_signal_connect_object (button, "leave-notify-event",
                           G_CALLBACK (shopno_tasks_preview_button_leave), preview, 0);
  g_signal_connect_object (button, "button-press-event",
                           G_CALLBACK (shopno_tasks_preview_button_press), preview, 0);
  g_signal_connect_object (button, "unmap",
                           G_CALLBACK (shopno_tasks_preview_button_unmap), preview, 0);
}



void
shopno_tasks_preview_set_edge (ShopnoTasksPreview *preview,
                               ShopnoTasksEdge     edge)
{
  g_return_if_fail (SHOPNO_IS_TASKS_PREVIEW (preview));

  preview->edge = edge;
}
