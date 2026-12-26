project(
  'blink',
  'c',
  version: '0.2.0',
  license: 'MIT',
  meson_version: '>= 0.59.0',
  default_options: [
    'c_std=c11',
    'warning_level=2',
  ],
)

add_project_arguments('-D_POSIX_C_SOURCE=200809L', language: 'c')

glib_dep = dependency('glib-2.0')
gio_dep = dependency('gio-2.0')
gtk_dep = dependency('gtk+-3.0')
appindicator_dep = dependency('ayatana-appindicator3-0.1')
x11_dep = dependency('x11')
xscrnsaver_dep = dependency('xscrnsaver')
canberra_dep = dependency('libcanberra')
wayland_dep = dependency('gtk-layer-shell-0', required: get_option('wayland'))
wayland_args = []
if wayland_dep.found()
  wayland_args += '-DHAVE_GTK_LAYER_SHELL=1'
endif
add_project_arguments(wayland_args, language: 'c')

blink_timer_lib = static_library(
  'blink_timer',
  files('src/timer.c'),
  include_directories: include_directories('src'),
)

blink_config_lib = static_library(
  'blink_config',
  files('src/config.c'),
  include_directories: include_directories('src'),
  dependencies: [glib_dep],
)

blink_stats_lib = static_library(
  'blink_stats',
  files('src/stats.c'),
  include_directories: include_directories('src'),
  dependencies: [glib_dep],
)

test_timer = executable(
  'test_timer',
  files('tests/test_timer.c'),
  include_directories: include_directories('src'),
  link_with: blink_timer_lib,
)
test('timer', test_timer)

test_config = executable(
  'test_config',
  files('tests/test_config.c'),
  include_directories: include_directories('src'),
  link_with: blink_config_lib,
  dependencies: [glib_dep],
)
test('config', test_config)

test_stats = executable(
  'test_stats',
  files('tests/test_stats.c'),
  include_directories: include_directories('src'),
  link_with: blink_stats_lib,
  dependencies: [glib_dep],
)
test('stats', test_stats)

test_display_backend = executable(
  'test_display_backend',
  files('tests/test_display_backend.c', 'src/display_backend.c'),
  include_directories: include_directories('src'),
  dependencies: [gtk_dep, wayland_dep],
  c_args: wayland_args,
)
test('display_backend', test_display_backend)

gnome = import('gnome')

blink_resources = gnome.compile_resources(
  'blink-resources',
  'data/blink.gresource.xml',
  source_dir: 'data',
)

executable(
  'blink',
  files('src/main.c', 'src/activity.c',
  'src/display_backend.c', 'src/overlay.c', 'src/settings.c',
        'src/stats_window.c', 'src/tray.c'),
  blink_resources,
  link_with: [blink_timer_lib, blink_config_lib, blink_stats_lib],
  dependencies: [
    glib_dep,
    gio_dep,
    gtk_dep,
    appindicator_dep,
    x11_dep,
    xscrnsaver_dep,
    canberra_dep,
    wayland_dep,
  ],
  install: true,
)

install_data(
  'data/io.github.francescaclementine.blink.desktop',
  install_dir: get_option('datadir') / 'applications',
)

install_data(
  'data/io.github.francescaclementine.blink.metainfo.xml',
  install_dir: get_option('datadir') / 'metainfo',
)

install_data(
  'data/icons/io.github.francescaclementine.blink.svg',
  install_dir: get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'apps',
)

install_data(
  'data/icons/blink-tray-symbolic.svg',
  install_dir: get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'status',
)

gnome.post_install(
  gtk_update_icon_cache: true,
  update_desktop_database: true,
)
