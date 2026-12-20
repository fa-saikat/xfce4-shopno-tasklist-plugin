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
#include <libxfce4ui/libxfce4ui.h>

#include "shopno-tasks-dialog.h"

#define BINDING_FLAGS (G_BINDING_BIDIRECTIONAL | G_BINDING_SYNC_CREATE)



static void
shopno_tasks_dialog_response (GtkWidget *dialog,
                              gint       response)
{
  gtk_widget_destroy (dialog);
}



/* A labelled choice, kept in step with a setting that is the number of the
 * chosen entry */
static void
shopno_tasks_dialog_add_combo (GtkWidget           *grid,
                               gint                 row,
                               const gchar         *text,
                               const gchar *const  *choices,
                               ShopnoTasksSettings *settings,
                               const gchar         *property)
{
  GtkWidget *label, *combo;

  label = gtk_label_new_with_mnemonic (text);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_grid_attach (GTK_GRID (grid), label, 0, row, 1, 1);

  combo = gtk_combo_box_text_new ();
  for (; *choices != NULL; choices++)
    gtk_combo_box_text_append_text (GTK_COMBO_BOX_TEXT (combo), *choices);
  gtk_widget_set_hexpand (combo, TRUE);
  gtk_label_set_mnemonic_widget (GTK_LABEL (label), combo);
  gtk_grid_attach (GTK_GRID (grid), combo, 1, row, 1, 1);
  g_object_bind_property (settings, property, combo, "active", BINDING_FLAGS);
}



GtkWidget *
shopno_tasks_dialog_new (GtkWindow           *parent,
                         ShopnoTasksSettings *settings)
{
  /* In the order of the enums in shopno-tasks-settings.h */
  const gchar *const button_modes[] = { _("Icons"), _("Icons and titles"), NULL };
  const gchar *const groupings[] = { _("Never"), _("When the panel is full"), _("Always"), NULL };
  const gchar *const middle_clicks[] = { _("Does nothing"), _("Closes the window, or the whole group"),
                                         _("Opens a new window"), NULL };
  GtkWidget         *dialog;
  GtkWidget         *grid;
  GtkWidget         *label;

  g_return_val_if_fail (SHOPNO_IS_TASKS_SETTINGS (settings), NULL);

  dialog = xfce_titled_dialog_new_with_mixed_buttons (_("Shopno Tasks"), parent,
                                                      GTK_DIALOG_DESTROY_WITH_PARENT,
                                                      "window-close-symbolic", _("_Close"), GTK_RESPONSE_CLOSE,
                                                      NULL);
  gtk_window_set_icon_name (GTK_WINDOW (dialog), "shopno-tasklist");
  gtk_window_set_position (GTK_WINDOW (dialog), GTK_WIN_POS_CENTER);
  g_signal_connect (dialog, "response", G_CALLBACK (shopno_tasks_dialog_response), NULL);

  grid = gtk_grid_new ();
  gtk_grid_set_row_spacing (GTK_GRID (grid), 6);
  gtk_grid_set_column_spacing (GTK_GRID (grid), 12);
  gtk_container_set_border_width (GTK_CONTAINER (grid), 12);
  gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (dialog))), grid, TRUE, TRUE, 0);

  shopno_tasks_dialog_add_combo (grid, 0, _("_Buttons show:"), button_modes, settings, "button-mode");

  label = gtk_label_new (_("Titles are not shown on a vertical panel."));
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_style_context_add_class (gtk_widget_get_style_context (label), "dim-label");
  gtk_grid_attach (GTK_GRID (grid), label, 0, 1, 2, 1);

  shopno_tasks_dialog_add_combo (grid, 2, _("_Group windows by application:"), groupings, settings, "grouping");
  shopno_tasks_dialog_add_combo (grid, 3, _("_Middle-click:"), middle_clicks, settings, "middle-click");

  gtk_widget_show_all (grid);

  return dialog;
}
