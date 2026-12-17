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

/* What a window button shows. Stored as a number in xfconf, so new
 * modes go at the end. */
typedef enum
{
  SHOPNO_TASKS_BUTTON_MODE_ICON = 0,
  SHOPNO_TASKS_BUTTON_MODE_ICON_TITLE,
  SHOPNO_TASKS_N_BUTTON_MODES
}
ShopnoTasksButtonMode;

#define SHOPNO_TYPE_TASKS_SETTINGS (shopno_tasks_settings_get_type ())
G_DECLARE_FINAL_TYPE (ShopnoTasksSettings, shopno_tasks_settings, SHOPNO, TASKS_SETTINGS, GObject)

ShopnoTasksSettings   *shopno_tasks_settings_new             (void);

ShopnoTasksButtonMode  shopno_tasks_settings_get_button_mode (ShopnoTasksSettings *settings);

G_END_DECLS

#endif /* !__SHOPNO_TASKS_SETTINGS_H__ */
