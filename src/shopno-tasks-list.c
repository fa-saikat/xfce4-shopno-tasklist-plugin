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

#include <libxfce4windowing/libxfce4windowing.h>

#include "shopno-tasks-button.h"
#include "shopno-tasks-list.h"

struct _ShopnoTasksList
{
  GtkBox               __parent__;

  ShopnoTasksSettings *settings;

  XfwScreen           *screen;
  XfwWorkspaceGroup   *group;

  /* XfwWindow → ShopnoTasksButton, for every window that can have a
   * button, shown or not */
  GHashTable          *buttons;

  gint                 size;
  gint                 icon_size;
  gboolean             titles_allowed;
  ShopnoTasksEdge      edge;
};

G_DEFINE_FINAL_TYPE (ShopnoTasksList, shopno_tasks_list, GTK_TYPE_BOX)

static void shopno_tasks_list_set_group (ShopnoTasksList   *self,
                                         XfwWorkspaceGroup *group);



/*
 * Which windows get a button
 */

static gboolean
shopno_tasks_list_wants_window (XfwWindow *window)
{
  switch (xfw_window_get_window_type (window))
    {
    case XFW_WINDOW_TYPE_DESKTOP:
    case XFW_WINDOW_TYPE_DOCK:
    case XFW_WINDOW_TYPE_TOOLBAR:
    case XFW_WINDOW_TYPE_MENU:
    case XFW_WINDOW_TYPE_SPLASHSCREEN:
      return FALSE;

    default:
      return TRUE;
    }
}



static gboolean
shopno_tasks_list_shows_window (ShopnoTasksList *self,
                                XfwWindow       *window)
{
  XfwWorkspace *workspace;

  if (xfw_window_is_skip_tasklist (window))
    return FALSE;

  /* Without a workspace manager every window counts as on screen */
  workspace = self->group != NULL ? xfw_workspace_group_get_active_workspace (self->group) : NULL;
  if (workspace == NULL || xfw_window_is_pinned (window))
    return TRUE;

  return xfw_window_get_workspace (window) == NULL
         || xfw_window_is_on_workspace (window, workspace);
}



static void
shopno_tasks_list_update_button (ShopnoTasksList   *self,
                                 ShopnoTasksButton *button)
{
  XfwWindow *window = shopno_tasks_button_get_window (button);

  gtk_widget_set_visible (GTK_WIDGET (button), shopno_tasks_list_shows_window (self, window));
}



static void
shopno_tasks_list_update_all (ShopnoTasksList *self)
{
  GHashTableIter iter;
  gpointer       button;

  g_hash_table_iter_init (&iter, self->buttons);
  while (g_hash_table_iter_next (&iter, NULL, &button))
    shopno_tasks_list_update_button (self, button);
}



static void
shopno_tasks_list_setup_button (ShopnoTasksList   *self,
                                ShopnoTasksButton *button)
{
  gboolean show_title;

  show_title = self->titles_allowed
               && shopno_tasks_settings_get_button_mode (self->settings) == SHOPNO_TASKS_BUTTON_MODE_ICON_TITLE;

  shopno_tasks_button_set_show_title (button, show_title);
  shopno_tasks_button_set_size (button, self->size, self->icon_size);
}



static void
shopno_tasks_list_setup_all (ShopnoTasksList *self)
{
  GHashTableIter iter;
  gpointer       button;

  g_hash_table_iter_init (&iter, self->buttons);
  while (g_hash_table_iter_next (&iter, NULL, &button))
    shopno_tasks_list_setup_button (self, button);
}



/*
 * Windows
 */

static void
shopno_tasks_list_window_changed (XfwWindow       *window,
                                  ShopnoTasksList *self)
{
  ShopnoTasksButton *button = g_hash_table_lookup (self->buttons, window);

  if (button != NULL)
    shopno_tasks_list_update_button (self, button);
}



static void
shopno_tasks_list_window_state_changed (XfwWindow       *window,
                                        XfwWindowState   changed_mask,
                                        XfwWindowState   new_state,
                                        ShopnoTasksList *self)
{
  if ((changed_mask & (XFW_WINDOW_STATE_SKIP_TASKLIST | XFW_WINDOW_STATE_PINNED)) != 0)
    shopno_tasks_list_window_changed (window, self);
}



static void
shopno_tasks_list_add_window (ShopnoTasksList *self,
                              XfwWindow       *window);

static void
shopno_tasks_list_remove_window (ShopnoTasksList *self,
                                 XfwWindow       *window)
{
  GtkWidget *button = g_hash_table_lookup (self->buttons, window);

  g_signal_handlers_disconnect_by_data (window, self);

  if (button != NULL)
    {
      g_hash_table_remove (self->buttons, window);
      gtk_widget_destroy (button);
    }
}



/* A window that turns into a dock or a splash screen loses its button,
 * and the other way round */
static void
shopno_tasks_list_window_type_changed (XfwWindow       *window,
                                       XfwWindowType    old_type,
                                       ShopnoTasksList *self)
{
  gboolean wanted = shopno_tasks_list_wants_window (window);

  if (wanted && !g_hash_table_contains (self->buttons, window))
    {
      g_signal_handlers_disconnect_by_data (window, self);
      shopno_tasks_list_add_window (self, window);
    }
  else if (!wanted && g_hash_table_contains (self->buttons, window))
    {
      shopno_tasks_list_remove_window (self, window);
      g_signal_connect (window, "type-changed",
                        G_CALLBACK (shopno_tasks_list_window_type_changed), self);
    }
}



static void
shopno_tasks_list_add_window (ShopnoTasksList *self,
                              XfwWindow       *window)
{
  GtkWidget *button;

  g_signal_connect (window, "type-changed",
                    G_CALLBACK (shopno_tasks_list_window_type_changed), self);

  if (!shopno_tasks_list_wants_window (window))
    return;

  button = shopno_tasks_button_new (window);
  g_hash_table_insert (self->buttons, window, button);
  shopno_tasks_list_setup_button (self, SHOPNO_TASKS_BUTTON (button));
  gtk_box_pack_start (GTK_BOX (self), button, FALSE, FALSE, 0);

  g_signal_connect (window, "workspace-changed",
                    G_CALLBACK (shopno_tasks_list_window_changed), self);
  g_signal_connect (window, "state-changed",
                    G_CALLBACK (shopno_tasks_list_window_state_changed), self);

  shopno_tasks_list_update_button (self, SHOPNO_TASKS_BUTTON (button));
}



static void
shopno_tasks_list_window_opened (XfwScreen       *screen,
                                 XfwWindow       *window,
                                 ShopnoTasksList *self)
{
  shopno_tasks_list_add_window (self, window);
}



static void
shopno_tasks_list_window_closed (XfwScreen       *screen,
                                 XfwWindow       *window,
                                 ShopnoTasksList *self)
{
  shopno_tasks_list_remove_window (self, window);
}



/*
 * Workspaces
 */

static void
shopno_tasks_list_active_workspace_changed (XfwWorkspaceGroup *group,
                                            XfwWorkspace      *previous,
                                            ShopnoTasksList   *self)
{
  shopno_tasks_list_update_all (self);
}



/* On X11 there is one workspace group. It can come and go with the
 * window manager. */
static void
shopno_tasks_list_find_group (ShopnoTasksList *self)
{
  XfwWorkspaceManager *manager = xfw_screen_get_workspace_manager (self->screen);
  GList               *groups = xfw_workspace_manager_list_workspace_groups (manager);

  shopno_tasks_list_set_group (self, groups != NULL ? groups->data : NULL);
}



static void
shopno_tasks_list_set_group (ShopnoTasksList   *self,
                             XfwWorkspaceGroup *group)
{
  if (group == self->group)
    return;

  if (self->group != NULL)
    {
      g_signal_handlers_disconnect_by_data (self->group, self);
      g_clear_object (&self->group);
    }

  if (group != NULL)
    {
      self->group = g_object_ref (group);
      g_signal_connect (group, "active-workspace-changed",
                        G_CALLBACK (shopno_tasks_list_active_workspace_changed), self);
    }

  shopno_tasks_list_update_all (self);
}



static void
shopno_tasks_list_group_destroyed (XfwWorkspaceManager *manager,
                                   XfwWorkspaceGroup   *group,
                                   ShopnoTasksList     *self)
{
  if (group == self->group)
    shopno_tasks_list_set_group (self, NULL);

  shopno_tasks_list_find_group (self);
}



static void
shopno_tasks_list_group_created (XfwWorkspaceManager *manager,
                                 XfwWorkspaceGroup   *group,
                                 ShopnoTasksList     *self)
{
  shopno_tasks_list_find_group (self);
}



/*
 * GtkWidget
 */

/* Along the panel the list asks for its whole row but makes do with one
 * button, like the panel's own Window Buttons. When an expanding item,
 * such as the usual expanding separator, needs the room, the panel
 * squeezes the list, and the box shrinks every button evenly towards a
 * square icon.
 *
 * This needs the plugin to run inside the panel: the panel shows an
 * out-of-process plugin at its minimum size only. */
static void
shopno_tasks_list_limit_minimum (ShopnoTasksList *self,
                                 GtkOrientation   orientation,
                                 gint            *minimum)
{
  GList *children, *li;
  gint   child_min;

  if (gtk_orientable_get_orientation (GTK_ORIENTABLE (self)) != orientation)
    return;

  *minimum = 0;

  children = gtk_container_get_children (GTK_CONTAINER (self));
  for (li = children; li != NULL; li = li->next)
    if (gtk_widget_get_visible (li->data))
      {
        if (orientation == GTK_ORIENTATION_HORIZONTAL)
          gtk_widget_get_preferred_width (li->data, &child_min, NULL);
        else
          gtk_widget_get_preferred_height (li->data, &child_min, NULL);

        *minimum = child_min;
        break;
      }
  g_list_free (children);
}



static void
shopno_tasks_list_get_preferred_width (GtkWidget *widget,
                                       gint      *minimum,
                                       gint      *natural)
{
  GTK_WIDGET_CLASS (shopno_tasks_list_parent_class)->get_preferred_width (widget, minimum, natural);
  shopno_tasks_list_limit_minimum (SHOPNO_TASKS_LIST (widget), GTK_ORIENTATION_HORIZONTAL, minimum);
}



static void
shopno_tasks_list_get_preferred_width_for_height (GtkWidget *widget,
                                                  gint       height,
                                                  gint      *minimum,
                                                  gint      *natural)
{
  GTK_WIDGET_CLASS (shopno_tasks_list_parent_class)->get_preferred_width_for_height (widget, height, minimum, natural);
  shopno_tasks_list_limit_minimum (SHOPNO_TASKS_LIST (widget), GTK_ORIENTATION_HORIZONTAL, minimum);
}



static void
shopno_tasks_list_get_preferred_height (GtkWidget *widget,
                                        gint      *minimum,
                                        gint      *natural)
{
  GTK_WIDGET_CLASS (shopno_tasks_list_parent_class)->get_preferred_height (widget, minimum, natural);
  shopno_tasks_list_limit_minimum (SHOPNO_TASKS_LIST (widget), GTK_ORIENTATION_VERTICAL, minimum);
}



static void
shopno_tasks_list_get_preferred_height_for_width (GtkWidget *widget,
                                                  gint       width,
                                                  gint      *minimum,
                                                  gint      *natural)
{
  GTK_WIDGET_CLASS (shopno_tasks_list_parent_class)->get_preferred_height_for_width (widget, width, minimum, natural);
  shopno_tasks_list_limit_minimum (SHOPNO_TASKS_LIST (widget), GTK_ORIENTATION_VERTICAL, minimum);
}



/*
 * GObject
 */

static void
shopno_tasks_list_dispose (GObject *object)
{
  ShopnoTasksList *self = SHOPNO_TASKS_LIST (object);
  GList           *windows, *li;

  if (self->screen != NULL)
    {
      g_signal_handlers_disconnect_by_data (self->screen, self);
      g_signal_handlers_disconnect_by_data (xfw_screen_get_workspace_manager (self->screen), self);

      windows = xfw_screen_get_windows (self->screen);
      for (li = windows; li != NULL; li = li->next)
        g_signal_handlers_disconnect_by_data (li->data, self);

      g_clear_object (&self->screen);
    }

  if (self->group != NULL)
    {
      g_signal_handlers_disconnect_by_data (self->group, self);
      g_clear_object (&self->group);
    }

  if (self->settings != NULL)
    {
      g_signal_handlers_disconnect_by_data (self->settings, self);
      g_clear_object (&self->settings);
    }

  g_clear_pointer (&self->buttons, g_hash_table_destroy);

  G_OBJECT_CLASS (shopno_tasks_list_parent_class)->dispose (object);
}



static void
shopno_tasks_list_class_init (ShopnoTasksListClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose = shopno_tasks_list_dispose;

  widget_class->get_preferred_width = shopno_tasks_list_get_preferred_width;
  widget_class->get_preferred_width_for_height = shopno_tasks_list_get_preferred_width_for_height;
  widget_class->get_preferred_height = shopno_tasks_list_get_preferred_height;
  widget_class->get_preferred_height_for_width = shopno_tasks_list_get_preferred_height_for_width;
}



static void
shopno_tasks_list_init (ShopnoTasksList *self)
{
  gtk_style_context_add_class (gtk_widget_get_style_context (GTK_WIDGET (self)), "shopno-tasks");

  /* Owned by the box; the table only points at them */
  self->buttons = g_hash_table_new (g_direct_hash, g_direct_equal);
  self->titles_allowed = TRUE;
  self->edge = SHOPNO_TASKS_EDGE_TOP;
  shopno_tasks_list_set_edge (self, SHOPNO_TASKS_EDGE_BOTTOM);
}



GtkWidget *
shopno_tasks_list_new (ShopnoTasksSettings *settings)
{
  ShopnoTasksList     *self;
  XfwWorkspaceManager *manager;
  GList               *windows, *li;

  g_return_val_if_fail (SHOPNO_IS_TASKS_SETTINGS (settings), NULL);

  self = g_object_new (SHOPNO_TYPE_TASKS_LIST, NULL);
  self->settings = g_object_ref (settings);
  g_signal_connect_swapped (settings, "notify::button-mode",
                            G_CALLBACK (shopno_tasks_list_setup_all), self);

  self->screen = xfw_screen_get_default ();
  g_signal_connect (self->screen, "window-opened",
                    G_CALLBACK (shopno_tasks_list_window_opened), self);
  g_signal_connect (self->screen, "window-closed",
                    G_CALLBACK (shopno_tasks_list_window_closed), self);

  manager = xfw_screen_get_workspace_manager (self->screen);
  g_signal_connect (manager, "workspace-group-created",
                    G_CALLBACK (shopno_tasks_list_group_created), self);
  g_signal_connect (manager, "workspace-group-destroyed",
                    G_CALLBACK (shopno_tasks_list_group_destroyed), self);
  shopno_tasks_list_find_group (self);

  windows = xfw_screen_get_windows (self->screen);
  for (li = windows; li != NULL; li = li->next)
    shopno_tasks_list_add_window (self, li->data);

  return GTK_WIDGET (self);
}



void
shopno_tasks_list_set_size (ShopnoTasksList *list,
                            gint             size,
                            gint             icon_size)
{
  g_return_if_fail (SHOPNO_IS_TASKS_LIST (list));

  list->size = size;
  list->icon_size = icon_size;
  shopno_tasks_list_setup_all (list);
}



void
shopno_tasks_list_set_titles_allowed (ShopnoTasksList *list,
                                      gboolean         allowed)
{
  g_return_if_fail (SHOPNO_IS_TASKS_LIST (list));

  list->titles_allowed = allowed;
  shopno_tasks_list_setup_all (list);
}



void
shopno_tasks_list_set_edge (ShopnoTasksList *list,
                            ShopnoTasksEdge  edge)
{
  static const gchar *classes[] = { "edge-bottom", "edge-top", "edge-left", "edge-right" };
  GtkStyleContext    *context;

  g_return_if_fail (SHOPNO_IS_TASKS_LIST (list));

  if (edge == list->edge)
    return;

  context = gtk_widget_get_style_context (GTK_WIDGET (list));
  gtk_style_context_remove_class (context, classes[list->edge]);
  gtk_style_context_add_class (context, classes[edge]);
  list->edge = edge;
}
