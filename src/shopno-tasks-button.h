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

#ifndef __SHOPNO_TASKS_BUTTON_H__
#define __SHOPNO_TASKS_BUTTON_H__

#include <gtk/gtk.h>
#include <libxfce4windowing/libxfce4windowing.h>

#include "shopno-tasks-capture.h"

G_BEGIN_DECLS

#define SHOPNO_TYPE_TASKS_BUTTON (shopno_tasks_button_get_type ())
G_DECLARE_FINAL_TYPE (ShopnoTasksButton, shopno_tasks_button, SHOPNO, TASKS_BUTTON, GtkToggleButton)

/* One button on the panel for one window */
GtkWidget *shopno_tasks_button_new          (XfwWindow         *window);

XfwWindow *shopno_tasks_button_get_window   (ShopnoTasksButton *button);

/* Images of the window, for its preview */
ShopnoTasksCapture *
           shopno_tasks_button_get_capture  (ShopnoTasksButton *button);

void       shopno_tasks_button_set_show_title (ShopnoTasksButton *button,
                                               gboolean           show_title);

/* The size of the button across the panel, and of its icon */
void       shopno_tasks_button_set_size     (ShopnoTasksButton *button,
                                             gint               size,
                                             gint               icon_size);

/* The window's title and icon, with something to show for a window that has
 * none */
const gchar *
           shopno_tasks_window_get_title    (XfwWindow         *window);
void       shopno_tasks_window_set_image    (XfwWindow         *window,
                                             GtkImage          *image,
                                             gint               size);

/* Shows MENU next to ANCHOR, placed by the panel when there is one */
void       shopno_tasks_popup_menu          (GtkWidget         *anchor,
                                             GtkWidget         *menu,
                                             GdkEvent          *event);

/* Shows the window manager's menu for WINDOW next to ANCHOR */
void       shopno_tasks_popup_window_menu   (GtkWidget         *anchor,
                                             XfwWindow         *window,
                                             GdkEvent          *event);

G_END_DECLS

#endif /* !__SHOPNO_TASKS_BUTTON_H__ */
