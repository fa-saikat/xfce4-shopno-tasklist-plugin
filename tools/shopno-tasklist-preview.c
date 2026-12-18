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

/* Shows the window buttons in a normal window, for working on them
 * without reinstalling the plugin and restarting the panel. Settings are
 * not saved. */

#include "config.h"

#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include <libxfce4windowing/libxfce4windowing.h>

#include "shopno-tasks-dialog.h"
#include "shopno-tasks-list.h"
#include "shopno-tasks-settings.h"
#include "shopno-tasks-style.h"

static gint     size = 40;
static gint     icon_size = 24;
static gint     rows = 1;
static gboolean vertical;
static gboolean deskbar;
static gboolean icons_only;

static const GOptionEntry entries[] =
{
  { "size", 's', 0, G_OPTION_ARG_INT, &size, "Panel size in pixels (default 40)", "PX" },
  { "icon-size", 'i', 0, G_OPTION_ARG_INT, &icon_size, "Icon size in pixels (default 24)", "PX" },
  { "rows", 'r', 0, G_OPTION_ARG_INT, &rows, "Number of panel rows (default 1)", "N" },
  { "vertical", 'v', 0, G_OPTION_ARG_NONE, &vertical, "Lay the buttons out like a vertical panel", NULL },
  { "deskbar", 'd', 0, G_OPTION_ARG_NONE, &deskbar, "Lay the buttons out like a deskbar panel", NULL },
  { "icons-only", 'n', 0, G_OPTION_ARG_NONE, &icons_only, "Start with icons only", NULL },
  { NULL }
};



static void
open_dialog (GtkButton           *button,
             ShopnoTasksSettings *settings)
{
  GtkWidget *dialog;

  dialog = shopno_tasks_dialog_new (GTK_WINDOW (gtk_widget_get_toplevel (GTK_WIDGET (button))), settings);
  gtk_widget_show (dialog);
}



int
main (int    argc,
      char **argv)
{
  ShopnoTasksSettings *settings;
  GError              *error = NULL;
  GtkWidget           *window;
  GtkWidget           *box;
  GtkWidget           *list;
  GtkWidget           *button;

  if (!gtk_init_with_args (&argc, &argv, NULL, entries, NULL, &error))
    {
      g_printerr ("%s\n", error->message);
      g_error_free (error);
      return 1;
    }

  xfw_set_client_type (XFW_CLIENT_TYPE_PAGER);
  shopno_tasks_style_init (gdk_screen_get_default ());

  settings = shopno_tasks_settings_new ();
  if (icons_only)
    g_object_set (settings, "button-mode", SHOPNO_TASKS_BUTTON_MODE_ICON, NULL);

  window = gtk_window_new (GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title (GTK_WINDOW (window), "Shopno Tasks preview");
  /* Out of its own list */
  gtk_window_set_skip_taskbar_hint (GTK_WINDOW (window), TRUE);
  g_signal_connect (window, "destroy", G_CALLBACK (gtk_main_quit), NULL);

  box = gtk_box_new (vertical ? GTK_ORIENTATION_HORIZONTAL : GTK_ORIENTATION_VERTICAL, 6);
  gtk_container_add (GTK_CONTAINER (window), box);

  /* A deskbar is a vertical panel too */
  vertical = vertical || deskbar;

  list = shopno_tasks_list_new (settings);
  shopno_tasks_list_set_panel (SHOPNO_TASKS_LIST (list),
                               vertical ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL,
                               deskbar, rows, size, icon_size);
  shopno_tasks_list_set_edge (SHOPNO_TASKS_LIST (list), vertical ? SHOPNO_TASKS_EDGE_LEFT : SHOPNO_TASKS_EDGE_BOTTOM);
  gtk_box_pack_start (GTK_BOX (box), list, TRUE, TRUE, 0);

  button = gtk_button_new_with_label ("Properties…");
  gtk_widget_set_halign (button, GTK_ALIGN_START);
  g_signal_connect (button, "clicked", G_CALLBACK (open_dialog), settings);
  gtk_box_pack_end (GTK_BOX (box), button, FALSE, FALSE, 0);

  gtk_widget_show_all (window);
  gtk_main ();

  g_object_unref (settings);

  return 0;
}
