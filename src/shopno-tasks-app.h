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

#ifndef __SHOPNO_TASKS_APP_H__
#define __SHOPNO_TASKS_APP_H__

#include <gtk/gtk.h>
#include <libxfce4windowing/libxfce4windowing.h>

G_BEGIN_DECLS

#define SHOPNO_TYPE_TASKS_APP (shopno_tasks_app_get_type ())
G_DECLARE_FINAL_TYPE (ShopnoTasksApp, shopno_tasks_app, SHOPNO, TASKS_APP, GObject)

/* The application WINDOW belongs to, as a new reference. Windows of the same
 * application get the same object.
 *
 * Signals: "launcher-changed", when the application's progress or urgency,
 * as it reports them over D-Bus, changed. */
ShopnoTasksApp *shopno_tasks_app_get        (XfwWindow      *window);

/* Forgets the installed applications, after some were added or removed.
 * Only applications asked for from then on are up to date. */
void            shopno_tasks_app_reload     (void);

/* Never NULL */
const gchar    *shopno_tasks_app_get_name   (ShopnoTasksApp *app);

/* NULL for an application without a desktop file */
GIcon          *shopno_tasks_app_get_icon   (ShopnoTasksApp *app);

/* Whether the application has a desktop file, and so can be started */
gboolean        shopno_tasks_app_can_launch (ShopnoTasksApp *app);

/* How far along the application says a long job is, from 0 to 1, or -1 when
 * it shows none */
gdouble         shopno_tasks_app_get_progress (ShopnoTasksApp *app);

/* Whether the application itself asks for attention, as a whole */
gboolean        shopno_tasks_app_is_urgent  (ShopnoTasksApp *app);

/* Opens a new window of the application, or starts it once more when it has
 * no way to ask for one */
void            shopno_tasks_app_launch     (ShopnoTasksApp *app,
                                             GtkWidget      *widget,
                                             guint32         timestamp);

G_END_DECLS

#endif /* !__SHOPNO_TASKS_APP_H__ */
