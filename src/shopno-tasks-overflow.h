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

#ifndef __SHOPNO_TASKS_OVERFLOW_H__
#define __SHOPNO_TASKS_OVERFLOW_H__

#include <gtk/gtk.h>
#include <libxfce4windowing/libxfce4windowing.h>

#include "shopno-tasks-list.h"

G_BEGIN_DECLS

#define SHOPNO_TYPE_TASKS_OVERFLOW (shopno_tasks_overflow_get_type ())
G_DECLARE_FINAL_TYPE (ShopnoTasksOverflow, shopno_tasks_overflow, SHOPNO, TASKS_OVERFLOW, GtkToggleButton)

/* The button at the end of a full panel that lists the windows whose
 * buttons did not fit */
GtkWidget *shopno_tasks_overflow_new         (void);

/* The windows to list, in order: an array of XfwWindow. The button keeps
 * its own references. URGENT lights it up, when one of them, or its
 * application, asks for attention. */
void       shopno_tasks_overflow_set_windows (ShopnoTasksOverflow *overflow,
                                              GPtrArray           *windows,
                                              gboolean             urgent);

/* The chevron points away from the panel's edge */
void       shopno_tasks_overflow_set_edge    (ShopnoTasksOverflow *overflow,
                                              ShopnoTasksEdge      edge);

void       shopno_tasks_overflow_set_icon_size (ShopnoTasksOverflow *overflow,
                                                gint                 icon_size);

G_END_DECLS

#endif /* !__SHOPNO_TASKS_OVERFLOW_H__ */
