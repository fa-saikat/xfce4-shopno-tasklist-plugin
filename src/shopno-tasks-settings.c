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

#include "config.h"

#include "shopno-tasks-settings.h"

enum
{
  PROP_0,
  PROP_BUTTON_MODE,
  N_PROPERTIES
};

struct _ShopnoTasksSettings
{
  GObject __parent__;

  ShopnoTasksButtonMode button_mode;
};

static GParamSpec *properties[N_PROPERTIES];

G_DEFINE_FINAL_TYPE (ShopnoTasksSettings, shopno_tasks_settings, G_TYPE_OBJECT)



static void
shopno_tasks_settings_get_property (GObject    *object,
                                    guint       prop_id,
                                    GValue     *value,
                                    GParamSpec *pspec)
{
  ShopnoTasksSettings *self = SHOPNO_TASKS_SETTINGS (object);

  switch (prop_id)
    {
    case PROP_BUTTON_MODE:
      g_value_set_uint (value, self->button_mode);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}



static void
shopno_tasks_settings_set_property (GObject      *object,
                                    guint         prop_id,
                                    const GValue *value,
                                    GParamSpec   *pspec)
{
  ShopnoTasksSettings *self = SHOPNO_TASKS_SETTINGS (object);
  guint                mode;

  switch (prop_id)
    {
    case PROP_BUTTON_MODE:
      mode = g_value_get_uint (value);
      if (mode != self->button_mode)
        {
          self->button_mode = mode;
          g_object_notify_by_pspec (object, pspec);
        }
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}



static void
shopno_tasks_settings_class_init (ShopnoTasksSettingsClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->get_property = shopno_tasks_settings_get_property;
  object_class->set_property = shopno_tasks_settings_set_property;

  properties[PROP_BUTTON_MODE] =
    g_param_spec_uint ("button-mode", NULL, NULL,
                       0, SHOPNO_TASKS_N_BUTTON_MODES - 1,
                       SHOPNO_TASKS_BUTTON_MODE_ICON_TITLE,
                       G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);

  g_object_class_install_properties (object_class, N_PROPERTIES, properties);
}



static void
shopno_tasks_settings_init (ShopnoTasksSettings *self)
{
  self->button_mode = SHOPNO_TASKS_BUTTON_MODE_ICON_TITLE;
}



ShopnoTasksSettings *
shopno_tasks_settings_new (void)
{
  return g_object_new (SHOPNO_TYPE_TASKS_SETTINGS, NULL);
}



ShopnoTasksButtonMode
shopno_tasks_settings_get_button_mode (ShopnoTasksSettings *settings)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_SETTINGS (settings), SHOPNO_TASKS_BUTTON_MODE_ICON_TITLE);

  return settings->button_mode;
}
