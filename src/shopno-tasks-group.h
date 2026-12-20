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

#ifndef __SHOPNO_TASKS_GROUP_H__
#define __SHOPNO_TASKS_GROUP_H__

#include <gtk/gtk.h>

#include "shopno-tasks-app.h"
#include "shopno-tasks-item.h"

G_BEGIN_DECLS

#define SHOPNO_TYPE_TASKS_GROUP (shopno_tasks_group_get_type ())
G_DECLARE_FINAL_TYPE (ShopnoTasksGroup, shopno_tasks_group, SHOPNO, TASKS_GROUP, ShopnoTasksItem)

/* One button on the panel for several windows of an application.
 *
 * Signals: "windows-changed", after shopno_tasks_group_set_windows (). */
GtkWidget      *shopno_tasks_group_new         (ShopnoTasksApp   *app);

ShopnoTasksApp *shopno_tasks_group_get_app     (ShopnoTasksGroup *group);

/* The windows of the group, in order: an array of XfwWindow. The group keeps
 * its own references. */
void            shopno_tasks_group_set_windows (ShopnoTasksGroup *group,
                                                GPtrArray        *windows);
GPtrArray      *shopno_tasks_group_get_windows (ShopnoTasksGroup *group);

G_END_DECLS

#endif /* !__SHOPNO_TASKS_GROUP_H__ */
