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
#include "shopno-tasks-overflow.h"
#include "shopno-tasks-window-menu.h"

/* The chevron is at most this large */
#define CHEVRON_SIZE 16

struct _ShopnoTasksOverflow
{
  GtkToggleButton  __parent__;

  GtkWidget       *chevron;

  /* XfwWindow, owned */
  GPtrArray       *windows;

  ShopnoTasksEdge  edge;
};

G_DEFINE_FINAL_TYPE (ShopnoTasksOverflow, shopno_tasks_overflow, GTK_TYPE_TOGGLE_BUTTON)



/*
 * The menu
 */

static void
shopno_tasks_overflow_menu_deactivate (GtkMenu             *menu,
                                       ShopnoTasksOverflow *self)
{
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (self), FALSE);
}



static void
shopno_tasks_overflow_popup (ShopnoTasksOverflow *self,
                             GdkEvent            *event)
{
  GtkWidget *menu;

  if (self->windows->len == 0)
    return;

  menu = shopno_tasks_window_menu_new (GTK_WIDGET (self), self->windows);
  g_signal_connect (menu, "deactivate", G_CALLBACK (shopno_tasks_overflow_menu_deactivate), self);

  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (self), TRUE);
  shopno_tasks_popup_menu (GTK_WIDGET (self), menu, event);
}



/*
 * GtkWidget
 */

static gboolean
shopno_tasks_overflow_button_press_event (GtkWidget      *widget,
                                          GdkEventButton *event)
{
  /* Ctrl+right-click is the panel's own menu */
  if (event->button == GDK_BUTTON_SECONDARY && (event->state & GDK_CONTROL_MASK) != 0)
    return GDK_EVENT_PROPAGATE;

  if (event->type == GDK_BUTTON_PRESS
      && (event->button == GDK_BUTTON_PRIMARY || event->button == GDK_BUTTON_SECONDARY))
    shopno_tasks_overflow_popup (SHOPNO_TASKS_OVERFLOW (widget), (GdkEvent *) event);

  return GDK_EVENT_STOP;
}



static gboolean
shopno_tasks_overflow_button_release_event (GtkWidget      *widget,
                                            GdkEventButton *event)
{
  /* The menu sets the toggle state, not the click */
  return GDK_EVENT_STOP;
}



/*
 * GObject
 */

static void
shopno_tasks_overflow_finalize (GObject *object)
{
  ShopnoTasksOverflow *self = SHOPNO_TASKS_OVERFLOW (object);

  g_ptr_array_unref (self->windows);

  G_OBJECT_CLASS (shopno_tasks_overflow_parent_class)->finalize (object);
}



static void
shopno_tasks_overflow_class_init (ShopnoTasksOverflowClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->finalize = shopno_tasks_overflow_finalize;

  widget_class->button_press_event = shopno_tasks_overflow_button_press_event;
  widget_class->button_release_event = shopno_tasks_overflow_button_release_event;
}



static void
shopno_tasks_overflow_init (ShopnoTasksOverflow *self)
{
  GtkStyleContext *context = gtk_widget_get_style_context (GTK_WIDGET (self));

  gtk_style_context_add_class (context, "shopno-tasks-overflow");
  gtk_style_context_add_class (context, "flat");

  gtk_button_set_relief (GTK_BUTTON (self), GTK_RELIEF_NONE);
  gtk_widget_set_focus_on_click (GTK_WIDGET (self), FALSE);

  self->windows = g_ptr_array_new_with_free_func (g_object_unref);

  self->chevron = gtk_image_new ();
  gtk_container_add (GTK_CONTAINER (self), self->chevron);
  gtk_widget_show (self->chevron);

  self->edge = SHOPNO_TASKS_EDGE_TOP;
  shopno_tasks_overflow_set_edge (self, SHOPNO_TASKS_EDGE_BOTTOM);
  shopno_tasks_overflow_set_icon_size (self, CHEVRON_SIZE);
}



GtkWidget *
shopno_tasks_overflow_new (void)
{
  return g_object_new (SHOPNO_TYPE_TASKS_OVERFLOW, NULL);
}



static gboolean
shopno_tasks_overflow_lists (ShopnoTasksOverflow *self,
                             GPtrArray           *windows)
{
  guint i;

  if (windows->len != self->windows->len)
    return FALSE;

  for (i = 0; i < windows->len; i++)
    if (g_ptr_array_index (windows, i) != g_ptr_array_index (self->windows, i))
      return FALSE;

  return TRUE;
}



void
shopno_tasks_overflow_set_windows (ShopnoTasksOverflow *overflow,
                                   GPtrArray           *windows)
{
  GtkStyleContext *context;
  gboolean         urgent = FALSE;
  gchar           *tooltip;
  guint            i;

  g_return_if_fail (SHOPNO_IS_TASKS_OVERFLOW (overflow));

  /* A hidden window that asks for attention still gets seen. That can
   * change while the list of windows stays the same. */
  for (i = 0; i < windows->len && !urgent; i++)
    urgent = xfw_window_is_urgent (g_ptr_array_index (windows, i));

  context = gtk_widget_get_style_context (GTK_WIDGET (overflow));
  if (urgent)
    gtk_style_context_add_class (context, "urgent");
  else
    gtk_style_context_remove_class (context, "urgent");

  /* The usual case, as this runs on every layout */
  if (shopno_tasks_overflow_lists (overflow, windows))
    return;

  g_ptr_array_set_size (overflow->windows, 0);
  for (i = 0; i < windows->len; i++)
    g_ptr_array_add (overflow->windows, g_object_ref (g_ptr_array_index (windows, i)));

  tooltip = g_strdup_printf (ngettext ("%u more window", "%u more windows", windows->len), windows->len);
  gtk_widget_set_tooltip_text (GTK_WIDGET (overflow), tooltip);
  g_free (tooltip);
}



void
shopno_tasks_overflow_set_edge (ShopnoTasksOverflow *overflow,
                                ShopnoTasksEdge      edge)
{
  static const gchar *icons[] = {
    [SHOPNO_TASKS_EDGE_BOTTOM] = "pan-up-symbolic",
    [SHOPNO_TASKS_EDGE_TOP] = "pan-down-symbolic",
    [SHOPNO_TASKS_EDGE_LEFT] = "pan-end-symbolic",
    [SHOPNO_TASKS_EDGE_RIGHT] = "pan-start-symbolic",
  };
  gint pixel_size;

  g_return_if_fail (SHOPNO_IS_TASKS_OVERFLOW (overflow));

  if (edge == overflow->edge)
    return;

  overflow->edge = edge;
  pixel_size = gtk_image_get_pixel_size (GTK_IMAGE (overflow->chevron));
  gtk_image_set_from_icon_name (GTK_IMAGE (overflow->chevron), icons[edge], GTK_ICON_SIZE_BUTTON);
  gtk_image_set_pixel_size (GTK_IMAGE (overflow->chevron), pixel_size);
}



void
shopno_tasks_overflow_set_icon_size (ShopnoTasksOverflow *overflow,
                                     gint                 icon_size)
{
  g_return_if_fail (SHOPNO_IS_TASKS_OVERFLOW (overflow));

  /* A chevron, not an app icon: smaller than the window icons */
  gtk_image_set_pixel_size (GTK_IMAGE (overflow->chevron), CLAMP (icon_size / 2, 8, CHEVRON_SIZE));
}
