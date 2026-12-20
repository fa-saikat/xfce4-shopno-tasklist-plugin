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

#ifndef __SHOPNO_TASKS_SETTINGS_H__
#define __SHOPNO_TASKS_SETTINGS_H__

#include <glib-object.h>

G_BEGIN_DECLS

/* The settings are stored as numbers in xfconf, so new values go at the
 * end. */

/* What a window button shows */
typedef enum
{
  SHOPNO_TASKS_BUTTON_MODE_ICON = 0,
  SHOPNO_TASKS_BUTTON_MODE_ICON_TITLE,
  SHOPNO_TASKS_N_BUTTON_MODES
}
ShopnoTasksButtonMode;

/* When the windows of an application share one button */
typedef enum
{
  SHOPNO_TASKS_GROUPING_NEVER = 0,
  SHOPNO_TASKS_GROUPING_WHEN_FULL,
  SHOPNO_TASKS_GROUPING_ALWAYS,
  SHOPNO_TASKS_N_GROUPINGS
}
ShopnoTasksGrouping;

/* What a middle-click on a button does */
typedef enum
{
  SHOPNO_TASKS_MIDDLE_CLICK_NOTHING = 0,
  SHOPNO_TASKS_MIDDLE_CLICK_CLOSE,
  SHOPNO_TASKS_MIDDLE_CLICK_NEW_WINDOW,
  SHOPNO_TASKS_N_MIDDLE_CLICKS
}
ShopnoTasksMiddleClick;

#define SHOPNO_TYPE_TASKS_SETTINGS (shopno_tasks_settings_get_type ())
G_DECLARE_FINAL_TYPE (ShopnoTasksSettings, shopno_tasks_settings, SHOPNO, TASKS_SETTINGS, GObject)

ShopnoTasksSettings   *shopno_tasks_settings_new             (void);

ShopnoTasksButtonMode  shopno_tasks_settings_get_button_mode (ShopnoTasksSettings *settings);

ShopnoTasksGrouping    shopno_tasks_settings_get_grouping    (ShopnoTasksSettings *settings);

ShopnoTasksMiddleClick shopno_tasks_settings_get_middle_click (ShopnoTasksSettings *settings);

G_END_DECLS

#endif /* !__SHOPNO_TASKS_SETTINGS_H__ */
