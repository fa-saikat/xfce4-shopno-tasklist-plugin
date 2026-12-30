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
#include <libxfce4windowingui/libxfce4windowingui.h>

#include "shopno-tasks-button.h"
#include "shopno-tasks-group.h"
#include "shopno-tasks-window-menu.h"

struct _ShopnoTasksGroup
{
  ShopnoTasksItem  __parent__;

  ShopnoTasksApp  *app;

  /* XfwWindow, owned */
  GPtrArray       *windows;
};

enum
{
  WINDOWS_CHANGED,
  N_SIGNALS
};

static guint signals[N_SIGNALS];

G_DEFINE_FINAL_TYPE (ShopnoTasksGroup, shopno_tasks_group, SHOPNO_TYPE_TASKS_ITEM)



static void
shopno_tasks_group_update_icon (ShopnoTasksItem *item,
                                GtkImage        *image,
                                gint             size)
{
  ShopnoTasksGroup *self = SHOPNO_TASKS_GROUP (item);
  GIcon            *icon = shopno_tasks_app_get_icon (self->app);

  if (icon != NULL)
    {
      gtk_image_set_from_gicon (image, icon, GTK_ICON_SIZE_BUTTON);
      gtk_image_set_pixel_size (image, size);
    }
  else if (self->windows->len > 0)
    {
      shopno_tasks_window_set_image (g_ptr_array_index (self->windows, 0), image, size);
    }
}



/* Active when one of the windows is, minimized when all of them are */
static void
shopno_tasks_group_update_state (ShopnoTasksGroup *self)
{
  gboolean active = FALSE, minimized = TRUE, urgent = FALSE;
  guint    i;

  for (i = 0; i < self->windows->len; i++)
    {
      XfwWindow *window = g_ptr_array_index (self->windows, i);

      if (!xfw_window_is_minimized (window))
        {
          minimized = FALSE;
          active = active || xfw_window_is_active (window);
        }
      urgent = urgent || xfw_window_is_urgent (window);
    }

  urgent = urgent || shopno_tasks_app_is_urgent (self->app);
  shopno_tasks_item_set_state (SHOPNO_TASKS_ITEM (self), active, minimized, urgent);
}



static void
shopno_tasks_group_launcher_changed (ShopnoTasksGroup *self)
{
  shopno_tasks_group_update_state (self);
  shopno_tasks_item_set_progress (SHOPNO_TASKS_ITEM (self), shopno_tasks_app_get_progress (self->app));
}



static void
shopno_tasks_group_state_changed (XfwWindow        *window,
                                  XfwWindowState    changed_mask,
                                  XfwWindowState    new_state,
                                  ShopnoTasksGroup *self)
{
  shopno_tasks_group_update_state (self);
}



static void
shopno_tasks_group_clear_windows (ShopnoTasksGroup *self)
{
  guint i;

  for (i = 0; i < self->windows->len; i++)
    g_signal_handlers_disconnect_by_data (g_ptr_array_index (self->windows, i), self);
  g_ptr_array_set_size (self->windows, 0);
}



/*
 * The menu for all windows
 */

static void
warn_and_clear (GError **error)
{
  if (*error != NULL)
    g_warning ("%s", (*error)->message);
  g_clear_error (error);
}



static void
shopno_tasks_group_set_minimized (ShopnoTasksGroup *self,
                                  gboolean          minimized)
{
  GError *error = NULL;
  guint   i;

  for (i = 0; i < self->windows->len; i++)
    {
      XfwWindow *window = g_ptr_array_index (self->windows, i);

      if (xfw_window_is_minimized (window) != minimized
          && !xfw_window_set_minimized (window, minimized, &error))
        warn_and_clear (&error);
    }
}



static void
shopno_tasks_group_minimize_all (ShopnoTasksGroup *self)
{
  shopno_tasks_group_set_minimized (self, TRUE);
}



static void
shopno_tasks_group_restore_all (ShopnoTasksGroup *self)
{
  shopno_tasks_group_set_minimized (self, FALSE);
}



static void
shopno_tasks_group_close_all (ShopnoTasksGroup *self)
{
  GError *error = NULL;
  guint   i;

  for (i = 0; i < self->windows->len; i++)
    if (!xfw_window_close (g_ptr_array_index (self->windows, i), gtk_get_current_event_time (), &error))
      warn_and_clear (&error);
}



static void
shopno_tasks_group_launch (ShopnoTasksGroup *self)
{
  shopno_tasks_app_launch (self->app, GTK_WIDGET (self), gtk_get_current_event_time ());
}



static void
shopno_tasks_group_append (ShopnoTasksGroup *self,
                           GtkWidget        *menu,
                           const gchar      *label,
                           GCallback         callback,
                           gboolean          sensitive)
{
  GtkWidget *item = gtk_menu_item_new_with_mnemonic (label);

  gtk_widget_set_sensitive (item, sensitive);
  /* The group can go away while its menu is open */
  g_signal_connect_object (item, "activate", callback, self, G_CONNECT_SWAPPED);
  gtk_menu_shell_append (GTK_MENU_SHELL (menu), item);
  gtk_widget_show (item);
}



static void
shopno_tasks_group_popup_menu (ShopnoTasksGroup *self,
                               GdkEvent         *event)
{
  GtkWidget *menu, *item;
  guint      i, n_minimized = 0;

  menu = gtk_menu_new ();
  gtk_menu_attach_to_widget (GTK_MENU (menu), GTK_WIDGET (self), NULL);
  g_signal_connect (menu, "selection-done", G_CALLBACK (gtk_widget_destroy), NULL);

  for (i = 0; i < self->windows->len; i++)
    {
      XfwWindow *window = g_ptr_array_index (self->windows, i);

      item = shopno_tasks_window_menu_item_new (window);
      gtk_menu_item_set_submenu (GTK_MENU_ITEM (item), xfw_window_action_menu_new (window));
      gtk_menu_shell_append (GTK_MENU_SHELL (menu), item);

      if (xfw_window_is_minimized (window))
        n_minimized++;
    }

  item = gtk_separator_menu_item_new ();
  gtk_menu_shell_append (GTK_MENU_SHELL (menu), item);
  gtk_widget_show (item);

  if (shopno_tasks_app_can_launch (self->app))
    shopno_tasks_group_append (self, menu, _("_New Window"), G_CALLBACK (shopno_tasks_group_launch), TRUE);
  shopno_tasks_group_append (self, menu, _("Mi_nimize All"), G_CALLBACK (shopno_tasks_group_minimize_all),
                             n_minimized < self->windows->len);
  shopno_tasks_group_append (self, menu, _("_Restore All"), G_CALLBACK (shopno_tasks_group_restore_all),
                             n_minimized > 0);
  shopno_tasks_group_append (self, menu, _("_Close All"), G_CALLBACK (shopno_tasks_group_close_all), TRUE);

  shopno_tasks_popup_menu (GTK_WIDGET (self), menu, event);
}



/*
 * GtkWidget
 */

static gboolean
shopno_tasks_group_button_press_event (GtkWidget      *widget,
                                       GdkEventButton *event)
{
  ShopnoTasksGroup *self = SHOPNO_TASKS_GROUP (widget);

  if (event->type != GDK_BUTTON_PRESS)
    return GDK_EVENT_STOP;

  /* Ctrl+right-click is the panel's own menu */
  if (event->button == GDK_BUTTON_SECONDARY && (event->state & GDK_CONTROL_MASK) == 0)
    {
      shopno_tasks_group_popup_menu (self, (GdkEvent *) event);
      return GDK_EVENT_STOP;
    }

  if (event->button == GDK_BUTTON_PRIMARY)
    {
      shopno_tasks_popup_menu (widget, shopno_tasks_window_menu_new (widget, self->windows), (GdkEvent *) event);
      return GDK_EVENT_STOP;
    }

  return GTK_WIDGET_CLASS (shopno_tasks_group_parent_class)->button_press_event (widget, event);
}



static gboolean
shopno_tasks_group_button_release_event (GtkWidget      *widget,
                                         GdkEventButton *event)
{
  /* The checked state follows the windows, never the click */
  if (event->button == GDK_BUTTON_PRIMARY)
    return GDK_EVENT_STOP;

  return GTK_WIDGET_CLASS (shopno_tasks_group_parent_class)->button_release_event (widget, event);
}



/* Goes through the windows, down to the next and up to the previous one */
static gboolean
shopno_tasks_group_scroll_event (GtkWidget      *widget,
                                 GdkEventScroll *event)
{
  ShopnoTasksGroup *self = SHOPNO_TASKS_GROUP (widget);
  GError           *error = NULL;
  gint              n = self->windows->len;
  gint              i, step;

  if (event->direction == GDK_SCROLL_DOWN)
    step = 1;
  else if (event->direction == GDK_SCROLL_UP)
    step = -1;
  else
    return GDK_EVENT_PROPAGATE;

  if (n == 0)
    return GDK_EVENT_STOP;

  for (i = 0; i < n; i++)
    if (xfw_window_is_active (g_ptr_array_index (self->windows, i)))
      break;

  /* From another application, back to the first window */
  i = i < n ? (i + step + n) % n : 0;

  if (!xfw_window_activate (g_ptr_array_index (self->windows, i), NULL, event->time, &error))
    warn_and_clear (&error);

  return GDK_EVENT_STOP;
}



/*
 * GObject
 */

static void
shopno_tasks_group_dispose (GObject *object)
{
  ShopnoTasksGroup *self = SHOPNO_TASKS_GROUP (object);

  shopno_tasks_group_clear_windows (self);
  g_signal_handlers_disconnect_by_data (self->app, self);

  G_OBJECT_CLASS (shopno_tasks_group_parent_class)->dispose (object);
}



static void
shopno_tasks_group_finalize (GObject *object)
{
  ShopnoTasksGroup *self = SHOPNO_TASKS_GROUP (object);

  g_ptr_array_unref (self->windows);
  g_object_unref (self->app);

  G_OBJECT_CLASS (shopno_tasks_group_parent_class)->finalize (object);
}



static void
shopno_tasks_group_class_init (ShopnoTasksGroupClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose = shopno_tasks_group_dispose;
  object_class->finalize = shopno_tasks_group_finalize;

  widget_class->button_press_event = shopno_tasks_group_button_press_event;
  widget_class->button_release_event = shopno_tasks_group_button_release_event;
  widget_class->scroll_event = shopno_tasks_group_scroll_event;

  SHOPNO_TASKS_ITEM_CLASS (klass)->update_icon = shopno_tasks_group_update_icon;

  signals[WINDOWS_CHANGED] = g_signal_new ("windows-changed", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                                           0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}



static void
shopno_tasks_group_init (ShopnoTasksGroup *self)
{
  self->windows = g_ptr_array_new_with_free_func (g_object_unref);

  gtk_widget_add_events (GTK_WIDGET (self), GDK_SCROLL_MASK);
  gtk_style_context_add_class (gtk_widget_get_style_context (GTK_WIDGET (self)), "group");
}



GtkWidget *
shopno_tasks_group_new (ShopnoTasksApp *app)
{
  ShopnoTasksGroup *self;

  g_return_val_if_fail (SHOPNO_IS_TASKS_APP (app), NULL);

  self = g_object_new (SHOPNO_TYPE_TASKS_GROUP, NULL);
  self->app = g_object_ref (app);
  shopno_tasks_item_set_title (SHOPNO_TASKS_ITEM (self), shopno_tasks_app_get_name (app));

  g_signal_connect_swapped (app, "launcher-changed",
                            G_CALLBACK (shopno_tasks_group_launcher_changed), self);
  shopno_tasks_group_launcher_changed (self);

  return GTK_WIDGET (self);
}



ShopnoTasksApp *
shopno_tasks_group_get_app (ShopnoTasksGroup *group)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_GROUP (group), NULL);

  return group->app;
}



void
shopno_tasks_group_set_windows (ShopnoTasksGroup *group,
                                GPtrArray        *windows)
{
  guint i;

  g_return_if_fail (SHOPNO_IS_TASKS_GROUP (group));

  shopno_tasks_group_clear_windows (group);
  for (i = 0; i < windows->len; i++)
    {
      XfwWindow *window = g_ptr_array_index (windows, i);

      g_ptr_array_add (group->windows, g_object_ref (window));
      g_signal_connect (window, "state-changed",
                        G_CALLBACK (shopno_tasks_group_state_changed), group);
    }

  shopno_tasks_item_set_count (SHOPNO_TASKS_ITEM (group), windows->len);
  shopno_tasks_item_update_icon (SHOPNO_TASKS_ITEM (group));
  shopno_tasks_group_update_state (group);

  g_signal_emit (group, signals[WINDOWS_CHANGED], 0);
}



GPtrArray *
shopno_tasks_group_get_windows (ShopnoTasksGroup *group)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_GROUP (group), NULL);

  return group->windows;
}
