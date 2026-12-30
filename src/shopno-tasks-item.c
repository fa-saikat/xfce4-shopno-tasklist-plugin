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

#include "shopno-tasks-item.h"

/* Titled buttons are this many characters wide; longer titles are cut
 * short with an ellipsis */
#define TITLE_CHARS 20

/* The progress bar: its thickness, its distance from the screen edge, which
 * leaves room for the active-window mark, and from the button's ends */
#define PROGRESS_THICKNESS 3
#define PROGRESS_OFFSET 5
#define PROGRESS_INSET 4

typedef struct
{
  GtkWidget *box;
  GtkWidget *overlay;
  GtkWidget *icon;
  GtkWidget *count;
  GtkWidget *title;

  gboolean   show_title;
  gint       size;
  gint       icon_size;

  /* The width the button needs to show at least the icon and "…" */
  gint       title_min_width;

  /* Below 0 for none */
  gdouble          progress;
  ShopnoTasksEdge  edge;
}
ShopnoTasksItemPrivate;

enum
{
  MIDDLE_CLICKED,
  N_SIGNALS
};

static guint signals[N_SIGNALS];

G_DEFINE_ABSTRACT_TYPE_WITH_PRIVATE (ShopnoTasksItem, shopno_tasks_item, GTK_TYPE_TOGGLE_BUTTON)



/*
 * GtkWidget
 */

static gboolean
shopno_tasks_item_button_press_event (GtkWidget      *widget,
                                      GdkEventButton *event)
{
  /* The release does it. GtkButton only knows the primary button. */
  if (event->button == GDK_BUTTON_MIDDLE)
    return GDK_EVENT_STOP;

  return GDK_EVENT_PROPAGATE;
}



static gboolean
shopno_tasks_item_button_release_event (GtkWidget      *widget,
                                        GdkEventButton *event)
{
  if (event->button != GDK_BUTTON_MIDDLE)
    return GDK_EVENT_PROPAGATE;

  /* Only when released over the button */
  if (event->x >= 0 && event->x < gtk_widget_get_allocated_width (widget)
      && event->y >= 0 && event->y < gtk_widget_get_allocated_height (widget))
    g_signal_emit (widget, signals[MIDDLE_CLICKED], 0, event->time);

  return GDK_EVENT_STOP;
}



static void
shopno_tasks_item_size_allocate (GtkWidget     *widget,
                                 GtkAllocation *allocation)
{
  ShopnoTasksItemPrivate *priv = shopno_tasks_item_get_instance_private (SHOPNO_TASKS_ITEM (widget));

  /* Squeezed below the icon and "…", the button shows its icon only */
  if (priv->show_title)
    gtk_widget_set_child_visible (priv->title, allocation->width >= priv->title_min_width);

  GTK_WIDGET_CLASS (shopno_tasks_item_parent_class)->size_allocate (widget, allocation);
}



/* A bar with round ends */
static void
shopno_tasks_item_fill_bar (cairo_t       *cr,
                            gdouble        x,
                            gdouble        y,
                            gdouble        width,
                            gdouble        height,
                            const GdkRGBA *color)
{
  gdouble radius = MIN (width, height) / 2.0;

  cairo_new_sub_path (cr);
  cairo_arc (cr, x + width - radius, y + radius, radius, -G_PI / 2, 0);
  cairo_arc (cr, x + width - radius, y + height - radius, radius, 0, G_PI / 2);
  cairo_arc (cr, x + radius, y + height - radius, radius, G_PI / 2, G_PI);
  cairo_arc (cr, x + radius, y + radius, radius, G_PI, 3 * G_PI / 2);
  cairo_close_path (cr);
  gdk_cairo_set_source_rgba (cr, color);
  cairo_fill (cr);
}



/* The theme's accent colour on a faint track, along the side of the button
 * that faces the screen edge. Across a vertical panel it fills from the
 * bottom up, along a horizontal one in the reading direction. */
static void
shopno_tasks_item_draw_progress (ShopnoTasksItem *self,
                                 cairo_t         *cr)
{
  ShopnoTasksItemPrivate *priv = shopno_tasks_item_get_instance_private (self);
  GtkWidget              *widget = GTK_WIDGET (self);
  GtkStyleContext        *context = gtk_widget_get_style_context (widget);
  gint                    width = gtk_widget_get_allocated_width (widget);
  gint                    height = gtk_widget_get_allocated_height (widget);
  gboolean                vertical = priv->edge == SHOPNO_TASKS_EDGE_LEFT || priv->edge == SHOPNO_TASKS_EDGE_RIGHT;
  gdouble                 x, y, length, done;
  GdkRGBA                 track, accent;

  length = (vertical ? height : width) - 2 * PROGRESS_INSET;
  if (length < 2 * PROGRESS_THICKNESS)
    return;

  switch (priv->edge)
    {
    case SHOPNO_TASKS_EDGE_TOP:
      x = PROGRESS_INSET;
      y = PROGRESS_OFFSET;
      break;

    case SHOPNO_TASKS_EDGE_LEFT:
      x = PROGRESS_OFFSET;
      y = PROGRESS_INSET;
      break;

    case SHOPNO_TASKS_EDGE_RIGHT:
      x = width - PROGRESS_OFFSET - PROGRESS_THICKNESS;
      y = PROGRESS_INSET;
      break;

    case SHOPNO_TASKS_EDGE_BOTTOM:
    default:
      x = PROGRESS_INSET;
      y = height - PROGRESS_OFFSET - PROGRESS_THICKNESS;
      break;
    }

  /* Theme colours only */
  gtk_style_context_get_color (context, gtk_style_context_get_state (context), &track);
  track.alpha *= 0.25;
  if (!gtk_style_context_lookup_color (context, "theme_selected_bg_color", &accent))
    {
      accent = track;
      accent.alpha = 1.0;
    }

  if (vertical)
    shopno_tasks_item_fill_bar (cr, x, y, PROGRESS_THICKNESS, length, &track);
  else
    shopno_tasks_item_fill_bar (cr, x, y, length, PROGRESS_THICKNESS, &track);

  if (priv->progress <= 0.0)
    return;

  /* Never shorter than its round ends */
  done = MAX (length * priv->progress, PROGRESS_THICKNESS);

  if (vertical)
    shopno_tasks_item_fill_bar (cr, x, y + length - done, PROGRESS_THICKNESS, done, &accent);
  else if (gtk_widget_get_direction (widget) == GTK_TEXT_DIR_RTL)
    shopno_tasks_item_fill_bar (cr, x + length - done, y, done, PROGRESS_THICKNESS, &accent);
  else
    shopno_tasks_item_fill_bar (cr, x, y, done, PROGRESS_THICKNESS, &accent);
}



static gboolean
shopno_tasks_item_draw (GtkWidget *widget,
                        cairo_t   *cr)
{
  ShopnoTasksItemPrivate *priv = shopno_tasks_item_get_instance_private (SHOPNO_TASKS_ITEM (widget));

  GTK_WIDGET_CLASS (shopno_tasks_item_parent_class)->draw (widget, cr);

  if (priv->progress >= 0.0)
    shopno_tasks_item_draw_progress (SHOPNO_TASKS_ITEM (widget), cr);

  return GDK_EVENT_PROPAGATE;
}



/* The width of TITLE_CHARS average characters in the button's font */
static gint
shopno_tasks_item_get_title_width (GtkWidget *title)
{
  PangoContext     *context = gtk_widget_get_pango_context (title);
  PangoFontMetrics *metrics;
  gint              char_width;

  metrics = pango_context_get_metrics (context, pango_context_get_font_description (context),
                                       pango_context_get_language (context));
  char_width = pango_font_metrics_get_approximate_char_width (metrics);
  pango_font_metrics_unref (metrics);

  return PANGO_PIXELS (char_width * TITLE_CHARS);
}



static void
shopno_tasks_item_get_preferred_width (GtkWidget *widget,
                                         gint      *minimum,
                                         gint      *natural)
{
  ShopnoTasksItemPrivate *priv = shopno_tasks_item_get_instance_private (SHOPNO_TASKS_ITEM (widget));
  gint                    title_natural;

  GTK_WIDGET_CLASS (shopno_tasks_item_parent_class)->get_preferred_width (widget, minimum, natural);

  if (priv->show_title)
    {
      /* Every titled button is as wide as TITLE_CHARS, so the buttons line
       * up and do not jump about as titles change */
      gtk_widget_get_preferred_width (priv->title, NULL, &title_natural);
      *natural += shopno_tasks_item_get_title_width (priv->title) - title_natural;
      priv->title_min_width = *minimum;
    }

  if (priv->size <= 0)
    return;

  /* Square without a title, so icons line up on the panel. With a title,
   * the button can shrink down to the same square when the panel runs out
   * of room. */
  if (priv->show_title)
    *minimum = MIN (*minimum, priv->size);
  else
    *minimum = MAX (*minimum, priv->size);

  *natural = MAX (*natural, *minimum);
}



static void
shopno_tasks_item_get_preferred_height (GtkWidget *widget,
                                          gint      *minimum,
                                          gint      *natural)
{
  ShopnoTasksItemPrivate *priv = shopno_tasks_item_get_instance_private (SHOPNO_TASKS_ITEM (widget));

  GTK_WIDGET_CLASS (shopno_tasks_item_parent_class)->get_preferred_height (widget, minimum, natural);

  if (priv->size > 0)
    {
      *minimum = MAX (*minimum, priv->size);
      *natural = MAX (*natural, priv->size);
    }
}



/*
 * GObject
 */

static void
shopno_tasks_item_class_init (ShopnoTasksItemClass *klass)
{
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  widget_class->button_press_event = shopno_tasks_item_button_press_event;
  widget_class->button_release_event = shopno_tasks_item_button_release_event;
  widget_class->size_allocate = shopno_tasks_item_size_allocate;
  widget_class->draw = shopno_tasks_item_draw;
  widget_class->get_preferred_width = shopno_tasks_item_get_preferred_width;
  widget_class->get_preferred_height = shopno_tasks_item_get_preferred_height;

  signals[MIDDLE_CLICKED] = g_signal_new ("middle-clicked", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                                          0, NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_UINT);
}



static void
shopno_tasks_item_init (ShopnoTasksItem *self)
{
  ShopnoTasksItemPrivate *priv = shopno_tasks_item_get_instance_private (self);
  GtkWidget              *widget = GTK_WIDGET (self);

  /* Like the panel's own buttons */
  gtk_button_set_relief (GTK_BUTTON (self), GTK_RELIEF_NONE);
  gtk_widget_set_focus_on_click (widget, FALSE);

  /* The title fills the button, but the button does not fill the panel */
  gtk_widget_set_hexpand (widget, FALSE);
  gtk_widget_set_vexpand (widget, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (widget), "shopno-tasks-button");

  priv->show_title = TRUE;
  priv->progress = -1.0;
  priv->edge = SHOPNO_TASKS_EDGE_BOTTOM;

  priv->box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_container_add (GTK_CONTAINER (self), priv->box);

  priv->overlay = gtk_overlay_new ();
  gtk_widget_set_valign (priv->overlay, GTK_ALIGN_CENTER);
  gtk_box_pack_start (GTK_BOX (priv->box), priv->overlay, FALSE, FALSE, 0);

  priv->icon = gtk_image_new ();
  gtk_container_add (GTK_CONTAINER (priv->overlay), priv->icon);

  priv->count = gtk_label_new (NULL);
  gtk_widget_set_halign (priv->count, GTK_ALIGN_END);
  gtk_widget_set_valign (priv->count, GTK_ALIGN_END);
  gtk_style_context_add_class (gtk_widget_get_style_context (priv->count), "shopno-tasks-count");
  gtk_overlay_add_overlay (GTK_OVERLAY (priv->overlay), priv->count);
  gtk_overlay_set_overlay_pass_through (GTK_OVERLAY (priv->overlay), priv->count, TRUE);

  priv->title = gtk_label_new (NULL);
  gtk_label_set_ellipsize (GTK_LABEL (priv->title), PANGO_ELLIPSIZE_END);
  gtk_label_set_max_width_chars (GTK_LABEL (priv->title), TITLE_CHARS);
  gtk_label_set_xalign (GTK_LABEL (priv->title), 0.0);
  gtk_box_pack_start (GTK_BOX (priv->box), priv->title, TRUE, TRUE, 0);

  gtk_widget_show_all (priv->box);
  gtk_widget_set_no_show_all (priv->title, TRUE);
  gtk_widget_set_no_show_all (priv->count, TRUE);
  gtk_widget_hide (priv->count);

  g_signal_connect (self, "notify::scale-factor",
                    G_CALLBACK (shopno_tasks_item_update_icon), NULL);
}



void
shopno_tasks_item_update_icon (ShopnoTasksItem *item)
{
  ShopnoTasksItemPrivate *priv = shopno_tasks_item_get_instance_private (item);

  g_return_if_fail (SHOPNO_IS_TASKS_ITEM (item));

  if (priv->icon_size > 0)
    SHOPNO_TASKS_ITEM_GET_CLASS (item)->update_icon (item, GTK_IMAGE (priv->icon), priv->icon_size);
}



void
shopno_tasks_item_set_title (ShopnoTasksItem *item,
                             const gchar     *title)
{
  ShopnoTasksItemPrivate *priv = shopno_tasks_item_get_instance_private (item);

  g_return_if_fail (SHOPNO_IS_TASKS_ITEM (item));

  gtk_label_set_text (GTK_LABEL (priv->title), title);

  /* For screen readers, as the button may show an icon only */
  atk_object_set_name (gtk_widget_get_accessible (GTK_WIDGET (item)), title);
}



void
shopno_tasks_item_set_count (ShopnoTasksItem *item,
                             guint            count)
{
  ShopnoTasksItemPrivate *priv = shopno_tasks_item_get_instance_private (item);
  gchar                  *text;

  g_return_if_fail (SHOPNO_IS_TASKS_ITEM (item));

  text = g_strdup_printf ("%u", count);
  gtk_label_set_text (GTK_LABEL (priv->count), text);
  gtk_widget_set_visible (priv->count, count > 0);
  g_free (text);
}



static void
set_class (GtkWidget   *widget,
           const gchar *name,
           gboolean     set)
{
  GtkStyleContext *context = gtk_widget_get_style_context (widget);

  if (set)
    gtk_style_context_add_class (context, name);
  else
    gtk_style_context_remove_class (context, name);
}



void
shopno_tasks_item_set_state (ShopnoTasksItem *item,
                             gboolean         active,
                             gboolean         minimized,
                             gboolean         urgent)
{
  g_return_if_fail (SHOPNO_IS_TASKS_ITEM (item));

  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (item), active);
  set_class (GTK_WIDGET (item), "minimized", minimized);
  set_class (GTK_WIDGET (item), "urgent", urgent);
}



void
shopno_tasks_item_set_progress (ShopnoTasksItem *item,
                                gdouble          progress)
{
  ShopnoTasksItemPrivate *priv = shopno_tasks_item_get_instance_private (item);

  g_return_if_fail (SHOPNO_IS_TASKS_ITEM (item));

  progress = progress < 0.0 ? -1.0 : MIN (progress, 1.0);
  if (progress == priv->progress)
    return;

  priv->progress = progress;
  gtk_widget_queue_draw (GTK_WIDGET (item));
}



void
shopno_tasks_item_set_edge (ShopnoTasksItem *item,
                            ShopnoTasksEdge  edge)
{
  ShopnoTasksItemPrivate *priv = shopno_tasks_item_get_instance_private (item);

  g_return_if_fail (SHOPNO_IS_TASKS_ITEM (item));

  if (edge == priv->edge)
    return;

  priv->edge = edge;
  if (priv->progress >= 0.0)
    gtk_widget_queue_draw (GTK_WIDGET (item));
}



void
shopno_tasks_item_set_show_title (ShopnoTasksItem *item,
                                  gboolean         show_title)
{
  ShopnoTasksItemPrivate *priv = shopno_tasks_item_get_instance_private (item);

  g_return_if_fail (SHOPNO_IS_TASKS_ITEM (item));

  priv->show_title = show_title;
  gtk_widget_set_visible (priv->title, show_title);
  gtk_widget_set_halign (priv->overlay, show_title ? GTK_ALIGN_START : GTK_ALIGN_CENTER);
  gtk_box_set_child_packing (GTK_BOX (priv->box), priv->overlay, !show_title, !show_title, 0, GTK_PACK_START);
  set_class (GTK_WIDGET (item), "icon-only", !show_title);

  gtk_widget_queue_resize (GTK_WIDGET (item));
}



void
shopno_tasks_item_set_size (ShopnoTasksItem *item,
                            gint             size,
                            gint             icon_size)
{
  ShopnoTasksItemPrivate *priv = shopno_tasks_item_get_instance_private (item);

  g_return_if_fail (SHOPNO_IS_TASKS_ITEM (item));

  priv->size = size;
  if (icon_size != priv->icon_size)
    {
      priv->icon_size = icon_size;
      shopno_tasks_item_update_icon (item);
    }

  gtk_widget_queue_resize (GTK_WIDGET (item));
}
