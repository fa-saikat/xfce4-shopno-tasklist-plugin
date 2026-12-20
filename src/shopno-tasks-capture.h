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

#ifndef __SHOPNO_TASKS_CAPTURE_H__
#define __SHOPNO_TASKS_CAPTURE_H__

#include <gtk/gtk.h>
#include <libxfce4windowing/libxfce4windowing.h>

G_BEGIN_DECLS

/* The largest image of a window, in logical pixels */
#define SHOPNO_TASKS_CAPTURE_WIDTH 240
#define SHOPNO_TASKS_CAPTURE_HEIGHT 150

#define SHOPNO_TYPE_TASKS_CAPTURE (shopno_tasks_capture_get_type ())
G_DECLARE_FINAL_TYPE (ShopnoTasksCapture, shopno_tasks_capture, SHOPNO, TASKS_CAPTURE, GObject)

/* Takes small images of one window. Nothing here depends on X11; the one
 * implementation so far, shopno-tasks-capture-x11.c, does.
 *
 * Signals: "changed", when a live window has a new image.
 *
 * Two panels can show the same window, so there is one capture per window:
 * this returns a new reference to it. */
ShopnoTasksCapture *shopno_tasks_capture_get       (XfwWindow          *window);

/* Keeps the image up to date while LIVE, until every caller has turned that
 * off again. Otherwise no work is done, except for keeping the last image
 * of a window that goes off screen. */
void                shopno_tasks_capture_set_live  (ShopnoTasksCapture *capture,
                                                    gboolean            live);

/* The latest image, owned by CAPTURE, and its size in logical pixels; or
 * NULL when there is none, such as without a compositor */
cairo_surface_t    *shopno_tasks_capture_get_image (ShopnoTasksCapture *capture,
                                                    gint               *width,
                                                    gint               *height);

G_END_DECLS

#endif /* !__SHOPNO_TASKS_CAPTURE_H__ */
