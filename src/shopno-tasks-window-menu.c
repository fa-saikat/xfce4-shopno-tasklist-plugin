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

#include "shopno-tasks-button.h"
#include "shopno-tasks-window-menu.h"

/* Titles are cut off after this many characters */
#define TITLE_CHARS 50

#define ICON_SIZE 16



static void
item_activate (GtkMenuItem *item,
               XfwWindow   *window)
{
  GError *error = NULL;

  if (!xfw_window_activate (window, NULL, gtk_get_current_event_time (), &error))
    {
      g_warning ("Could not switch to window \"%s\": %s",
                 xfw_window_get_name (window), error->message);
      g_error_free (error);
    }
}



static gboolean
item_button_release (GtkWidget      *item,
                     GdkEventButton *event,
                     XfwWindow      *window)
{
  GtkWidget *menu;
  GtkWidget *anchor;

  if (event->button != GDK_BUTTON_SECONDARY)
    return GDK_EVENT_PROPAGATE;

  /* Right-click: close the list and open the window's own menu in its
   * place, as on a button */
  menu = gtk_widget_get_parent (item);
  anchor = gtk_menu_get_attach_widget (GTK_MENU (menu));

  /* The button can go away while its menu is open */
  if (anchor == NULL)
    return GDK_EVENT_STOP;

  /* Cancelling also emits "selection-done", which destroys the list;
   * deactivating only hides it */
  g_object_ref (window);
  gtk_menu_shell_cancel (GTK_MENU_SHELL (menu));
  shopno_tasks_popup_window_menu (anchor, window, (GdkEvent *) event);
  g_object_unref (window);

  return GDK_EVENT_STOP;
}



GtkWidget *
shopno_tasks_window_menu_item_new (XfwWindow *window)
{
  GtkWidget     *item, *box, *image, *label;
  PangoAttrList *attributes;

  item = gtk_menu_item_new ();
  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_container_add (GTK_CONTAINER (item), box);

  image = gtk_image_new ();
  shopno_tasks_window_set_image (window, GTK_IMAGE (image), ICON_SIZE);
  gtk_box_pack_start (GTK_BOX (box), image, FALSE, FALSE, 0);

  label = gtk_label_new (shopno_tasks_window_get_title (window));
  gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
  gtk_label_set_max_width_chars (GTK_LABEL (label), TITLE_CHARS);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_box_pack_start (GTK_BOX (box), label, TRUE, TRUE, 0);

  if (xfw_window_is_minimized (window))
    {
      /* Minimized windows step back, as on the panel */
      gtk_widget_set_opacity (image, 0.6);
      gtk_widget_set_opacity (label, 0.6);
    }
  else if (xfw_window_is_active (window))
    {
      attributes = pango_attr_list_new ();
      pango_attr_list_insert (attributes, pango_attr_weight_new (PANGO_WEIGHT_BOLD));
      gtk_label_set_attributes (GTK_LABEL (label), attributes);
      pango_attr_list_unref (attributes);
    }

  gtk_widget_show_all (item);

  return item;
}



GtkWidget *
shopno_tasks_window_menu_new (GtkWidget *anchor,
                              GPtrArray *windows)
{
  GtkWidget *menu, *item;
  XfwWindow *window;
  guint      i;

  menu = gtk_menu_new ();
  gtk_menu_attach_to_widget (GTK_MENU (menu), anchor, NULL);
  g_signal_connect (menu, "selection-done", G_CALLBACK (gtk_widget_destroy), NULL);

  for (i = 0; i < windows->len; i++)
    {
      window = g_ptr_array_index (windows, i);
      item = shopno_tasks_window_menu_item_new (window);

      /* The item holds the window for as long as the menu is open */
      g_signal_connect_data (item, "activate", G_CALLBACK (item_activate),
                             g_object_ref (window), (GClosureNotify) (void (*) (void)) g_object_unref, 0);
      g_signal_connect (item, "button-release-event", G_CALLBACK (item_button_release), window);
      gtk_menu_shell_append (GTK_MENU_SHELL (menu), item);
    }

  return menu;
}
