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
#include <libxfce4panel/libxfce4panel.h>
#include <libxfce4windowingui/libxfce4windowingui.h>

#include "shopno-tasks-button.h"

/* Titled buttons are this many characters wide; longer titles are cut
 * short with an ellipsis */
#define TITLE_CHARS 20

struct _ShopnoTasksButton
{
  GtkToggleButton  __parent__;

  XfwWindow          *window;
  ShopnoTasksCapture *capture;

  GtkWidget       *box;
  GtkWidget       *icon;
  GtkWidget       *title;

  gboolean         show_title;
  gint             size;
  gint             icon_size;

  /* The width the button needs to show at least the icon and "…" */
  gint             title_min_width;
};

G_DEFINE_FINAL_TYPE (ShopnoTasksButton, shopno_tasks_button, GTK_TYPE_TOGGLE_BUTTON)



const gchar *
shopno_tasks_window_get_title (XfwWindow *window)
{
  const gchar *name = xfw_window_get_name (window);

  if (name == NULL || *name == '\0')
    return _("Untitled window");

  return name;
}



void
shopno_tasks_window_set_image (XfwWindow *window,
                               GtkImage  *image,
                               gint       size)
{
  gint             scale = gtk_widget_get_scale_factor (GTK_WIDGET (image));
  GdkPixbuf       *pixbuf;
  cairo_surface_t *surface;

  /* Owned by the window */
  pixbuf = xfw_window_get_icon (window, size, scale);
  if (pixbuf == NULL)
    {
      gtk_image_set_from_icon_name (image, "application-x-executable", GTK_ICON_SIZE_BUTTON);
      gtk_image_set_pixel_size (image, size);
      return;
    }

  surface = gdk_cairo_surface_create_from_pixbuf (pixbuf, scale, NULL);
  gtk_image_set_from_surface (image, surface);
  cairo_surface_destroy (surface);
}



static void
shopno_tasks_button_update_icon (ShopnoTasksButton *self)
{
  if (self->icon_size > 0)
    shopno_tasks_window_set_image (self->window, GTK_IMAGE (self->icon), self->icon_size);
}



static void
shopno_tasks_button_update_name (ShopnoTasksButton *self)
{
  const gchar *title = shopno_tasks_window_get_title (self->window);

  gtk_label_set_text (GTK_LABEL (self->title), title);

  /* The preview shows the title on screen; this is for screen readers, as
   * the button may show an icon only */
  atk_object_set_name (gtk_widget_get_accessible (GTK_WIDGET (self)), title);
}



static void
shopno_tasks_button_update_state (ShopnoTasksButton *self)
{
  GtkStyleContext *context = gtk_widget_get_style_context (GTK_WIDGET (self));
  XfwWindowState   state = xfw_window_get_state (self->window);

  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (self),
                                (state & XFW_WINDOW_STATE_ACTIVE) != 0
                                && (state & XFW_WINDOW_STATE_MINIMIZED) == 0);

  if ((state & XFW_WINDOW_STATE_MINIMIZED) != 0)
    gtk_style_context_add_class (context, "minimized");
  else
    gtk_style_context_remove_class (context, "minimized");

  if ((state & XFW_WINDOW_STATE_URGENT) != 0)
    gtk_style_context_add_class (context, "urgent");
  else
    gtk_style_context_remove_class (context, "urgent");
}



static void
shopno_tasks_button_state_changed (XfwWindow         *window,
                                   XfwWindowState     changed_mask,
                                   XfwWindowState     new_state,
                                   ShopnoTasksButton *self)
{
  shopno_tasks_button_update_state (self);
}



/*
 * Clicks
 */

/* Click a window to bring it up, and click the window in front to put it
 * away, as with the panel's own Window Buttons */
static void
shopno_tasks_button_activate_window (ShopnoTasksButton *self,
                                     guint32            timestamp)
{
  GError *error = NULL;
  gboolean ok;

  if (xfw_window_is_active (self->window) && !xfw_window_is_minimized (self->window))
    ok = xfw_window_set_minimized (self->window, TRUE, &error);
  else
    ok = xfw_window_activate (self->window, NULL, timestamp, &error);

  if (!ok)
    {
      g_warning ("Could not switch to window \"%s\": %s",
                 xfw_window_get_name (self->window), error->message);
      g_error_free (error);
    }
}



void
shopno_tasks_popup_menu (GtkWidget *anchor,
                         GtkWidget *menu,
                         GdkEvent  *event)
{
  GtkWidget *plugin;

  /* The panel places the menu and keeps an autohiding panel up meanwhile;
   * the preview tool has no panel */
  plugin = gtk_widget_get_ancestor (anchor, XFCE_TYPE_PANEL_PLUGIN);

  /* GTK destroys the menu of a widget that goes away without closing it
   * first, and the menu would keep its hold on the pointer. The button goes
   * away when its window closes. */
  g_signal_connect_object (anchor, "unrealize", G_CALLBACK (gtk_menu_shell_cancel), menu, G_CONNECT_SWAPPED);

  if (plugin != NULL)
    xfce_panel_plugin_popup_menu (XFCE_PANEL_PLUGIN (plugin), GTK_MENU (menu), anchor, event);
  else
    gtk_menu_popup_at_widget (GTK_MENU (menu), anchor, GDK_GRAVITY_NORTH_WEST, GDK_GRAVITY_SOUTH_WEST, event);
}



void
shopno_tasks_popup_window_menu (GtkWidget *anchor,
                                XfwWindow *window,
                                GdkEvent  *event)
{
  GtkWidget *menu;

  menu = xfw_window_action_menu_new (window);
  gtk_menu_attach_to_widget (GTK_MENU (menu), anchor, NULL);
  g_signal_connect (menu, "selection-done", G_CALLBACK (gtk_widget_destroy), NULL);

  shopno_tasks_popup_menu (anchor, menu, event);
}



static gboolean
shopno_tasks_button_button_press_event (GtkWidget      *widget,
                                        GdkEventButton *event)
{
  ShopnoTasksButton *self = SHOPNO_TASKS_BUTTON (widget);

  if (event->type != GDK_BUTTON_PRESS)
    return GDK_EVENT_STOP;

  /* Ctrl+right-click is the panel's own menu */
  if (event->button == GDK_BUTTON_SECONDARY && (event->state & GDK_CONTROL_MASK) == 0)
    {
      shopno_tasks_popup_window_menu (widget, self->window, (GdkEvent *) event);
      return GDK_EVENT_STOP;
    }

  /* The checked state follows the window, never the click, so the button
   * does not toggle itself */
  if (event->button == GDK_BUTTON_PRIMARY)
    return GDK_EVENT_STOP;

  return GDK_EVENT_PROPAGATE;
}



static gboolean
shopno_tasks_button_button_release_event (GtkWidget      *widget,
                                          GdkEventButton *event)
{
  ShopnoTasksButton *self = SHOPNO_TASKS_BUTTON (widget);
  GtkAllocation      alloc;

  if (event->button != GDK_BUTTON_PRIMARY)
    return GDK_EVENT_PROPAGATE;

  /* Only when released over the button */
  gtk_widget_get_allocation (widget, &alloc);
  if (event->x < 0 || event->y < 0 || event->x >= alloc.width || event->y >= alloc.height)
    return GDK_EVENT_STOP;

  shopno_tasks_button_activate_window (self, event->time);

  return GDK_EVENT_STOP;
}



/*
 * GtkWidget
 */

/* Tell the window manager where the button is, for the minimize animation */
static void
shopno_tasks_button_size_allocate (GtkWidget     *widget,
                                   GtkAllocation *allocation)
{
  ShopnoTasksButton *self = SHOPNO_TASKS_BUTTON (widget);
  GdkWindow         *window;

  /* Squeezed below the icon and "…", the button shows its icon only */
  if (self->show_title)
    gtk_widget_set_child_visible (self->title, allocation->width >= self->title_min_width);

  GTK_WIDGET_CLASS (shopno_tasks_button_parent_class)->size_allocate (widget, allocation);

  window = gtk_widget_get_window (widget);
  if (window != NULL && gtk_widget_get_mapped (widget))
    xfw_window_set_button_geometry (self->window, window, allocation, NULL);
}



static void
shopno_tasks_button_map (GtkWidget *widget)
{
  GtkAllocation alloc;

  GTK_WIDGET_CLASS (shopno_tasks_button_parent_class)->map (widget);

  gtk_widget_get_allocation (widget, &alloc);
  xfw_window_set_button_geometry (SHOPNO_TASKS_BUTTON (widget)->window,
                                  gtk_widget_get_window (widget), &alloc, NULL);
}



/* The width of TITLE_CHARS average characters in the button's font */
static gint
shopno_tasks_button_get_title_width (ShopnoTasksButton *self)
{
  PangoContext     *context = gtk_widget_get_pango_context (self->title);
  PangoFontMetrics *metrics;
  gint              char_width;

  metrics = pango_context_get_metrics (context, pango_context_get_font_description (context),
                                       pango_context_get_language (context));
  char_width = pango_font_metrics_get_approximate_char_width (metrics);
  pango_font_metrics_unref (metrics);

  return PANGO_PIXELS (char_width * TITLE_CHARS);
}



static void
shopno_tasks_button_get_preferred_width (GtkWidget *widget,
                                         gint      *minimum,
                                         gint      *natural)
{
  ShopnoTasksButton *self = SHOPNO_TASKS_BUTTON (widget);
  gint               title_natural;

  GTK_WIDGET_CLASS (shopno_tasks_button_parent_class)->get_preferred_width (widget, minimum, natural);

  if (self->show_title)
    {
      /* Every titled button is as wide as TITLE_CHARS, so the buttons line
       * up and do not jump about as titles change */
      gtk_widget_get_preferred_width (self->title, NULL, &title_natural);
      *natural += shopno_tasks_button_get_title_width (self) - title_natural;
      self->title_min_width = *minimum;
    }

  if (self->size <= 0)
    return;

  /* Square without a title, so icons line up on the panel. With a title,
   * the button can shrink down to the same square when the panel runs out
   * of room. */
  if (self->show_title)
    *minimum = MIN (*minimum, self->size);
  else
    *minimum = MAX (*minimum, self->size);

  *natural = MAX (*natural, *minimum);
}



static void
shopno_tasks_button_get_preferred_height (GtkWidget *widget,
                                          gint      *minimum,
                                          gint      *natural)
{
  ShopnoTasksButton *self = SHOPNO_TASKS_BUTTON (widget);

  GTK_WIDGET_CLASS (shopno_tasks_button_parent_class)->get_preferred_height (widget, minimum, natural);

  if (self->size > 0)
    {
      *minimum = MAX (*minimum, self->size);
      *natural = MAX (*natural, self->size);
    }
}



static void
shopno_tasks_button_scale_factor_changed (ShopnoTasksButton *self)
{
  shopno_tasks_button_update_icon (self);
}



/*
 * GObject
 */

static void
shopno_tasks_button_dispose (GObject *object)
{
  ShopnoTasksButton *self = SHOPNO_TASKS_BUTTON (object);

  if (self->window != NULL)
    {
      g_signal_handlers_disconnect_by_data (self->window, self);
      g_clear_object (&self->window);
    }
  g_clear_object (&self->capture);

  G_OBJECT_CLASS (shopno_tasks_button_parent_class)->dispose (object);
}



static void
shopno_tasks_button_class_init (ShopnoTasksButtonClass *klass)
{
  GObjectClass   *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose = shopno_tasks_button_dispose;

  widget_class->button_press_event = shopno_tasks_button_button_press_event;
  widget_class->button_release_event = shopno_tasks_button_button_release_event;
  widget_class->size_allocate = shopno_tasks_button_size_allocate;
  widget_class->map = shopno_tasks_button_map;
  widget_class->get_preferred_width = shopno_tasks_button_get_preferred_width;
  widget_class->get_preferred_height = shopno_tasks_button_get_preferred_height;
}



static void
shopno_tasks_button_init (ShopnoTasksButton *self)
{
  GtkWidget *widget = GTK_WIDGET (self);

  /* Like the panel's own buttons */
  gtk_button_set_relief (GTK_BUTTON (self), GTK_RELIEF_NONE);
  gtk_widget_set_focus_on_click (widget, FALSE);

  /* The title fills the button, but the button does not fill the panel */
  gtk_widget_set_hexpand (widget, FALSE);
  gtk_widget_set_vexpand (widget, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (widget), "shopno-tasks-button");

  self->show_title = TRUE;

  self->box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_container_add (GTK_CONTAINER (self), self->box);

  self->icon = gtk_image_new ();
  gtk_box_pack_start (GTK_BOX (self->box), self->icon, FALSE, FALSE, 0);

  self->title = gtk_label_new (NULL);
  gtk_label_set_ellipsize (GTK_LABEL (self->title), PANGO_ELLIPSIZE_END);
  gtk_label_set_max_width_chars (GTK_LABEL (self->title), TITLE_CHARS);
  gtk_label_set_xalign (GTK_LABEL (self->title), 0.0);
  gtk_box_pack_start (GTK_BOX (self->box), self->title, TRUE, TRUE, 0);

  gtk_widget_show_all (self->box);
  gtk_widget_set_no_show_all (self->title, TRUE);

  g_signal_connect (self, "notify::scale-factor",
                    G_CALLBACK (shopno_tasks_button_scale_factor_changed), NULL);
}



GtkWidget *
shopno_tasks_button_new (XfwWindow *window)
{
  ShopnoTasksButton *self;

  g_return_val_if_fail (XFW_IS_WINDOW (window), NULL);

  self = g_object_new (SHOPNO_TYPE_TASKS_BUTTON, NULL);
  self->window = g_object_ref (window);
  self->capture = shopno_tasks_capture_get (window);

  g_signal_connect_swapped (window, "name-changed",
                            G_CALLBACK (shopno_tasks_button_update_name), self);
  g_signal_connect_swapped (window, "icon-changed",
                            G_CALLBACK (shopno_tasks_button_update_icon), self);
  g_signal_connect (window, "state-changed",
                    G_CALLBACK (shopno_tasks_button_state_changed), self);

  shopno_tasks_button_update_name (self);
  shopno_tasks_button_update_state (self);

  return GTK_WIDGET (self);
}



XfwWindow *
shopno_tasks_button_get_window (ShopnoTasksButton *button)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_BUTTON (button), NULL);

  return button->window;
}



ShopnoTasksCapture *
shopno_tasks_button_get_capture (ShopnoTasksButton *button)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_BUTTON (button), NULL);

  return button->capture;
}



void
shopno_tasks_button_set_show_title (ShopnoTasksButton *button,
                                    gboolean           show_title)
{
  GtkStyleContext *context;

  g_return_if_fail (SHOPNO_IS_TASKS_BUTTON (button));

  button->show_title = show_title;
  gtk_widget_set_visible (button->title, show_title);
  gtk_widget_set_halign (button->icon, show_title ? GTK_ALIGN_START : GTK_ALIGN_CENTER);
  gtk_box_set_child_packing (GTK_BOX (button->box), button->icon, !show_title, !show_title, 0, GTK_PACK_START);

  context = gtk_widget_get_style_context (GTK_WIDGET (button));
  if (show_title)
    gtk_style_context_remove_class (context, "icon-only");
  else
    gtk_style_context_add_class (context, "icon-only");

  gtk_widget_queue_resize (GTK_WIDGET (button));
}



void
shopno_tasks_button_set_size (ShopnoTasksButton *button,
                              gint               size,
                              gint               icon_size)
{
  g_return_if_fail (SHOPNO_IS_TASKS_BUTTON (button));

  button->size = size;

  if (icon_size != button->icon_size)
    {
      button->icon_size = icon_size;
      shopno_tasks_button_update_icon (button);
    }

  gtk_widget_queue_resize (GTK_WIDGET (button));
}
