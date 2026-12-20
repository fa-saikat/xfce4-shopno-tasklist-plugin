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

#ifndef __SHOPNO_TASKS_WINDOW_MENU_H__
#define __SHOPNO_TASKS_WINDOW_MENU_H__

#include <gtk/gtk.h>
#include <libxfce4windowing/libxfce4windowing.h>

G_BEGIN_DECLS

/* A menu of windows (an array of XfwWindow), for the button ANCHOR. Choosing
 * one switches to it; right-clicking one opens its own menu. The menu
 * destroys itself when it closes. */
GtkWidget *shopno_tasks_window_menu_new      (GtkWidget *anchor,
                                              GPtrArray *windows);

/* A menu item with the icon and title of WINDOW, which does nothing yet */
GtkWidget *shopno_tasks_window_menu_item_new (XfwWindow *window);

G_END_DECLS

#endif /* !__SHOPNO_TASKS_WINDOW_MENU_H__ */
