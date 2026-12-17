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

#include <glib/gi18n-lib.h>
#include <gtk/gtk.h>
#include <libxfce4panel/libxfce4panel.h>
#include <libxfce4util/libxfce4util.h>
#include <libxfce4windowing/libxfce4windowing.h>
#include <xfconf/xfconf.h>

#include "shopno-tasks-dialog.h"
#include "shopno-tasks-list.h"
#include "shopno-tasks-settings.h"
#include "shopno-tasks-style.h"

/* In deskbar mode the buttons are rows of icon and title across the whole
 * width of the panel, at most this tall */
#define DESKBAR_ROW_SIZE 36

/* Space around the icon in a deskbar row */
#define DESKBAR_ROW_PADDING 12

typedef struct _ShopnoTasksPluginClass ShopnoTasksPluginClass;
typedef struct _ShopnoTasksPlugin      ShopnoTasksPlugin;

struct _ShopnoTasksPluginClass
{
  XfcePanelPluginClass __parent__;
};

struct _ShopnoTasksPlugin
{
  XfcePanelPlugin      __parent__;

  ShopnoTasksSettings *settings;
  XfconfChannel       *channel;

  GtkWidget           *list;
};

/* Resident: the module registers GResources and static GTypes, which do
 * not survive being unloaded. It runs inside the panel (X-XFCE-Internal),
 * see shopno_tasks_list_limit_minimum (). */
XFCE_PANEL_DEFINE_PLUGIN_RESIDENT (ShopnoTasksPlugin, shopno_tasks_plugin)



/*
 * Settings storage
 */

static void
shopno_tasks_plugin_bind (ShopnoTasksPlugin *self,
                          const gchar       *name,
                          GType              type)
{
  gchar *path;

  path = g_strconcat (xfce_panel_plugin_get_property_base (XFCE_PANEL_PLUGIN (self)), "/", name, NULL);
  xfconf_g_property_bind (self->channel, path, type, self->settings, name);
  g_free (path);
}



static void
shopno_tasks_plugin_load_settings (ShopnoTasksPlugin *self)
{
  GError *error = NULL;

  if (!xfconf_init (&error))
    {
      g_warning ("Failed to connect to xfconf, settings will not be saved: %s", error->message);
      g_error_free (error);
      return;
    }

  self->channel = xfconf_channel_get ("xfce4-panel");

  shopno_tasks_plugin_bind (self, "button-mode", G_TYPE_UINT);
}



/*
 * Layout
 */

/* Changing the panel's mode or edge leaves its size alone, so the panel
 * sends no size-changed then: every handler below lays the buttons out */
static void
shopno_tasks_plugin_update_layout (ShopnoTasksPlugin *self)
{
  XfcePanelPlugin *plugin = XFCE_PANEL_PLUGIN (self);
  ShopnoTasksList *list = SHOPNO_TASKS_LIST (self->list);
  ShopnoTasksEdge  edge;
  gint             size;
  gint             icon_size;

  size = xfce_panel_plugin_get_size (plugin) / xfce_panel_plugin_get_nrows (plugin);
  icon_size = xfce_panel_plugin_get_icon_size (plugin);

  if (xfce_panel_plugin_get_mode (plugin) == XFCE_PANEL_PLUGIN_MODE_DESKBAR)
    {
      size = MIN (size, DESKBAR_ROW_SIZE);
      icon_size = MIN (icon_size, size - DESKBAR_ROW_PADDING);
    }

  gtk_orientable_set_orientation (GTK_ORIENTABLE (self->list), xfce_panel_plugin_get_orientation (plugin));
  shopno_tasks_list_set_titles_allowed (list, xfce_panel_plugin_get_mode (plugin) != XFCE_PANEL_PLUGIN_MODE_VERTICAL);
  shopno_tasks_list_set_size (list, size, icon_size);

  /* The arrow points away from the edge the panel is on */
  switch (xfce_panel_plugin_arrow_type (plugin))
    {
    case GTK_ARROW_DOWN:
      edge = SHOPNO_TASKS_EDGE_TOP;
      break;

    case GTK_ARROW_LEFT:
      edge = SHOPNO_TASKS_EDGE_RIGHT;
      break;

    case GTK_ARROW_RIGHT:
      edge = SHOPNO_TASKS_EDGE_LEFT;
      break;

    default:
      edge = SHOPNO_TASKS_EDGE_BOTTOM;
      break;
    }

  shopno_tasks_list_set_edge (list, edge);
}



/*
 * XfcePanelPlugin
 */

static void
shopno_tasks_plugin_construct (XfcePanelPlugin *plugin)
{
  ShopnoTasksPlugin *self = (ShopnoTasksPlugin *) plugin;

  xfce_textdomain (GETTEXT_PACKAGE, PACKAGE_LOCALE_DIR, "UTF-8");

  xfce_panel_plugin_menu_show_configure (plugin);
  xfce_panel_plugin_menu_show_about (plugin);

  shopno_tasks_plugin_load_settings (self);
  shopno_tasks_style_init (gtk_widget_get_screen (GTK_WIDGET (plugin)));

  /* Before the first XfwScreen: the window manager then takes window
   * switches from the panel as the user's own */
  xfw_set_client_type (XFW_CLIENT_TYPE_PAGER);

  self->list = shopno_tasks_list_new (self->settings);
  gtk_container_add (GTK_CONTAINER (plugin), self->list);
  gtk_widget_show (self->list);

  shopno_tasks_plugin_update_layout (self);
}



static void
shopno_tasks_plugin_free_data (XfcePanelPlugin *plugin)
{
  ShopnoTasksPlugin *self = (ShopnoTasksPlugin *) plugin;

  if (self->channel != NULL)
    {
      xfconf_g_property_unbind_all (self->settings);
      xfconf_shutdown ();
    }

  g_object_unref (self->settings);
}



static gboolean
shopno_tasks_plugin_size_changed (XfcePanelPlugin *plugin,
                                  gint             size)
{
  shopno_tasks_plugin_update_layout ((ShopnoTasksPlugin *) plugin);

  return TRUE;
}



static void
shopno_tasks_plugin_mode_changed (XfcePanelPlugin     *plugin,
                                  XfcePanelPluginMode  mode)
{
  shopno_tasks_plugin_update_layout ((ShopnoTasksPlugin *) plugin);
}



static void
shopno_tasks_plugin_nrows_changed (XfcePanelPlugin *plugin,
                                   guint            rows)
{
  shopno_tasks_plugin_update_layout ((ShopnoTasksPlugin *) plugin);
}



static void
shopno_tasks_plugin_screen_position_changed (XfcePanelPlugin    *plugin,
                                             XfceScreenPosition  position)
{
  shopno_tasks_plugin_update_layout ((ShopnoTasksPlugin *) plugin);
}



static void
shopno_tasks_plugin_configure_plugin (XfcePanelPlugin *plugin)
{
  GtkWidget *dialog;

  dialog = shopno_tasks_dialog_new (GTK_WINDOW (gtk_widget_get_toplevel (GTK_WIDGET (plugin))),
                                    ((ShopnoTasksPlugin *) plugin)->settings);

  xfce_panel_plugin_block_menu (plugin);
  g_signal_connect_swapped (dialog, "destroy", G_CALLBACK (xfce_panel_plugin_unblock_menu), plugin);
  gtk_widget_show (dialog);
}



static void
shopno_tasks_plugin_about (XfcePanelPlugin *plugin)
{
  const gchar *authors[] = { "FA Saikat <fahimabrar.saikat@gmail.com>", NULL };

  gtk_show_about_dialog (NULL,
                         "program-name", _("Shopno Tasks"),
                         "version", PACKAGE_VERSION,
                         "comments", _("A modern window buttons plugin for Xfce"),
                         "website", "https://github.com/fa-saikat/xfce4-shopno-tasklist-plugin",
                         "license-type", GTK_LICENSE_GPL_2_0,
                         "authors", authors,
                         "logo-icon-name", "shopno-tasklist",
                         NULL);
}



static void
shopno_tasks_plugin_class_init (ShopnoTasksPluginClass *klass)
{
  XfcePanelPluginClass *plugin_class = XFCE_PANEL_PLUGIN_CLASS (klass);

  plugin_class->construct = shopno_tasks_plugin_construct;
  plugin_class->free_data = shopno_tasks_plugin_free_data;
  plugin_class->size_changed = shopno_tasks_plugin_size_changed;
  plugin_class->mode_changed = shopno_tasks_plugin_mode_changed;
  plugin_class->nrows_changed = shopno_tasks_plugin_nrows_changed;
  plugin_class->screen_position_changed = shopno_tasks_plugin_screen_position_changed;
  plugin_class->configure_plugin = shopno_tasks_plugin_configure_plugin;
  plugin_class->about = shopno_tasks_plugin_about;
}



static void
shopno_tasks_plugin_init (ShopnoTasksPlugin *self)
{
  self->settings = shopno_tasks_settings_new ();
}
