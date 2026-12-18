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

#ifndef __SHOPNO_TASKS_LIST_H__
#define __SHOPNO_TASKS_LIST_H__

#include <gtk/gtk.h>

#include "shopno-tasks-settings.h"

G_BEGIN_DECLS

/* The screen edge a panel sits on, which the active-window mark faces */
typedef enum
{
  SHOPNO_TASKS_EDGE_BOTTOM,
  SHOPNO_TASKS_EDGE_TOP,
  SHOPNO_TASKS_EDGE_LEFT,
  SHOPNO_TASKS_EDGE_RIGHT
}
ShopnoTasksEdge;

#define SHOPNO_TYPE_TASKS_LIST (shopno_tasks_list_get_type ())
G_DECLARE_FINAL_TYPE (ShopnoTasksList, shopno_tasks_list, SHOPNO, TASKS_LIST, GtkContainer)

/* The window buttons of the current workspace, in the order the windows
 * opened */
GtkWidget *shopno_tasks_list_new          (ShopnoTasksSettings *settings);

/* Describes the panel: its orientation, whether it is in deskbar mode, its
 * number of rows, its size across, and the icon size it picked for a row */
void       shopno_tasks_list_set_panel    (ShopnoTasksList     *list,
                                           GtkOrientation       orientation,
                                           gboolean             deskbar,
                                           gint                 rows,
                                           gint                 size,
                                           gint                 icon_size);

void       shopno_tasks_list_set_edge     (ShopnoTasksList     *list,
                                           ShopnoTasksEdge      edge);

G_END_DECLS

#endif /* !__SHOPNO_TASKS_LIST_H__ */
