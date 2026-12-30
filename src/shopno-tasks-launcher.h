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

#ifndef __SHOPNO_TASKS_LAUNCHER_H__
#define __SHOPNO_TASKS_LAUNCHER_H__

#include <gio/gio.h>

G_BEGIN_DECLS

#define SHOPNO_TYPE_TASKS_LAUNCHER (shopno_tasks_launcher_get_type ())
G_DECLARE_FINAL_TYPE (ShopnoTasksLauncher, shopno_tasks_launcher, SHOPNO, TASKS_LAUNCHER, GObject)

/* What applications say about themselves over D-Bus, with the
 * com.canonical.Unity.LauncherEntry API: how far along a long job is, and
 * whether they need attention. Applications name themselves by the ID of
 * their desktop file, such as "org.xfce.mousepad.desktop".
 *
 * Signals: "changed", with the desktop ID as its detail.
 *
 * One for the whole panel, never freed */
ShopnoTasksLauncher *shopno_tasks_launcher_get_default (void);

/* The progress of the application with DESKTOP_ID, from 0 to 1, or -1 when it
 * shows none */
gdouble              shopno_tasks_launcher_get_progress (ShopnoTasksLauncher *launcher,
                                                         const gchar         *desktop_id);

gboolean             shopno_tasks_launcher_is_urgent    (ShopnoTasksLauncher *launcher,
                                                         const gchar         *desktop_id);

G_END_DECLS

#endif /* !__SHOPNO_TASKS_LAUNCHER_H__ */
