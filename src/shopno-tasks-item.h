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

#ifndef __SHOPNO_TASKS_ITEM_H__
#define __SHOPNO_TASKS_ITEM_H__

#include <gtk/gtk.h>
#include <libxfce4windowing/libxfce4windowing.h>

#include "shopno-tasks-list.h"

G_BEGIN_DECLS

#define SHOPNO_TYPE_TASKS_ITEM (shopno_tasks_item_get_type ())
G_DECLARE_DERIVABLE_TYPE (ShopnoTasksItem, shopno_tasks_item, SHOPNO, TASKS_ITEM, GtkToggleButton)

/* What the buttons on the panel have in common, for one window or for a
 * group: an icon, a title, a size, and a look that follows the state.
 *
 * Signals: "middle-clicked", with the time of the click. */
struct _ShopnoTasksItemClass
{
  GtkToggleButtonClass __parent__;

  /* Sets the icon again, after its size or the screen's scale changed */
  void (*update_icon) (ShopnoTasksItem *item,
                       GtkImage        *image,
                       gint             size);
};

/* Calls update_icon (), once the icon has a size */
void shopno_tasks_item_update_icon         (ShopnoTasksItem *item);

void shopno_tasks_item_set_title           (ShopnoTasksItem *item,
                                            const gchar     *title);

/* A number in the corner of the icon, or none for 0 */
void shopno_tasks_item_set_count           (ShopnoTasksItem *item,
                                            guint            count);

void shopno_tasks_item_set_state           (ShopnoTasksItem *item,
                                            gboolean         active,
                                            gboolean         minimized,
                                            gboolean         urgent);

/* A bar on the side facing EDGE, filled from 0 to 1, or none below 0 */
void shopno_tasks_item_set_progress        (ShopnoTasksItem *item,
                                            gdouble          progress);

/* The screen edge the panel sits on */
void shopno_tasks_item_set_edge            (ShopnoTasksItem *item,
                                            ShopnoTasksEdge  edge);

void shopno_tasks_item_set_show_title      (ShopnoTasksItem *item,
                                            gboolean         show_title);

/* The size of the button across the panel, and of its icon */
void shopno_tasks_item_set_size            (ShopnoTasksItem *item,
                                            gint             size,
                                            gint             icon_size);

G_END_DECLS

#endif /* !__SHOPNO_TASKS_ITEM_H__ */
