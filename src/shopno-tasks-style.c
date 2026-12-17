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

#include "shopno-tasks-style.h"

#define STYLE_KEY "shopno-tasks-style"



void
shopno_tasks_style_init (GdkScreen *screen)
{
  GtkCssProvider *provider;

  g_return_if_fail (GDK_IS_SCREEN (screen));

  if (g_object_get_data (G_OBJECT (screen), STYLE_KEY) != NULL)
    return;

  /* The rules only touch the plugin's own classes, and take their colors
   * from the theme */
  provider = gtk_css_provider_new ();
  gtk_css_provider_load_from_resource (provider, "/org/shopnoos/tasklist/shopno-tasklist.css");
  gtk_style_context_add_provider_for_screen (screen, GTK_STYLE_PROVIDER (provider),
                                             GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_set_data_full (G_OBJECT (screen), STYLE_KEY, provider, g_object_unref);
}
