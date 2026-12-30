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
#include <libxfce4windowingui/libxfce4windowingui.h>

#include "shopno-tasks-button.h"

struct _ShopnoTasksButton
{
  ShopnoTasksItem     __parent__;

  XfwWindow          *window;
  ShopnoTasksApp     *app;
  ShopnoTasksCapture *capture;
};

G_DEFINE_FINAL_TYPE (ShopnoTasksButton, shopno_tasks_button, SHOPNO_TYPE_TASKS_ITEM)



const gchar *
shopno_tasks_window_get_title (XfwWindow *window)
{
  const gchar *name = xfw_window_get_name (window);

  if (name == NULL || *name == '\0')
    return _("Untitled window");

  return name;
}



void
shopno_tasks_window_set_image (XfwWindow *window,
                               GtkImage  *image,
                               gint       size)
{
  gint             scale = gtk_widget_get_scale_factor (GTK_WIDGET (image));
  GdkPixbuf       *pixbuf;
  cairo_surface_t *surface;

  /* Owned by the window */
  pixbuf = xfw_window_get_icon (window, size, scale);
  if (pixbuf == NULL)
    {
      gtk_image_set_from_icon_name (image, "application-x-executable", GTK_ICON_SIZE_BUTTON);
      gtk_image_set_pixel_size (image, size);
      return;
    }

  surface = gdk_cairo_surface_create_from_pixbuf (pixbuf, scale, NULL);
  gtk_image_set_from_surface (image, surface);
  cairo_surface_destroy (surface);
}



static void
shopno_tasks_button_update_icon (ShopnoTasksItem *item,
                                 GtkImage        *image,
                                 gint             size)
{
  shopno_tasks_window_set_image (SHOPNO_TASKS_BUTTON (item)->window, image, size);
}



static void
shopno_tasks_button_update_name (ShopnoTasksButton *self)
{
  shopno_tasks_item_set_title (SHOPNO_TASKS_ITEM (self), shopno_tasks_window_get_title (self->window));
}



static void
shopno_tasks_button_update_state (ShopnoTasksButton *self)
{
  XfwWindowState state = xfw_window_get_state (self->window);
  gboolean       minimized = (state & XFW_WINDOW_STATE_MINIMIZED) != 0;

  shopno_tasks_item_set_state (SHOPNO_TASKS_ITEM (self),
                               (state & XFW_WINDOW_STATE_ACTIVE) != 0 && !minimized,
                               minimized,
                               shopno_tasks_button_is_urgent (self));
}



/* What the application says about itself goes on each of its buttons */
static void
shopno_tasks_button_launcher_changed (ShopnoTasksButton *self)
{
  shopno_tasks_button_update_state (self);
  shopno_tasks_item_set_progress (SHOPNO_TASKS_ITEM (self), shopno_tasks_app_get_progress (self->app));
}



static void
shopno_tasks_button_set_app (ShopnoTasksButton *self,
                             ShopnoTasksApp    *app)
{
  if (self->app != NULL)
    {
      g_signal_handlers_disconnect_by_data (self->app, self);
      g_object_unref (self->app);
    }

  self->app = app;
  g_signal_connect_swapped (app, "launcher-changed",
                            G_CALLBACK (shopno_tasks_button_launcher_changed), self);
  shopno_tasks_button_launcher_changed (self);
}



static void
shopno_tasks_button_state_changed (XfwWindow         *window,
                                   XfwWindowState     changed_mask,
                                   XfwWindowState     new_state,
                                   ShopnoTasksButton *self)
{
  shopno_tasks_button_update_state (self);
}



/*
 * Clicks
 */

/* Click a window to bring it up, and click the window in front to put it
 * away, as with the panel's own Window Buttons */
static void
shopno_tasks_button_activate_window (ShopnoTasksButton *self,
                                     guint32            timestamp)
{
  GError *error = NULL;
  gboolean ok;

  if (xfw_window_is_active (self->window) && !xfw_window_is_minimized (self->window))
    ok = xfw_window_set_minimized (self->window, TRUE, &error);
  else
    ok = xfw_window_activate (self->window, NULL, timestamp, &error);

  if (!ok)
    {
      g_warning ("Could not switch to window \"%s\": %s",
                 xfw_window_get_name (self->window), error->message);
      g_error_free (error);
    }
}



void
shopno_tasks_popup_menu (GtkWidget *anchor,
                         GtkWidget *menu,
                         GdkEvent  *event)
{
  GtkWidget *plugin;

  /* The panel places the menu and keeps an autohiding panel up meanwhile;
   * the preview tool has no panel */
  plugin = gtk_widget_get_ancestor (anchor, XFCE_TYPE_PANEL_PLUGIN);

  /* GTK destroys the menu of a widget that goes away without closing it
   * first, and the menu would keep its hold on the pointer. The button goes
   * away when its window closes. */
  g_signal_connect_object (anchor, "unrealize", G_CALLBACK (gtk_menu_shell_cancel), menu, G_CONNECT_SWAPPED);

  if (plugin != NULL)
    xfce_panel_plugin_popup_menu (XFCE_PANEL_PLUGIN (plugin), GTK_MENU (menu), anchor, event);
  else
    gtk_menu_popup_at_widget (GTK_MENU (menu), anchor, GDK_GRAVITY_NORTH_WEST, GDK_GRAVITY_SOUTH_WEST, event);
}



void
shopno_tasks_popup_window_menu (GtkWidget *anchor,
                                XfwWindow *window,
                                GdkEvent  *event)
{
  GtkWidget *menu;

  menu = xfw_window_action_menu_new (window);
  gtk_menu_attach_to_widget (GTK_MENU (menu), anchor, NULL);
  g_signal_connect (menu, "selection-done", G_CALLBACK (gtk_widget_destroy), NULL);

  shopno_tasks_popup_menu (anchor, menu, event);
}



static gboolean
shopno_tasks_button_button_press_event (GtkWidget      *widget,
                                        GdkEventButton *event)
{
  ShopnoTasksButton *self = SHOPNO_TASKS_BUTTON (widget);

  if (event->type != GDK_BUTTON_PRESS)
    return GDK_EVENT_STOP;

  /* Ctrl+right-click is the panel's own menu */
  if (event->button == GDK_BUTTON_SECONDARY && (event->state & GDK_CONTROL_MASK) == 0)
    {
      shopno_tasks_popup_window_menu (widget, self->window, (GdkEvent *) event);
      return GDK_EVENT_STOP;
    }

  /* The checked state follows the window, never the click, so the button
   * does not toggle itself */
  if (event->button == GDK_BUTTON_PRIMARY)
    return GDK_EVENT_STOP;

  return GTK_WIDGET_CLASS (shopno_tasks_button_parent_class)->button_press_event (widget, event);
}



static gboolean
shopno_tasks_button_button_release_event (GtkWidget      *widget,
                                          GdkEventButton *event)
{
  ShopnoTasksButton *self = SHOPNO_TASKS_BUTTON (widget);
  GtkAllocation      alloc;

  if (event->button != GDK_BUTTON_PRIMARY)
    return GTK_WIDGET_CLASS (shopno_tasks_button_parent_class)->button_release_event (widget, event);

  /* Only when released over the button */
  gtk_widget_get_allocation (widget, &alloc);
  if (event->x < 0 || event->y < 0 || event->x >= alloc.width || event->y >= alloc.height)
    return GDK_EVENT_STOP;

  shopno_tasks_button_activate_window (self, event->time);

  return GDK_EVENT_STOP;
}



/*
 * GtkWidget
 */

/* Tell the window manager where the button is, for the minimize animation */
static void
shopno_tasks_button_size_allocate (GtkWidget     *widget,
                                   GtkAllocation *allocation)
{
  ShopnoTasksButton *self = SHOPNO_TASKS_BUTTON (widget);
  GdkWindow         *window;

  GTK_WIDGET_CLASS (shopno_tasks_button_parent_class)->size_allocate (widget, allocation);

  window = gtk_widget_get_window (widget);
  if (window != NULL && gtk_widget_get_mapped (widget))
    xfw_window_set_button_geometry (self->window, window, allocation, NULL);
}



static void
shopno_tasks_button_map (GtkWidget *widget)
{
  GtkAllocation alloc;

  GTK_WIDGET_CLASS (shopno_tasks_button_parent_class)->map (widget);

  gtk_widget_get_allocation (widget, &alloc);
  xfw_window_set_button_geometry (SHOPNO_TASKS_BUTTON (widget)->window,
                                  gtk_widget_get_window (widget), &alloc, NULL);
}



/*
 * GObject
 */

static void
shopno_tasks_button_dispose (GObject *object)
{
  ShopnoTasksButton *self = SHOPNO_TASKS_BUTTON (object);

  if (self->window != NULL)
    {
      g_signal_handlers_disconnect_by_data (self->window, self);
      g_clear_object (&self->window);
    }
  if (self->app != NULL)
    {
      g_signal_handlers_disconnect_by_data (self->app, self);
      g_clear_object (&self->app);
    }
  g_clear_object (&self->capture);

  G_OBJECT_CLASS (shopno_tasks_button_parent_class)->dispose (object);
}



static void
shopno_tasks_button_class_init (ShopnoTasksButtonClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose = shopno_tasks_button_dispose;

  widget_class->button_press_event = shopno_tasks_button_button_press_event;
  widget_class->button_release_event = shopno_tasks_button_button_release_event;
  widget_class->size_allocate = shopno_tasks_button_size_allocate;
  widget_class->map = shopno_tasks_button_map;

  SHOPNO_TASKS_ITEM_CLASS (klass)->update_icon = shopno_tasks_button_update_icon;
}



static void
shopno_tasks_button_init (ShopnoTasksButton *self)
{
}



GtkWidget *
shopno_tasks_button_new (XfwWindow *window)
{
  ShopnoTasksButton *self;

  g_return_val_if_fail (XFW_IS_WINDOW (window), NULL);

  self = g_object_new (SHOPNO_TYPE_TASKS_BUTTON, NULL);
  self->window = g_object_ref (window);
  self->capture = shopno_tasks_capture_get (window);

  g_signal_connect_swapped (window, "name-changed",
                            G_CALLBACK (shopno_tasks_button_update_name), self);
  g_signal_connect_swapped (window, "icon-changed",
                            G_CALLBACK (shopno_tasks_item_update_icon), self);
  g_signal_connect (window, "state-changed",
                    G_CALLBACK (shopno_tasks_button_state_changed), self);

  shopno_tasks_button_update_name (self);
  shopno_tasks_button_set_app (self, shopno_tasks_app_get (window));

  return GTK_WIDGET (self);
}



XfwWindow *
shopno_tasks_button_get_window (ShopnoTasksButton *button)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_BUTTON (button), NULL);

  return button->window;
}



ShopnoTasksCapture *
shopno_tasks_button_get_capture (ShopnoTasksButton *button)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_BUTTON (button), NULL);

  return button->capture;
}



ShopnoTasksApp *
shopno_tasks_button_get_app (ShopnoTasksButton *button)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_BUTTON (button), NULL);

  return button->app;
}



void
shopno_tasks_button_update_app (ShopnoTasksButton *button)
{
  g_return_if_fail (SHOPNO_IS_TASKS_BUTTON (button));

  shopno_tasks_button_set_app (button, shopno_tasks_app_get (button->window));
}



gboolean
shopno_tasks_button_is_urgent (ShopnoTasksButton *button)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_BUTTON (button), FALSE);

  return xfw_window_is_urgent (button->window)
         || (button->app != NULL && shopno_tasks_app_is_urgent (button->app));
}
