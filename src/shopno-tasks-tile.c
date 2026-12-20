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

#include "shopno-tasks-button.h"
#include "shopno-tasks-capture.h"
#include "shopno-tasks-tile.h"

#define ICON_SIZE 16
#define LARGE_ICON_SIZE 48

/* Around the contents */
#define PADDING 4

/* The width of the title when there is no image to go by */
#define TITLE_CHARS 40

struct _ShopnoTasksTile
{
  GtkEventBox           __parent__;

  XfwWindow            *window;
  ShopnoTasksCapture   *capture;

  GtkWidget            *icon;
  GtkWidget            *title;
  GtkWidget            *overlay;
  GtkWidget            *image;
  GtkWidget            *large_icon;

  ShopnoTasksTileStyle  style;
  gdouble               scale;

  /* The size of the image when last looked at; 0 without one */
  gint                  image_width;
  gint                  image_height;
};

enum
{
  ACTIVATED,
  CLOSE_CLICKED,
  RESIZED,
  N_SIGNALS
};

static guint signals[N_SIGNALS];

G_DEFINE_FINAL_TYPE (ShopnoTasksTile, shopno_tasks_tile, GTK_TYPE_EVENT_BOX)



static void
shopno_tasks_tile_update_header (ShopnoTasksTile *self)
{
  shopno_tasks_window_set_image (self->window, GTK_IMAGE (self->icon),
                                 self->style == SHOPNO_TASKS_TILE_LARGE_ICON ? LARGE_ICON_SIZE : ICON_SIZE);
  shopno_tasks_window_set_image (self->window, GTK_IMAGE (self->large_icon), LARGE_ICON_SIZE);
  gtk_label_set_text (GTK_LABEL (self->title), shopno_tasks_window_get_title (self->window));
}



static void
shopno_tasks_tile_window_changed (ShopnoTasksTile *self)
{
  shopno_tasks_tile_update_header (self);

  /* Without an image the title decides the width */
  if (self->style != SHOPNO_TASKS_TILE_IMAGE)
    g_signal_emit (self, signals[RESIZED], 0);
}



/* Returns whether the image has another size */
static gboolean
shopno_tasks_tile_update_image (ShopnoTasksTile *self)
{
  gint width = 0, height = 0;

  if (shopno_tasks_capture_get_image (self->capture, &width, &height) == NULL)
    width = height = 0;

  gtk_widget_set_visible (self->large_icon, width == 0);
  gtk_widget_queue_draw (self->image);

  if (width == self->image_width && height == self->image_height)
    return FALSE;

  self->image_width = width;
  self->image_height = height;

  return TRUE;
}



static void
shopno_tasks_tile_capture_changed (ShopnoTasksTile *self)
{
  if (shopno_tasks_tile_update_image (self))
    g_signal_emit (self, signals[RESIZED], 0);
}



static gboolean
shopno_tasks_tile_draw_image (GtkWidget       *widget,
                              cairo_t         *cr,
                              ShopnoTasksTile *self)
{
  cairo_surface_t *surface;
  gint             width, height;

  if (self->capture == NULL)
    return GDK_EVENT_PROPAGATE;

  surface = shopno_tasks_capture_get_image (self->capture, &width, &height);
  if (surface != NULL)
    {
      /* On whole pixels, or it would be blurred */
      cairo_translate (cr,
                       (gint) ((gtk_widget_get_allocated_width (widget) - width * self->scale) / 2),
                       (gint) ((gtk_widget_get_allocated_height (widget) - height * self->scale) / 2));
      cairo_scale (cr, self->scale, self->scale);
      cairo_set_source_surface (cr, surface, 0, 0);
      cairo_paint (cr);
    }

  return GDK_EVENT_PROPAGATE;
}



static void
shopno_tasks_tile_close_clicked (ShopnoTasksTile *self)
{
  g_signal_emit (self, signals[CLOSE_CLICKED], 0, gtk_get_current_event_time ());
}



/*
 * GtkWidget
 */

static gboolean
shopno_tasks_tile_enter_notify_event (GtkWidget        *widget,
                                      GdkEventCrossing *event)
{
  gtk_widget_set_state_flags (widget, GTK_STATE_FLAG_PRELIGHT, FALSE);

  return GDK_EVENT_PROPAGATE;
}



static gboolean
shopno_tasks_tile_leave_notify_event (GtkWidget        *widget,
                                      GdkEventCrossing *event)
{
  /* Not onto the close button */
  if (event->detail != GDK_NOTIFY_INFERIOR)
    gtk_widget_unset_state_flags (widget, GTK_STATE_FLAG_PRELIGHT);

  return GDK_EVENT_PROPAGATE;
}



static gboolean
shopno_tasks_tile_button_release_event (GtkWidget      *widget,
                                        GdkEventButton *event)
{
  /* A click on the close button comes by here as well */
  if (event->button != GDK_BUTTON_PRIMARY || gtk_get_event_widget ((GdkEvent *) event) != widget)
    return GDK_EVENT_PROPAGATE;

  /* Only when released over the tile */
  if (event->x >= 0 && event->x < gtk_widget_get_allocated_width (widget)
      && event->y >= 0 && event->y < gtk_widget_get_allocated_height (widget))
    g_signal_emit (widget, signals[ACTIVATED], 0, event->time);

  return GDK_EVENT_STOP;
}



/*
 * GObject
 */

static void
shopno_tasks_tile_dispose (GObject *object)
{
  ShopnoTasksTile *self = SHOPNO_TASKS_TILE (object);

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

  G_OBJECT_CLASS (shopno_tasks_tile_parent_class)->dispose (object);
}



static void
shopno_tasks_tile_class_init (ShopnoTasksTileClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);
  GType           type = G_TYPE_FROM_CLASS (klass);

  object_class->dispose = shopno_tasks_tile_dispose;

  widget_class->enter_notify_event = shopno_tasks_tile_enter_notify_event;
  widget_class->leave_notify_event = shopno_tasks_tile_leave_notify_event;
  widget_class->button_release_event = shopno_tasks_tile_button_release_event;

  signals[ACTIVATED] = g_signal_new ("activated", type, G_SIGNAL_RUN_LAST,
                                     0, NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_UINT);
  signals[CLOSE_CLICKED] = g_signal_new ("close-clicked", type, G_SIGNAL_RUN_LAST,
                                         0, NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_UINT);
  signals[RESIZED] = g_signal_new ("resized", type, G_SIGNAL_RUN_LAST,
                                   0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}



static void
shopno_tasks_tile_init (ShopnoTasksTile *self)
{
  GtkWidget *widget = GTK_WIDGET (self);
  GtkWidget *box, *header, *close;

  gtk_widget_add_events (widget, GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK
                                 | GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK);
  gtk_style_context_add_class (gtk_widget_get_style_context (widget), "shopno-tasks-tile");

  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_container_set_border_width (GTK_CONTAINER (box), PADDING);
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
  g_signal_connect_swapped (close, "clicked", G_CALLBACK (shopno_tasks_tile_close_clicked), self);
  gtk_box_pack_start (GTK_BOX (header), close, FALSE, FALSE, 0);

  self->overlay = gtk_overlay_new ();
  gtk_box_pack_start (GTK_BOX (box), self->overlay, TRUE, TRUE, 0);

  self->image = gtk_drawing_area_new ();
  g_signal_connect (self->image, "draw", G_CALLBACK (shopno_tasks_tile_draw_image), self);
  gtk_container_add (GTK_CONTAINER (self->overlay), self->image);

  self->large_icon = gtk_image_new ();
  gtk_widget_set_halign (self->large_icon, GTK_ALIGN_CENTER);
  gtk_widget_set_valign (self->large_icon, GTK_ALIGN_CENTER);
  gtk_overlay_add_overlay (GTK_OVERLAY (self->overlay), self->large_icon);
  gtk_overlay_set_overlay_pass_through (GTK_OVERLAY (self->overlay), self->large_icon, TRUE);

  gtk_widget_show_all (box);

  self->scale = 1.0;
}



GtkWidget *
shopno_tasks_tile_new (XfwWindow *window)
{
  ShopnoTasksTile *self;

  g_return_val_if_fail (XFW_IS_WINDOW (window), NULL);

  self = g_object_new (SHOPNO_TYPE_TASKS_TILE, NULL);

  self->window = g_object_ref (window);
  g_signal_connect_swapped (window, "name-changed",
                            G_CALLBACK (shopno_tasks_tile_window_changed), self);
  g_signal_connect_swapped (window, "icon-changed",
                            G_CALLBACK (shopno_tasks_tile_window_changed), self);

  self->capture = shopno_tasks_capture_get (window);
  shopno_tasks_capture_set_live (self->capture, TRUE);
  g_signal_connect_swapped (self->capture, "changed",
                            G_CALLBACK (shopno_tasks_tile_capture_changed), self);

  shopno_tasks_tile_update_image (self);
  shopno_tasks_tile_update_header (self);

  return GTK_WIDGET (self);
}



XfwWindow *
shopno_tasks_tile_get_window (ShopnoTasksTile *tile)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_TILE (tile), NULL);

  return tile->window;
}



gboolean
shopno_tasks_tile_get_image_size (ShopnoTasksTile *tile,
                                  gint            *width,
                                  gint            *height)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_TILE (tile), FALSE);

  *width = tile->image_width;
  *height = tile->image_height;

  return tile->image_width > 0;
}



void
shopno_tasks_tile_set_style (ShopnoTasksTile      *tile,
                             ShopnoTasksTileStyle  style,
                             gint                  width,
                             gint                  height,
                             gdouble               scale)
{
  gboolean has_image = style == SHOPNO_TASKS_TILE_IMAGE;

  g_return_if_fail (SHOPNO_IS_TASKS_TILE (tile));

  if (style != tile->style)
    {
      tile->style = style;
      shopno_tasks_tile_update_header (tile);
    }
  tile->scale = scale;

  gtk_widget_set_visible (tile->overlay, has_image);
  gtk_widget_set_size_request (tile->image, width, height);

  /* Under an image, the title takes the width of that */
  gtk_label_set_max_width_chars (GTK_LABEL (tile->title), has_image ? 1 : TITLE_CHARS);
}
