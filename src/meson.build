resources = gnome.compile_resources(
  'shopno-tasks-resources',
  'resources/shopno-tasklist.gresource.xml',
  source_dir: 'resources',
  c_name: 'shopno_tasks',
)

shopno_tasks_deps = [
  glib,
  gio_unix,
  gtk,
  libxfce4panel,
  libxfce4ui,
  libxfce4util,
  libxfconf,
  libxfce4windowing,
  libxfce4windowingui,
  libxfce4windowing_x11,
  gtk_x11,
  cairo_xlib,
  x11,
  xcomposite,
  xdamage,
]

# Everything except the panel glue, shared with the preview tool
shopno_tasks_core = static_library(
  'shopno-tasks-core',
  sources: [
    'shopno-tasks-app.c',
    'shopno-tasks-button.c',
    'shopno-tasks-capture-x11.c',
    'shopno-tasks-dialog.c',
    'shopno-tasks-group.c',
    'shopno-tasks-item.c',
    'shopno-tasks-launcher.c',
    'shopno-tasks-list.c',
    'shopno-tasks-overflow.c',
    'shopno-tasks-preview.c',
    'shopno-tasks-settings.c',
    'shopno-tasks-style.c',
    'shopno-tasks-tile.c',
    'shopno-tasks-window-menu.c',
    resources,
  ],
  include_directories: config_inc,
  dependencies: shopno_tasks_deps,
  gnu_symbol_visibility: 'hidden',
  pic: true,
)

shared_module(
  'shopno-tasklist',
  sources: [
    'shopno-tasks-plugin.c',
  ],
  include_directories: config_inc,
  dependencies: shopno_tasks_deps,
  link_whole: shopno_tasks_core,
  gnu_symbol_visibility: 'hidden',
  install: true,
  install_dir: libdir / 'xfce4' / 'panel' / 'plugins',
)

shopno_tasks_inc = include_directories('.')
