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

#ifndef __SHOPNO_TASKS_PREVIEW_H__
#define __SHOPNO_TASKS_PREVIEW_H__

#include <gtk/gtk.h>

#include "shopno-tasks-item.h"
#include "shopno-tasks-list.h"

G_BEGIN_DECLS

#define SHOPNO_TYPE_TASKS_PREVIEW (shopno_tasks_preview_get_type ())
G_DECLARE_FINAL_TYPE (ShopnoTasksPreview, shopno_tasks_preview, SHOPNO, TASKS_PREVIEW, GtkWindow)

/* The popup that shows a live image of a window while the pointer is over
 * its button, or of all the windows of a group. A list has one, which moves
 * from button to button. */
GtkWidget *shopno_tasks_preview_new        (void);

/* Shows the preview for BUTTON, a window button or a group, when the pointer rests on it */
void       shopno_tasks_preview_add_button (ShopnoTasksPreview *preview,
                                            ShopnoTasksItem    *button);

/* The preview opens on the side of the panel away from its edge */
void       shopno_tasks_preview_set_edge   (ShopnoTasksPreview *preview,
                                            ShopnoTasksEdge     edge);

G_END_DECLS

#endif /* !__SHOPNO_TASKS_PREVIEW_H__ */
