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
 * Nothing on X11 says for sure which application a window belongs to. What
 * there is are the two names of its WM_CLASS, the class and the instance,
 * which are compared with the desktop files of the installed applications.
 */

#include "config.h"

#include <gdk/gdkx.h>
#include <gio/gdesktopappinfo.h>
#include <libxfce4windowing/xfw-x11.h>

#include "shopno-tasks-app.h"
#include "shopno-tasks-launcher.h"

struct _ShopnoTasksApp
{
  GObject          __parent__;

  gchar           *key;
  gchar           *name;
  GDesktopAppInfo *info;
};

/* Ways to find a desktop file, all by lower-case name. The entries are
 * GDesktopAppInfo, owned. */
typedef struct
{
  /* StartupWMClass: the desktop file says which windows are its own */
  GHashTable *by_class;

  /* The name of the desktop file, without .desktop */
  GHashTable *by_id;

  /* The last part of a name like org.xfce.mousepad */
  GHashTable *by_short_id;

  /* The program it starts */
  GHashTable *by_program;
}
AppIndex;

static AppIndex   *app_index = NULL;

/* Key → ShopnoTasksApp, not owned */
static GHashTable *apps = NULL;

enum
{
  LAUNCHER_CHANGED,
  N_SIGNALS
};

static guint signals[N_SIGNALS];

G_DEFINE_FINAL_TYPE (ShopnoTasksApp, shopno_tasks_app, G_TYPE_OBJECT)



/*
 * The installed applications
 */

static GHashTable *
new_table (void)
{
  return g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_object_unref);
}



/* Takes NAME. The first desktop file with a name keeps it. */
static void
index_add (GHashTable      *table,
           gchar           *name,
           GDesktopAppInfo *info)
{
  if (*name != '\0' && !g_hash_table_contains (table, name))
    g_hash_table_insert (table, name, g_object_ref (info));
  else
    g_free (name);
}



/* Programs that start others, so that their name says nothing */
static gboolean
is_launcher (const gchar *program)
{
  static const gchar *const launchers[] = {
    "bash", "env", "exo-open", "flatpak", "java", "perl", "pkexec", "python", "python3",
    "sh", "snap", "sudo", "wine", "xdg-open", "xfce-open", NULL
  };

  return g_strv_contains (launchers, program);
}



static gint
compare_apps (gconstpointer a,
              gconstpointer b)
{
  GAppInfo *app_a = *(GAppInfo **) a;
  GAppInfo *app_b = *(GAppInfo **) b;
  gboolean  shown_a = g_app_info_should_show (app_a);
  gboolean  shown_b = g_app_info_should_show (app_b);

  /* Applications in the menu before hidden helpers; and always in the same
   * order, so that a window always gets the same application */
  if (shown_a != shown_b)
    return shown_a ? -1 : 1;

  return g_strcmp0 (g_app_info_get_id (app_a), g_app_info_get_id (app_b));
}



static void
ensure_index (void)
{
  GPtrArray *sorted;
  GList     *all, *li;
  guint      i;

  if (app_index != NULL)
    return;

  app_index = g_new0 (AppIndex, 1);
  app_index->by_class = new_table ();
  app_index->by_id = new_table ();
  app_index->by_short_id = new_table ();
  app_index->by_program = new_table ();

  sorted = g_ptr_array_new_with_free_func (g_object_unref);
  all = g_app_info_get_all ();
  for (li = all; li != NULL; li = li->next)
    if (G_IS_DESKTOP_APP_INFO (li->data) && g_app_info_get_id (li->data) != NULL)
      g_ptr_array_add (sorted, li->data);
    else
      g_object_unref (li->data);
  g_list_free (all);
  g_ptr_array_sort (sorted, compare_apps);

  for (i = 0; i < sorted->len; i++)
    {
      GDesktopAppInfo *info = g_ptr_array_index (sorted, i);
      const gchar     *wm_class = g_desktop_app_info_get_startup_wm_class (info);
      const gchar     *executable = g_app_info_get_executable (G_APP_INFO (info));
      gchar           *id, *program, *lower;
      const gchar     *dot;

      if (wm_class != NULL)
        index_add (app_index->by_class, g_utf8_strdown (wm_class, -1), info);

      id = g_utf8_strdown (g_app_info_get_id (G_APP_INFO (info)), -1);
      if (g_str_has_suffix (id, ".desktop"))
        id[strlen (id) - strlen (".desktop")] = '\0';
      dot = strrchr (id, '.');
      if (dot != NULL)
        index_add (app_index->by_short_id, g_strdup (dot + 1), info);
      index_add (app_index->by_id, id, info);

      /* Hidden desktop files are often for another use of a program */
      if (executable != NULL && g_app_info_should_show (G_APP_INFO (info)))
        {
          program = g_path_get_basename (executable);
          lower = g_utf8_strdown (program, -1);
          if (is_launcher (lower))
            g_free (lower);
          else
            index_add (app_index->by_program, lower, info);
          g_free (program);
        }
    }

  g_ptr_array_unref (sorted);
}



void
shopno_tasks_app_reload (void)
{
  if (app_index != NULL)
    {
      g_hash_table_destroy (app_index->by_class);
      g_hash_table_destroy (app_index->by_id);
      g_hash_table_destroy (app_index->by_short_id);
      g_hash_table_destroy (app_index->by_program);
      g_clear_pointer (&app_index, g_free);
    }

  /* Those still in use stay as they are */
  g_clear_pointer (&apps, g_hash_table_destroy);
}



/*
 * Matching
 */

/* GTK applications put their ID on their windows. Returns NULL without one. */
static gchar *
get_gtk_app_id (XfwWindow *window)
{
  GdkDisplay    *display = gdk_display_get_default ();
  Display       *xdisplay;
  Atom           type, utf8;
  int            format;
  unsigned long  n_items, bytes_after;
  unsigned char *data = NULL;
  gchar         *id = NULL;

  if (!GDK_IS_X11_DISPLAY (display))
    return NULL;

  xdisplay = gdk_x11_display_get_xdisplay (display);
  utf8 = gdk_x11_get_xatom_by_name ("UTF8_STRING");

  /* The window may be gone already */
  gdk_x11_display_error_trap_push (display);
  if (XGetWindowProperty (xdisplay, xfw_window_x11_get_xid (window),
                          gdk_x11_get_xatom_by_name ("_GTK_APPLICATION_ID"), 0, 256, False, utf8,
                          &type, &format, &n_items, &bytes_after, &data) == Success
      && type == utf8 && format == 8 && n_items > 0
      && g_utf8_validate ((const gchar *) data, n_items, NULL))
    id = g_utf8_strdown ((const gchar *) data, n_items);
  if (data != NULL)
    XFree (data);
  gdk_x11_display_error_trap_pop_ignored (display);

  return id;
}



/* The web applications of these browsers have the class of the browser; only
 * the instance tells them apart */
static gboolean
is_browser (const gchar *wm_class)
{
  static const gchar *const browsers[] = {
    "brave-browser", "chromium", "google-chrome", "microsoft-edge", "vivaldi"
  };
  guint i;

  for (i = 0; i < G_N_ELEMENTS (browsers); i++)
    if (g_str_has_prefix (wm_class, browsers[i]))
      return TRUE;

  return FALSE;
}



static GDesktopAppInfo *
look_up (GHashTable  *table,
         const gchar *first,
         const gchar *second)
{
  GDesktopAppInfo *info = NULL;

  if (first != NULL)
    info = g_hash_table_lookup (table, first);
  if (info == NULL && second != NULL)
    info = g_hash_table_lookup (table, second);

  return info;
}



/* WM_CLASS and INSTANCE are in lower case, and NULL when missing */
static GDesktopAppInfo *
find_desktop_file (XfwWindow   *window,
                   const gchar *wm_class,
                   const gchar *instance)
{
  GDesktopAppInfo *info;
  gchar           *text;

  info = look_up (app_index->by_class, instance, wm_class);
  if (info != NULL)
    return info;

  text = get_gtk_app_id (window);
  info = look_up (app_index->by_id, text, NULL);
  g_free (text);

  if (info == NULL)
    info = look_up (app_index->by_id, wm_class, instance);
  if (info == NULL)
    info = look_up (app_index->by_short_id, wm_class, instance);
  if (info == NULL)
    info = look_up (app_index->by_program, wm_class, instance);

  /* Such as "VirtualBox Manager" and "VirtualBox Machine" */
  if (info == NULL && wm_class != NULL && strchr (wm_class, ' ') != NULL)
    {
      text = g_strndup (wm_class, strchr (wm_class, ' ') - wm_class);
      info = look_up (app_index->by_id, text, NULL);
      if (info == NULL)
        info = look_up (app_index->by_program, text, NULL);
      g_free (text);
    }

  return info;
}



static gchar *
get_lower (const gchar *text)
{
  return text != NULL && *text != '\0' ? g_utf8_strdown (text, -1) : NULL;
}



static void
shopno_tasks_app_launcher_changed (ShopnoTasksApp *self)
{
  g_signal_emit (self, signals[LAUNCHER_CHANGED], 0);
}



ShopnoTasksApp *
shopno_tasks_app_get (XfwWindow *window)
{
  const gchar *const *names;
  ShopnoTasksApp     *app;
  GDesktopAppInfo    *info = NULL;
  gchar              *wm_class = NULL, *instance = NULL, *end;
  gchar              *key = NULL, *name = NULL;

  g_return_val_if_fail (XFW_IS_WINDOW (window), NULL);

  ensure_index ();

  /* The class, then the instance */
  names = xfw_window_get_class_ids (window);
  if (names != NULL && names[0] != NULL)
    {
      wm_class = get_lower (names[0]);
      instance = get_lower (names[1]);
    }

  if (wm_class != NULL && instance != NULL && is_browser (wm_class))
    {
      /* With another profile it is "chromium (/path)" */
      end = strstr (instance, " (");
      if (end != NULL)
        *end = '\0';

      if (strcmp (instance, wm_class) != 0)
        {
          info = look_up (app_index->by_class, instance, NULL);
          if (info == NULL)
            info = look_up (app_index->by_id, instance, NULL);
          if (info == NULL)
            {
              /* A web application without a desktop file of its own, like
               * "example.com__path" */
              key = g_strconcat ("web:", instance, NULL);
              end = strstr (instance, "__");
              name = end != NULL && end != instance ? g_strndup (instance, end - instance) : g_strdup (instance);
            }
        }
    }

  if (key == NULL && info == NULL)
    info = find_desktop_file (window, wm_class, instance);

  if (info != NULL)
    {
      key = g_strconcat ("app:", g_app_info_get_id (G_APP_INFO (info)), NULL);
      name = g_strdup (g_app_info_get_name (G_APP_INFO (info)));
    }
  else if (key == NULL && (wm_class != NULL || instance != NULL))
    {
      key = g_strconcat ("class:", wm_class != NULL ? wm_class : instance, NULL);
      name = g_strdup (wm_class != NULL ? names[0] : names[1]);
    }
  else if (key == NULL)
    {
      /* Nothing to go by: on its own */
      key = g_strdup_printf ("window:%p", (gpointer) window);
      name = g_strdup (xfw_window_get_name (window));
    }

  g_free (wm_class);
  g_free (instance);

  if (apps == NULL)
    apps = g_hash_table_new (g_str_hash, g_str_equal);

  app = g_hash_table_lookup (apps, key);
  if (app != NULL)
    {
      g_free (key);
      g_free (name);
      return g_object_ref (app);
    }

  app = g_object_new (SHOPNO_TYPE_TASKS_APP, NULL);
  app->key = key;
  app->name = name != NULL ? name : g_strdup ("");
  app->info = info != NULL ? g_object_ref (info) : NULL;
  g_hash_table_insert (apps, app->key, app);

  /* Applications name themselves by their desktop file */
  if (info != NULL)
    {
      gchar *detailed = g_strconcat ("changed::", g_app_info_get_id (G_APP_INFO (info)), NULL);

      g_signal_connect_object (shopno_tasks_launcher_get_default (), detailed,
                               G_CALLBACK (shopno_tasks_app_launcher_changed), app, G_CONNECT_SWAPPED);
      g_free (detailed);
    }

  g_debug ("\"%s\" belongs to %s", xfw_window_get_name (window), app->key);

  return app;
}



/*
 * GObject
 */

static void
shopno_tasks_app_finalize (GObject *object)
{
  ShopnoTasksApp *self = SHOPNO_TASKS_APP (object);

  if (apps != NULL && g_hash_table_lookup (apps, self->key) == self)
    g_hash_table_remove (apps, self->key);

  g_free (self->key);
  g_free (self->name);
  g_clear_object (&self->info);

  G_OBJECT_CLASS (shopno_tasks_app_parent_class)->finalize (object);
}



static void
shopno_tasks_app_class_init (ShopnoTasksAppClass *klass)
{
  G_OBJECT_CLASS (klass)->finalize = shopno_tasks_app_finalize;

  signals[LAUNCHER_CHANGED] = g_signal_new ("launcher-changed", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                                            0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}



static void
shopno_tasks_app_init (ShopnoTasksApp *self)
{
}



const gchar *
shopno_tasks_app_get_name (ShopnoTasksApp *app)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_APP (app), "");

  return app->name;
}



GIcon *
shopno_tasks_app_get_icon (ShopnoTasksApp *app)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_APP (app), NULL);

  return app->info != NULL ? g_app_info_get_icon (G_APP_INFO (app->info)) : NULL;
}



gboolean
shopno_tasks_app_can_launch (ShopnoTasksApp *app)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_APP (app), FALSE);

  return app->info != NULL;
}



gdouble
shopno_tasks_app_get_progress (ShopnoTasksApp *app)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_APP (app), -1.0);

  if (app->info == NULL)
    return -1.0;

  return shopno_tasks_launcher_get_progress (shopno_tasks_launcher_get_default (),
                                             g_app_info_get_id (G_APP_INFO (app->info)));
}



gboolean
shopno_tasks_app_is_urgent (ShopnoTasksApp *app)
{
  g_return_val_if_fail (SHOPNO_IS_TASKS_APP (app), FALSE);

  if (app->info == NULL)
    return FALSE;

  return shopno_tasks_launcher_is_urgent (shopno_tasks_launcher_get_default (),
                                          g_app_info_get_id (G_APP_INFO (app->info)));
}



void
shopno_tasks_app_launch (ShopnoTasksApp *app,
                         GtkWidget      *widget,
                         guint32         timestamp)
{
  GdkAppLaunchContext *context;
  GError              *error = NULL;

  g_return_if_fail (SHOPNO_IS_TASKS_APP (app));

  if (app->info == NULL)
    return;

  context = gdk_display_get_app_launch_context (gtk_widget_get_display (widget));
  gdk_app_launch_context_set_screen (context, gtk_widget_get_screen (widget));
  gdk_app_launch_context_set_timestamp (context, timestamp);

  if (g_strv_contains (g_desktop_app_info_list_actions (app->info), "new-window"))
    g_desktop_app_info_launch_action (app->info, "new-window", G_APP_LAUNCH_CONTEXT (context));
  else if (!g_app_info_launch (G_APP_INFO (app->info), NULL, G_APP_LAUNCH_CONTEXT (context), &error))
    {
      g_warning ("Could not start %s: %s", app->name, error->message);
      g_error_free (error);
    }

  g_object_unref (context);
}
