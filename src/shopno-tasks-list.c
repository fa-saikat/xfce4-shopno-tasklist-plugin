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
#include "shopno-tasks-overflow.h"
#include "shopno-tasks-preview.h"

/* Titled buttons on a thick horizontal panel go in extra rows, so that no
 * row is taller than this */
#define TITLED_ROW_MAX 32

/* In deskbar mode titled buttons are rows across the panel, this tall;
 * icon-only buttons are squares of this size */
#define DESKBAR_ROW 36

/* Room between an icon and the edges of its button */
#define ICON_PADDING 4

struct _ShopnoTasksList
{
  GtkContainer         __parent__;

  ShopnoTasksSettings *settings;

  XfwScreen           *screen;
  XfwWorkspaceGroup   *group;

  /* The buttons in the order their windows opened, shown or not */
  GList               *children;

  /* The button that lists the windows whose buttons do not fit, in the
   * last place of a full panel; and whether it is shown */
  GtkWidget           *overflow;
  gboolean             overflowing;

  /* Shows the window of the button under the pointer */
  GtkWidget           *preview;

  /* XfwWindow → ShopnoTasksButton, for every window that can have a
   * button, shown or not */
  GHashTable          *buttons;

  /* The panel, as the plugin last described it */
  GtkOrientation       orientation;
  gboolean             deskbar;
  gint                 rows;
  gint                 size;
  gint                 icon_size;
  ShopnoTasksEdge      edge;

  /* The layout worked out from those: the number of rows (columns on a
   * vertical panel) the buttons fill, whether they show titles, and the
   * size of their shorter side and of their icons */
  gint                 lanes;
  gboolean             show_titles;
  gint                 button_size;
  gint                 button_icon_size;
};

G_DEFINE_FINAL_TYPE (ShopnoTasksList, shopno_tasks_list, GTK_TYPE_CONTAINER)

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



/*
 * Layout
 *
 * The buttons fill a grid of "lanes": rows on a horizontal panel, columns
 * on a vertical one. They go down the lanes first and then along the
 * panel, like the panel's own Window Buttons, so a new window always
 * comes last and the others stay where they are.
 */

static void
shopno_tasks_list_update_layout (ShopnoTasksList *self)
{
  gboolean titles;

  /* Titles never fit on a vertical panel */
  titles = shopno_tasks_settings_get_button_mode (self->settings) == SHOPNO_TASKS_BUTTON_MODE_ICON_TITLE
           && (self->orientation == GTK_ORIENTATION_HORIZONTAL || self->deskbar);

  self->show_titles = titles;
  self->lanes = MAX (self->rows, 1);

  if (self->deskbar && titles)
    {
      /* Rows of icon and title across the panel, in as many columns as the
       * panel has rows */
      self->button_size = DESKBAR_ROW;
    }
  else if (self->deskbar)
    {
      /* A grid of icons across the wide panel */
      self->lanes = MAX (self->lanes, self->size / DESKBAR_ROW);
      self->button_size = self->size / self->lanes;
    }
  else if (titles)
    {
      self->lanes = MAX (self->lanes, self->size / TITLED_ROW_MAX);
      self->button_size = self->size / self->lanes;
    }
  else
    {
      self->button_size = self->size / self->lanes;
    }

  /* The panel picks its icon size for one of its own rows; a button can be
   * smaller than that */
  self->button_icon_size = MAX (1, MIN (self->icon_size, self->button_size - 2 * ICON_PADDING));
}



static void
shopno_tasks_list_setup_button (ShopnoTasksList   *self,
                                ShopnoTasksButton *button)
{
  shopno_tasks_button_set_show_title (button, self->show_titles);
  shopno_tasks_button_set_size (button, self->button_size, self->button_icon_size);
}



static void
shopno_tasks_list_setup_all (ShopnoTasksList *self)
{
  GList *li;

  shopno_tasks_list_update_layout (self);
  shopno_tasks_overflow_set_icon_size (SHOPNO_TASKS_OVERFLOW (self->overflow), self->button_icon_size);

  for (li = self->children; li != NULL; li = li->next)
    shopno_tasks_list_setup_button (self, li->data);

  gtk_widget_queue_resize (GTK_WIDGET (self));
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

  /* The overflow button shows when a hidden window asks for attention */
  if ((changed_mask & XFW_WINDOW_STATE_URGENT) != 0 && self->overflowing)
    gtk_widget_queue_allocate (GTK_WIDGET (self));
}



/* The active window always keeps its button on the panel, which can move
 * it out of the overflow menu */
static void
shopno_tasks_list_active_window_changed (XfwScreen       *screen,
                                         XfwWindow       *previous,
                                         ShopnoTasksList *self)
{
  if (self->overflowing)
    gtk_widget_queue_allocate (GTK_WIDGET (self));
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
  gtk_container_add (GTK_CONTAINER (self), button);
  shopno_tasks_preview_add_button (SHOPNO_TASKS_PREVIEW (self->preview), SHOPNO_TASKS_BUTTON (button));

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

/* The length of one button along the panel: at least and at most */
static void
shopno_tasks_list_get_button_length (ShopnoTasksList *self,
                                     gint            *minimum,
                                     gint            *natural)
{
  GList *li;
  gint   child_natural;

  /* Icon-only buttons are square, and deskbar rows are as tall as a
   * square is wide */
  *minimum = *natural = self->button_size;
  if (!self->show_titles || self->deskbar)
    return;

  /* Titled buttons ask for the same width (see TITLE_CHARS) and can shrink
   * to a square */
  for (li = self->children; li != NULL; li = li->next)
    if (gtk_widget_get_visible (li->data))
      {
        gtk_widget_get_preferred_width (li->data, NULL, &child_natural);
        *natural = MAX (*natural, child_natural);
      }
}



static gint
shopno_tasks_list_count_visible (ShopnoTasksList *self)
{
  GList *li;
  gint   n = 0;

  for (li = self->children; li != NULL; li = li->next)
    if (gtk_widget_get_visible (li->data))
      n++;

  return n;
}



/* Along the panel the list asks for its whole grid but makes do with one
 * button, like the panel's own Window Buttons. When an expanding item,
 * such as the usual expanding separator, needs the room, the panel
 * squeezes the list, and every button shrinks evenly towards a square.
 *
 * This needs the plugin to run inside the panel: the panel shows an
 * out-of-process plugin at its minimum size only. */
static void
shopno_tasks_list_get_preferred_length (ShopnoTasksList *self,
                                        GtkOrientation   orientation,
                                        gint            *minimum,
                                        gint            *natural)
{
  gint n, columns, button_min, button_natural;

  /* Across the panel: its full size */
  if (orientation != self->orientation)
    {
      *minimum = *natural = self->size;
      return;
    }

  n = shopno_tasks_list_count_visible (self);
  if (n == 0)
    {
      *minimum = *natural = 0;
      return;
    }

  shopno_tasks_list_get_button_length (self, &button_min, &button_natural);
  columns = (n + self->lanes - 1) / self->lanes;

  *minimum = button_min;
  *natural = columns * button_natural;
}



static void
shopno_tasks_list_get_preferred_width (GtkWidget *widget,
                                       gint      *minimum,
                                       gint      *natural)
{
  shopno_tasks_list_get_preferred_length (SHOPNO_TASKS_LIST (widget), GTK_ORIENTATION_HORIZONTAL,
                                          minimum, natural);
}



static void
shopno_tasks_list_get_preferred_height (GtkWidget *widget,
                                        gint      *minimum,
                                        gint      *natural)
{
  shopno_tasks_list_get_preferred_length (SHOPNO_TASKS_LIST (widget), GTK_ORIENTATION_VERTICAL,
                                          minimum, natural);
}



/* Where the grid cell at LANE, COLUMN is, for buttons BUTTON_LENGTH long */
static void
shopno_tasks_list_get_cell (ShopnoTasksList     *self,
                            const GtkAllocation *allocation,
                            gint                 lane,
                            gint                 column,
                            gint                 button_length,
                            GtkAllocation       *cell)
{
  gboolean horizontal = self->orientation == GTK_ORIENTATION_HORIZONTAL;
  gint     length = horizontal ? allocation->width : allocation->height;
  gint     across = horizontal ? allocation->height : allocation->width;
  gint     along, lane_start, lane_size;

  /* The lanes share the panel's size; the first ones take the pixels left
   * over */
  lane_size = across / self->lanes;
  lane_start = lane * lane_size + MIN (lane, across % self->lanes);
  if (lane < across % self->lanes)
    lane_size++;

  along = column * button_length;
  if (horizontal && gtk_widget_get_direction (GTK_WIDGET (self)) == GTK_TEXT_DIR_RTL)
    along = length - along - button_length;

  if (horizontal)
    {
      cell->x = allocation->x + along;
      cell->y = allocation->y + lane_start;
      cell->width = button_length;
      cell->height = lane_size;
    }
  else
    {
      cell->x = allocation->x + lane_start;
      cell->y = allocation->y + along;
      cell->width = lane_size;
      cell->height = button_length;
    }
}



static void
shopno_tasks_list_place (GtkWidget     *child,
                         GtkAllocation *cell,
                         gboolean       shown)
{
  GtkRequisition child_req;

  /* GTK wants every child measured before it is placed */
  gtk_widget_get_preferred_size (child, &child_req, NULL);

  gtk_widget_set_child_visible (child, shown);
  gtk_widget_size_allocate (child, cell);
}



static void
shopno_tasks_list_size_allocate (GtkWidget     *widget,
                                 GtkAllocation *allocation)
{
  ShopnoTasksList *self = SHOPNO_TASKS_LIST (widget);
  GtkAllocation    cell, overflow_cell;
  GPtrArray       *buttons, *hidden;
  GList           *li;
  XfwWindow       *window;
  gint             length;
  gint             columns, fit_columns, n_shown;
  gint             button_min, button_natural, button_length;
  guint            i;

  gtk_widget_set_allocation (widget, allocation);

  length = self->orientation == GTK_ORIENTATION_HORIZONTAL ? allocation->width : allocation->height;

  buttons = g_ptr_array_new ();
  for (li = self->children; li != NULL; li = li->next)
    if (gtk_widget_get_visible (li->data))
      g_ptr_array_add (buttons, li->data);

  shopno_tasks_list_get_button_length (self, &button_min, &button_natural);
  columns = MAX (1, ((gint) buttons->len + self->lanes - 1) / self->lanes);
  fit_columns = MAX (1, length / MAX (button_min, 1));

  if (columns <= fit_columns)
    {
      /* Everything fits: share the length out evenly, never above the
       * natural length and never below a square */
      self->overflowing = FALSE;
      n_shown = buttons->len;
      button_length = CLAMP (length / columns, button_min, button_natural);
    }
  else
    {
      /* The buttons are as small as they get and still do not fit: fill
       * every place but the last, which gets the overflow button */
      self->overflowing = TRUE;
      columns = fit_columns;
      n_shown = columns * self->lanes - 1;
      button_length = CLAMP (length / columns, button_min, button_natural);

      /* The active window keeps its button: it takes the last place left,
       * and the button there moves into the menu */
      window = xfw_screen_get_active_window (self->screen);
      if (window != NULL && n_shown > 0)
        {
          for (i = n_shown; i < buttons->len; i++)
            if (shopno_tasks_button_get_window (g_ptr_array_index (buttons, i)) == window)
              {
                gpointer active = g_ptr_array_steal_index (buttons, i);

                g_ptr_array_insert (buttons, n_shown - 1, active);
                break;
              }
        }
    }

  /* The overflow button goes in the last place of the grid */
  shopno_tasks_list_get_cell (self, allocation, self->lanes - 1, columns - 1, button_length, &overflow_cell);
  shopno_tasks_list_place (self->overflow, &overflow_cell, self->overflowing);

  hidden = g_ptr_array_new ();
  for (i = 0; i < buttons->len; i++)
    {
      GtkWidget *button = g_ptr_array_index (buttons, i);

      if ((gint) i < n_shown)
        {
          shopno_tasks_list_get_cell (self, allocation, i % self->lanes, i / self->lanes, button_length, &cell);
          shopno_tasks_list_place (button, &cell, TRUE);
        }
      else
        {
          /* A hidden button sits under the overflow button, so a window
           * minimizes towards that */
          shopno_tasks_list_place (button, &overflow_cell, FALSE);
          g_ptr_array_add (hidden, shopno_tasks_button_get_window (SHOPNO_TASKS_BUTTON (button)));
        }
    }

  shopno_tasks_overflow_set_windows (SHOPNO_TASKS_OVERFLOW (self->overflow), hidden);

  g_ptr_array_unref (hidden);
  g_ptr_array_unref (buttons);
}



/*
 * GtkContainer
 */

static void
shopno_tasks_list_add (GtkContainer *container,
                       GtkWidget    *widget)
{
  ShopnoTasksList *self = SHOPNO_TASKS_LIST (container);

  self->children = g_list_append (self->children, widget);
  gtk_widget_set_parent (widget, GTK_WIDGET (self));
}



static void
shopno_tasks_list_remove (GtkContainer *container,
                          GtkWidget    *widget)
{
  ShopnoTasksList *self = SHOPNO_TASKS_LIST (container);
  gboolean         was_visible = gtk_widget_get_visible (widget);

  if (widget == self->overflow)
    {
      gtk_widget_unparent (widget);
      self->overflow = NULL;
      return;
    }

  self->children = g_list_remove (self->children, widget);
  gtk_widget_unparent (widget);

  if (was_visible)
    gtk_widget_queue_resize (GTK_WIDGET (self));
}



static void
shopno_tasks_list_forall (GtkContainer *container,
                          gboolean      include_internals,
                          GtkCallback   callback,
                          gpointer      data)
{
  ShopnoTasksList *self = SHOPNO_TASKS_LIST (container);
  GList           *li = self->children;

  /* The callback may remove the child, as gtk_widget_destroy () does */
  while (li != NULL)
    {
      GtkWidget *child = li->data;

      li = li->next;
      callback (child, data);
    }

  if (include_internals && self->overflow != NULL)
    callback (self->overflow, data);
}



static GType
shopno_tasks_list_child_type (GtkContainer *container)
{
  return SHOPNO_TYPE_TASKS_BUTTON;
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
  g_clear_pointer (&self->preview, gtk_widget_destroy);

  if (self->overflow != NULL)
    {
      gtk_widget_unparent (self->overflow);
      self->overflow = NULL;
    }

  G_OBJECT_CLASS (shopno_tasks_list_parent_class)->dispose (object);
}



static void
shopno_tasks_list_class_init (ShopnoTasksListClass *klass)
{
  GObjectClass      *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass    *widget_class = GTK_WIDGET_CLASS (klass);
  GtkContainerClass *container_class = GTK_CONTAINER_CLASS (klass);

  object_class->dispose = shopno_tasks_list_dispose;

  widget_class->get_preferred_width = shopno_tasks_list_get_preferred_width;
  widget_class->get_preferred_height = shopno_tasks_list_get_preferred_height;
  widget_class->size_allocate = shopno_tasks_list_size_allocate;

  container_class->add = shopno_tasks_list_add;
  container_class->remove = shopno_tasks_list_remove;
  container_class->forall = shopno_tasks_list_forall;
  container_class->child_type = shopno_tasks_list_child_type;
}



static void
shopno_tasks_list_init (ShopnoTasksList *self)
{
  gtk_style_context_add_class (gtk_widget_get_style_context (GTK_WIDGET (self)), "shopno-tasks");

  gtk_widget_set_has_window (GTK_WIDGET (self), FALSE);

  /* Owned by the list; the table only points at them */
  self->buttons = g_hash_table_new (g_direct_hash, g_direct_equal);

  self->preview = shopno_tasks_preview_new ();

  self->overflow = shopno_tasks_overflow_new ();
  gtk_widget_set_parent (self->overflow, GTK_WIDGET (self));
  gtk_widget_show (self->overflow);

  self->orientation = GTK_ORIENTATION_HORIZONTAL;
  self->rows = 1;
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
  shopno_tasks_list_update_layout (self);

  self->screen = xfw_screen_get_default ();
  g_signal_connect (self->screen, "window-opened",
                    G_CALLBACK (shopno_tasks_list_window_opened), self);
  g_signal_connect (self->screen, "window-closed",
                    G_CALLBACK (shopno_tasks_list_window_closed), self);
  g_signal_connect (self->screen, "active-window-changed",
                    G_CALLBACK (shopno_tasks_list_active_window_changed), self);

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
shopno_tasks_list_set_panel (ShopnoTasksList *list,
                             GtkOrientation   orientation,
                             gboolean         deskbar,
                             gint             rows,
                             gint             size,
                             gint             icon_size)
{
  g_return_if_fail (SHOPNO_IS_TASKS_LIST (list));

  list->orientation = orientation;
  list->deskbar = deskbar;
  list->rows = MAX (rows, 1);
  list->size = MAX (size, 1);
  list->icon_size = icon_size;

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

  shopno_tasks_overflow_set_edge (SHOPNO_TASKS_OVERFLOW (list->overflow), edge);
  shopno_tasks_preview_set_edge (SHOPNO_TASKS_PREVIEW (list->preview), edge);
}
