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

#ifndef __SHOPNO_TASKS_TILE_H__
#define __SHOPNO_TASKS_TILE_H__

#include <gtk/gtk.h>
#include <libxfce4windowing/libxfce4windowing.h>

G_BEGIN_DECLS

typedef enum
{
  /* The icon and title over the image. A window without an image has a large
   * icon in its place. */
  SHOPNO_TASKS_TILE_IMAGE,

  /* For when there is no image at all: a large icon and more of the title */
  SHOPNO_TASKS_TILE_LARGE_ICON,

  /* One line of a list: a small icon and more of the title */
  SHOPNO_TASKS_TILE_LINE
}
ShopnoTasksTileStyle;

#define SHOPNO_TYPE_TASKS_TILE (shopno_tasks_tile_get_type ())
G_DECLARE_FINAL_TYPE (ShopnoTasksTile, shopno_tasks_tile, SHOPNO, TASKS_TILE, GtkEventBox)

/* One window in the preview, with a live image.
 *
 * Signals: "activated" and "close-clicked", both with the time of the click,
 * and "resized", when the image has another size. */
GtkWidget *shopno_tasks_tile_new            (XfwWindow            *window);

XfwWindow *shopno_tasks_tile_get_window     (ShopnoTasksTile      *tile);

/* The size of the image, or FALSE without one */
gboolean   shopno_tasks_tile_get_image_size (ShopnoTasksTile      *tile,
                                             gint                 *width,
                                             gint                 *height);

/* WIDTH and HEIGHT are the room for the image, which is drawn at SCALE */
void       shopno_tasks_tile_set_style      (ShopnoTasksTile      *tile,
                                             ShopnoTasksTileStyle  style,
                                             gint                  width,
                                             gint                  height,
                                             gdouble               scale);

G_END_DECLS

#endif /* !__SHOPNO_TASKS_TILE_H__ */
