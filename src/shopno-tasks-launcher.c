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

/*
 * Applications that support it, such as Firefox, Thunderbird, Transmission
 * and many file managers, send an Update signal on the session bus whenever
 * their progress or urgency changes. Nothing is polled. An application that
 * leaves the bus takes what it said with it.
 */

#include "config.h"

#include <string.h>

#include "shopno-tasks-launcher.h"

#define INTERFACE "com.canonical.Unity.LauncherEntry"
#define URI_PREFIX "application://"

typedef struct
{
  /* The application's unique name on the bus */
  gchar   *sender;

  gdouble  progress;
  gboolean progress_visible;
  gboolean urgent;
}
Entry;

struct _ShopnoTasksLauncher
{
  GObject          __parent__;

  GDBusConnection *connection;
  guint            subscription;

  /* Desktop ID → Entry, for applications that show something */
  GHashTable      *entries;

  /* Unique name → the ID of its watch, for the senders of those */
  GHashTable      *senders;
};

enum
{
  CHANGED,
  N_SIGNALS
};

static guint signals[N_SIGNALS];

G_DEFINE_FINAL_TYPE (ShopnoTasksLauncher, shopno_tasks_launcher, G_TYPE_OBJECT)



static void
entry_free (gpointer data)
{
  Entry *entry = data;

  g_free (entry->sender);
  g_free (entry);
}



static void
shopno_tasks_launcher_emit (ShopnoTasksLauncher *self,
                            const gchar         *desktop_id)
{
  g_signal_emit (self, signals[CHANGED], g_quark_from_string (desktop_id), desktop_id);
}



static gboolean
shopno_tasks_launcher_unwatch (gpointer id)
{
  g_bus_unwatch_name (GPOINTER_TO_UINT (id));

  return G_SOURCE_REMOVE;
}



static void
shopno_tasks_launcher_sender_vanished (GDBusConnection *connection,
                                       const gchar     *sender,
                                       gpointer         data)
{
  ShopnoTasksLauncher *self = data;
  GHashTableIter       iter;
  GPtrArray           *gone = g_ptr_array_new_with_free_func (g_free);
  gpointer             desktop_id, entry;
  guint                i;

  g_hash_table_iter_init (&iter, self->entries);
  while (g_hash_table_iter_next (&iter, &desktop_id, &entry))
    if (g_strcmp0 (((Entry *) entry)->sender, sender) == 0)
      {
        g_ptr_array_add (gone, g_strdup (desktop_id));
        g_hash_table_iter_remove (&iter);
      }

  /* Not from within its own callback */
  g_idle_add (shopno_tasks_launcher_unwatch, g_hash_table_lookup (self->senders, sender));
  g_hash_table_remove (self->senders, sender);

  for (i = 0; i < gone->len; i++)
    shopno_tasks_launcher_emit (self, g_ptr_array_index (gone, i));
  g_ptr_array_unref (gone);
}



static void
shopno_tasks_launcher_watch (ShopnoTasksLauncher *self,
                             const gchar         *sender)
{
  guint id;

  if (sender == NULL || g_hash_table_contains (self->senders, sender))
    return;

  /* Tells at once if the sender is already gone */
  id = g_bus_watch_name_on_connection (self->connection, sender, G_BUS_NAME_WATCHER_FLAGS_NONE,
                                       NULL, shopno_tasks_launcher_sender_vanished, self, NULL);
  g_hash_table_insert (self->senders, g_strdup (sender), GUINT_TO_POINTER (id));
}



static void
shopno_tasks_launcher_update (GDBusConnection *connection,
                              const gchar     *sender,
                              const gchar     *object_path,
                              const gchar     *interface,
                              const gchar     *signal,
                              GVariant        *parameters,
                              gpointer         data)
{
  ShopnoTasksLauncher *self = data;
  GVariantIter        *properties;
  GVariant            *value;
  const gchar         *uri, *key, *desktop_id;
  Entry               *entry, old;
  gboolean             is_new = FALSE;

  if (!g_variant_is_of_type (parameters, G_VARIANT_TYPE ("(sa{sv})")))
    return;

  g_variant_get (parameters, "(&sa{sv})", &uri, &properties);
  if (!g_str_has_prefix (uri, URI_PREFIX) || uri[strlen (URI_PREFIX)] == '\0')
    {
      g_variant_iter_free (properties);
      return;
    }
  desktop_id = uri + strlen (URI_PREFIX);

  entry = g_hash_table_lookup (self->entries, desktop_id);
  if (entry == NULL)
    {
      entry = g_new0 (Entry, 1);
      is_new = TRUE;
    }
  old = *entry;

  while (g_variant_iter_loop (properties, "{&sv}", &key, &value))
    {
      if (strcmp (key, "progress") == 0 && g_variant_is_of_type (value, G_VARIANT_TYPE_DOUBLE))
        entry->progress = CLAMP (g_variant_get_double (value), 0.0, 1.0);
      else if (strcmp (key, "progress-visible") == 0 && g_variant_is_of_type (value, G_VARIANT_TYPE_BOOLEAN))
        entry->progress_visible = g_variant_get_boolean (value);
      else if (strcmp (key, "urgent") == 0 && g_variant_is_of_type (value, G_VARIANT_TYPE_BOOLEAN))
        entry->urgent = g_variant_get_boolean (value);
    }
  g_variant_iter_free (properties);

  /* The last application to speak for a desktop ID owns it */
  if (g_strcmp0 (entry->sender, sender) != 0)
    {
      g_free (entry->sender);
      entry->sender = g_strdup (sender);
    }

  if (!entry->progress_visible && !entry->urgent)
    {
      /* Nothing to show: forget it, and only tell if something was shown */
      if (is_new)
        entry_free (entry);
      else
        g_hash_table_remove (self->entries, desktop_id);

      if (!is_new && (old.progress_visible || old.urgent))
        shopno_tasks_launcher_emit (self, desktop_id);
      return;
    }

  if (is_new)
    g_hash_table_insert (self->entries, g_strdup (desktop_id), entry);
  shopno_tasks_launcher_watch (self, sender);

  if (is_new || entry->progress_visible != old.progress_visible || entry->urgent != old.urgent
      || (entry->progress_visible && entry->progress != old.progress))
    shopno_tasks_launcher_emit (self, desktop_id);
}



static void
shopno_tasks_launcher_got_bus (GObject      *source,
                               GAsyncResult *result,
                               gpointer      data)
{
  ShopnoTasksLauncher *self = data;
  GError              *error = NULL;

  self->connection = g_bus_get_finish (result, &error);
  if (self->connection == NULL)
    {
      g_warning ("No progress from applications, as the session bus is not there: %s", error->message);
      g_error_free (error);
      return;
    }

  /* From any application, on any object */
  self->subscription = g_dbus_connection_signal_subscribe (self->connection, NULL, INTERFACE, "Update",
                                                           NULL, NULL, G_DBUS_SIGNAL_FLAGS_NONE,
                                                           shopno_tasks_launcher_update, self, NULL);
}



/*
 * GObject
 */

static void
shopno_tasks_launcher_class_init (ShopnoTasksLauncherClass *klass)
{
  signals[CHANGED] = g_signal_new ("changed", G_TYPE_FROM_CLASS (klass),
                                   G_SIGNAL_RUN_LAST | G_SIGNAL_DETAILED,
                                   0, NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_STRING);
}



static void
shopno_tasks_launcher_init (ShopnoTasksLauncher *self)
{
  self->entries = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, entry_free);
  self->senders = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);

  g_bus_get (G_BUS_TYPE_SESSION, NULL, shopno_tasks_launcher_got_bus, self);
}



ShopnoTasksLauncher *
shopno_tasks_launcher_get_default (void)
{
  static ShopnoTasksLauncher *launcher = NULL;

  if (launcher == NULL)
    launcher = g_object_new (SHOPNO_TYPE_TASKS_LAUNCHER, NULL);

  return launcher;
}



gdouble
shopno_tasks_launcher_get_progress (ShopnoTasksLauncher *launcher,
                                    const gchar         *desktop_id)
{
  Entry *entry;

  g_return_val_if_fail (SHOPNO_IS_TASKS_LAUNCHER (launcher), -1.0);

  entry = desktop_id != NULL ? g_hash_table_lookup (launcher->entries, desktop_id) : NULL;

  return entry != NULL && entry->progress_visible ? entry->progress : -1.0;
}



gboolean
shopno_tasks_launcher_is_urgent (ShopnoTasksLauncher *launcher,
                                 const gchar         *desktop_id)
{
  Entry *entry;

  g_return_val_if_fail (SHOPNO_IS_TASKS_LAUNCHER (launcher), FALSE);

  entry = desktop_id != NULL ? g_hash_table_lookup (launcher->entries, desktop_id) : NULL;

  return entry != NULL && entry->urgent;
}
