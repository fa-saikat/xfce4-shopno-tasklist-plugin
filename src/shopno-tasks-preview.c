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

#include <libxfce4panel/libxfce4panel.h>

#include "shopno-tasks-button.h"
#include "shopno-tasks-group.h"
#include "shopno-tasks-preview.h"
#include "shopno-tasks-tile.h"

/* How long the pointer rests on a button before the preview opens, and how
 * long it has to get from the button to the preview before that closes */
#define OPEN_DELAY 400
#define CLOSE_DELAY 250

/* Between the preview and the panel, and the edges of the screen: the same
 * as for the flyouts of the other Shopno plugins */
#define GAP 12

/* Around the tiles, which have the same once more on their inside. Windows
 * take no padding from CSS. */
#define MARGIN 4

/* Between two windows of a group */
#define SPACING 4

/* Room for some of the title over the image of a narrow window */
#define IMAGE_MIN_WIDTH 160

struct _ShopnoTasksPreview
{
  GtkWindow           __parent__;

  GtkWidget          *grid;

  /* ShopnoTasksTile, one for each window, in order. The grid owns them. */
  GPtrArray          *tiles;

  ShopnoTasksEdge     edge;

  /* The button the preview is open for: for a window or for a group */
  GtkWidget          *button;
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

/* The monitor with the panel on it */
static void
shopno_tasks_preview_get_monitor (ShopnoTasksPreview *self,
                                  GdkRectangle       *area)
{
  GdkWindow  *panel = gtk_widget_get_window (gtk_widget_get_toplevel (self->button));
  GdkMonitor *monitor;

  monitor = gdk_display_get_monitor_at_window (gtk_widget_get_display (self->button), panel);
  gdk_monitor_get_geometry (monitor, area);
}



/* Next to the middle of the button, outside the panel */
static void
shopno_tasks_preview_place (ShopnoTasksPreview *self)
{
  GtkWidget      *toplevel = gtk_widget_get_toplevel (self->button);
  GdkWindow      *panel = gtk_widget_get_window (toplevel);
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

  shopno_tasks_preview_get_monitor (self, &area);
  x = MAX (area.x + GAP, MIN (x, area.x + area.width - size.width - GAP));
  y = MAX (area.y + GAP, MIN (y, area.y + area.height - size.height - GAP));

  gtk_window_move (GTK_WINDOW (self), x, y);

  /* When a window opens, GTK only sends it to a new position if that is not
   * where it last opened, and forgets that it was moved since. So move it
   * here, before it opens. */
  if (!gtk_widget_get_mapped (GTK_WIDGET (self)))
    {
      gtk_widget_realize (GTK_WIDGET (self));
      gdk_window_move (gtk_widget_get_window (GTK_WIDGET (self)), x, y);
    }
}



static gboolean
shopno_tasks_preview_is_beside_panel (ShopnoTasksPreview *self)
{
  return self->edge == SHOPNO_TASKS_EDGE_LEFT || self->edge == SHOPNO_TASKS_EDGE_RIGHT;
}



/* Puts the tiles in a row, or in a column when VERTICAL, and in more of them
 * when they do not fit in one. Returns whether they all fit on the screen. */
static gboolean
shopno_tasks_preview_arrange (ShopnoTasksPreview *self,
                              gboolean            vertical)
{
  GdkWindow     *panel = gtk_widget_get_window (gtk_widget_get_toplevel (self->button));
  GdkRectangle   area;
  GtkRequisition size;
  gint           n = self->tiles->len;
  gint           tile_width = 1, tile_height = 1;
  gint           fit_x, fit_y, along, across, i;

  shopno_tasks_preview_get_monitor (self, &area);
  area.width -= 2 * (GAP + MARGIN);
  area.height -= 2 * (GAP + MARGIN);

  if (shopno_tasks_preview_is_beside_panel (self))
    area.width -= gdk_window_get_width (panel);
  else
    area.height -= gdk_window_get_height (panel);

  for (i = 0; i < n; i++)
    {
      gtk_widget_get_preferred_size (g_ptr_array_index (self->tiles, i), NULL, &size);
      tile_width = MAX (tile_width, size.width);
      tile_height = MAX (tile_height, size.height);
    }

  fit_x = MAX (1, (area.width + SPACING) / (tile_width + SPACING));
  fit_y = MAX (1, (area.height + SPACING) / (tile_height + SPACING));
  along = MIN (n, vertical ? fit_y : fit_x);
  across = (n + along - 1) / along;

  /* No wider than needed for that many rows */
  along = (n + across - 1) / across;

  for (i = 0; i < n; i++)
    gtk_container_child_set (GTK_CONTAINER (self->grid), g_ptr_array_index (self->tiles, i),
                             "left-attach", vertical ? i / along : i % along,
                             "top-attach", vertical ? i % along : i / along,
                             NULL);

  return across <= (vertical ? fit_x : fit_y);
}



static void
shopno_tasks_preview_set_style (ShopnoTasksPreview   *self,
                                ShopnoTasksTileStyle  style,
                                gint                  width,
                                gint                  height,
                                gdouble               scale)
{
  guint i;

  for (i = 0; i < self->tiles->len; i++)
    shopno_tasks_tile_set_style (g_ptr_array_index (self->tiles, i), style,
                                 width * scale, height * scale, scale);
}



/* Finds the largest images with which every window fits on the screen */
static void
shopno_tasks_preview_layout (ShopnoTasksPreview *self)
{
  static const gdouble scales[] = { 1.0, 0.75, 0.5 };
  gint                 width = 0, height = 0, tile_width, tile_height;
  guint                i;

  if (self->button == NULL || self->tiles->len == 0
      || gtk_widget_get_window (gtk_widget_get_toplevel (self->button)) == NULL)
    return;

  /* All the same size, so that they line up */
  for (i = 0; i < self->tiles->len; i++)
    if (shopno_tasks_tile_get_image_size (g_ptr_array_index (self->tiles, i), &tile_width, &tile_height))
      {
        width = MAX (width, tile_width);
        height = MAX (height, tile_height);
      }

  if (width > 0)
    {
      width = MAX (width, IMAGE_MIN_WIDTH);
      for (i = 0; i < G_N_ELEMENTS (scales); i++)
        {
          shopno_tasks_preview_set_style (self, SHOPNO_TASKS_TILE_IMAGE, width, height, scales[i]);
          /* Along the panel */
          if (shopno_tasks_preview_arrange (self, shopno_tasks_preview_is_beside_panel (self)))
            break;
        }
    }

  /* No images, or too many windows for them */
  if (width == 0 || i == G_N_ELEMENTS (scales))
    {
      shopno_tasks_preview_set_style (self,
                                      self->tiles->len == 1 ? SHOPNO_TASKS_TILE_LARGE_ICON
                                                            : SHOPNO_TASKS_TILE_LINE,
                                      0, 0, 1.0);
      shopno_tasks_preview_arrange (self, TRUE);
    }

  shopno_tasks_preview_place (self);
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



static void
shopno_tasks_preview_close (ShopnoTasksPreview *self);

static void
shopno_tasks_preview_tile_activated (ShopnoTasksTile    *tile,
                                     guint               timestamp,
                                     ShopnoTasksPreview *self)
{
  XfwWindow *window = g_object_ref (shopno_tasks_tile_get_window (tile));
  GError    *error = NULL;

  shopno_tasks_preview_close (self);

  if (!xfw_window_activate (window, NULL, timestamp, &error))
    {
      g_warning ("Could not switch to window \"%s\": %s",
                 xfw_window_get_name (window), error->message);
      g_error_free (error);
    }
  g_object_unref (window);
}



static void
shopno_tasks_preview_tile_close_clicked (ShopnoTasksTile    *tile,
                                         guint               timestamp,
                                         ShopnoTasksPreview *self)
{
  XfwWindow *window = g_object_ref (shopno_tasks_tile_get_window (tile));
  GError    *error = NULL;

  /* With more windows the preview stays, to close another */
  if (self->tiles->len == 1)
    shopno_tasks_preview_close (self);

  if (!xfw_window_close (window, timestamp, &error))
    {
      g_warning ("Could not close window \"%s\": %s",
                 xfw_window_get_name (window), error->message);
      g_error_free (error);
    }
  g_object_unref (window);
}



/* Makes the tiles match the windows of the button */
static void
shopno_tasks_preview_update_windows (ShopnoTasksPreview *self)
{
  GPtrArray *windows;
  GtkWidget *tile;
  gboolean   changed = FALSE;
  guint      i, j;

  if (SHOPNO_IS_TASKS_GROUP (self->button))
    {
      windows = g_ptr_array_ref (shopno_tasks_group_get_windows (SHOPNO_TASKS_GROUP (self->button)));
    }
  else
    {
      windows = g_ptr_array_new ();
      g_ptr_array_add (windows, shopno_tasks_button_get_window (SHOPNO_TASKS_BUTTON (self->button)));
    }

  for (i = 0; i < windows->len; i++)
    {
      XfwWindow *window = g_ptr_array_index (windows, i);

      for (j = i; j < self->tiles->len; j++)
        if (shopno_tasks_tile_get_window (g_ptr_array_index (self->tiles, j)) == window)
          break;

      if (j == i && j < self->tiles->len)
        continue;

      changed = TRUE;
      if (j < self->tiles->len)
        {
          tile = g_ptr_array_steal_index (self->tiles, j);
        }
      else
        {
          tile = shopno_tasks_tile_new (window);
          g_signal_connect (tile, "activated",
                            G_CALLBACK (shopno_tasks_preview_tile_activated), self);
          g_signal_connect (tile, "close-clicked",
                            G_CALLBACK (shopno_tasks_preview_tile_close_clicked), self);
          g_signal_connect_swapped (tile, "resized",
                                    G_CALLBACK (shopno_tasks_preview_layout), self);
          gtk_container_add (GTK_CONTAINER (self->grid), tile);
          gtk_widget_show (tile);
        }
      g_ptr_array_insert (self->tiles, i, tile);
    }

  while (self->tiles->len > windows->len)
    {
      changed = TRUE;
      gtk_widget_destroy (g_ptr_array_steal_index (self->tiles, self->tiles->len - 1));
    }

  g_ptr_array_unref (windows);

  if (changed)
    shopno_tasks_preview_layout (self);
}



/* Lets go of the windows, without hiding the preview */
static void
shopno_tasks_preview_clear (ShopnoTasksPreview *self)
{
  if (self->button != NULL)
    g_signal_handlers_disconnect_by_func (self->button, shopno_tasks_preview_update_windows, self);
  self->button = NULL;

  while (self->tiles->len > 0)
    gtk_widget_destroy (g_ptr_array_steal_index (self->tiles, self->tiles->len - 1));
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
  GtkStyleContext *context = gtk_widget_get_style_context (GTK_WIDGET (self));
  GtkWidget       *plugin;

  shopno_tasks_preview_cancel (&self->open_id);
  shopno_tasks_preview_cancel (&self->close_id);
  self->next_button = NULL;

  if (button == self->button)
    return;

  shopno_tasks_preview_clear (self);

  self->button = button;
  if (SHOPNO_IS_TASKS_GROUP (button))
    {
      gtk_style_context_add_class (context, "group");
      g_signal_connect_swapped (button, "windows-changed",
                                G_CALLBACK (shopno_tasks_preview_update_windows), self);
    }
  else
    {
      gtk_style_context_remove_class (context, "group");
    }
  shopno_tasks_preview_update_windows (self);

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



/* The window closed, its button went away with the workspace, or the windows
 * were grouped or no longer are */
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
  /* Not onto one of the windows */
  if (event->detail != GDK_NOTIFY_INFERIOR)
    shopno_tasks_preview_close_soon (SHOPNO_TASKS_PREVIEW (widget));

  return GDK_EVENT_PROPAGATE;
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
shopno_tasks_preview_finalize (GObject *object)
{
  g_ptr_array_unref (SHOPNO_TASKS_PREVIEW (object)->tiles);

  G_OBJECT_CLASS (shopno_tasks_preview_parent_class)->finalize (object);
}



static void
shopno_tasks_preview_class_init (ShopnoTasksPreviewClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose = shopno_tasks_preview_dispose;
  object_class->finalize = shopno_tasks_preview_finalize;

  widget_class->draw = shopno_tasks_preview_draw;
  widget_class->enter_notify_event = shopno_tasks_preview_enter_notify_event;
  widget_class->leave_notify_event = shopno_tasks_preview_leave_notify_event;
  widget_class->composited_changed = shopno_tasks_preview_composited_changed;
}



static void
shopno_tasks_preview_init (ShopnoTasksPreview *self)
{
  GtkWidget *widget = GTK_WIDGET (self);
  GdkVisual *visual;

  gtk_window_set_type_hint (GTK_WINDOW (self), GDK_WINDOW_TYPE_HINT_TOOLTIP);
  /* As large as its contents, always */
  gtk_window_set_resizable (GTK_WINDOW (self), FALSE);
  gtk_widget_add_events (widget, GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK);
  gtk_style_context_add_class (gtk_widget_get_style_context (widget), "shopno-tasks-preview");

  visual = gdk_screen_get_rgba_visual (gtk_widget_get_screen (widget));
  if (visual != NULL)
    gtk_widget_set_visual (widget, visual);
  shopno_tasks_preview_composited_changed (widget);
  /* See shopno_tasks_preview_draw () */
  gtk_widget_set_app_paintable (widget, TRUE);

  self->tiles = g_ptr_array_new ();

  self->grid = gtk_grid_new ();
  gtk_grid_set_row_spacing (GTK_GRID (self->grid), SPACING);
  gtk_grid_set_column_spacing (GTK_GRID (self->grid), SPACING);
  gtk_container_set_border_width (GTK_CONTAINER (self->grid), MARGIN);
  gtk_container_add (GTK_CONTAINER (self), self->grid);
  gtk_widget_show (self->grid);

  self->edge = SHOPNO_TASKS_EDGE_BOTTOM;
}



GtkWidget *
shopno_tasks_preview_new (void)
{
  return g_object_new (SHOPNO_TYPE_TASKS_PREVIEW, "type", GTK_WINDOW_POPUP, NULL);
}



void
shopno_tasks_preview_add_button (ShopnoTasksPreview *preview,
                                 ShopnoTasksItem    *button)
{
  g_return_if_fail (SHOPNO_IS_TASKS_PREVIEW (preview));
  g_return_if_fail (SHOPNO_IS_TASKS_ITEM (button));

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
