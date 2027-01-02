project(
  'blink',
  'c',
  version: '0.3.0',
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
json_glib_dep = dependency('json-glib-1.0')
wayland_dep = dependency('gtk-layer-shell-0', required: get_option('wayland'))
wayland_args = []
if wayland_dep.found()
  wayland_args += '-DHAVE_GTK_LAYER_SHELL=1'
endif
add_project_arguments(wayland_args, language: 'c')

# Optional ext-idle-notify-v1 idle detection, behind the same wayland
# feature option so X11 only builds stay light. With wayland=auto a
# missing piece simply leaves the session D-Bus idle fallback.
wayland_client_dep = dependency('wayland-client',
                                required: get_option('wayland'))
wayland_protocols_dep = dependency('wayland-protocols', version: '>= 1.32',
                                   required: get_option('wayland'))
wayland_scanner = find_program('wayland-scanner',
                               required: get_option('wayland'))
idle_notify_sources = []
idle_notify_args = []
idle_notify_deps = []
if wayland_client_dep.found() and wayland_protocols_dep.found() and wayland_scanner.found()
  idle_notify_xml = wayland_protocols_dep.get_variable(
    pkgconfig: 'pkgdatadir') / 'staging/ext-idle-notify/ext-idle-notify-v1.xml'
  idle_notify_sources += custom_target(
    'ext-idle-notify-v1-client-header',
    input: idle_notify_xml,
    output: 'ext-idle-notify-v1-client-protocol.h',
    command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
  )
  idle_notify_sources += custom_target(
    'ext-idle-notify-v1-private-code',
    input: idle_notify_xml,
    output: 'ext-idle-notify-v1-protocol.c',
    command: [wayland_scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
  )
  idle_notify_args += '-DHAVE_EXT_IDLE_NOTIFY=1'
  idle_notify_deps += wayland_client_dep
endif

blink_timer_lib = static_library(
  'blink_timer',
  files('src/timer.c'),
  include_directories: include_directories('src'),
)

blink_focus_session_lib = static_library(
  'blink_focus_session',
  files('src/focus_session.c'),
  include_directories: include_directories('src'),
)

blink_cli_remote_lib = static_library(
  'blink_cli_remote',
  files('src/cli_remote.c'),
  include_directories: include_directories('src'),
)

blink_config_lib = static_library(
  'blink_config',
  files('src/config.c'),
  include_directories: include_directories('src'),
  dependencies: [gio_dep],
)

blink_stats_lib = static_library(
  'blink_stats',
  files('src/stats.c'),
  include_directories: include_directories('src'),
  dependencies: [glib_dep],
)

blink_backup_lib = static_library(
  'blink_backup',
  files('src/backup.c'),
  include_directories: include_directories('src'),
  link_with: [blink_config_lib, blink_stats_lib],
  dependencies: [glib_dep, json_glib_dep],
)

test_presets = executable('test_presets', 'tests/test_presets.c',
  include_directories: include_directories('src'))
test('presets', test_presets)

test_timer = executable(
  'test_timer',
  files('tests/test_timer.c'),
  include_directories: include_directories('src'),
  link_with: blink_timer_lib,
)
test('timer', test_timer)

test_focus_session = executable(
  'test_focus_session',
  files('tests/test_focus_session.c'),
  include_directories: include_directories('src'),
  link_with: blink_focus_session_lib,
)
test('focus_session', test_focus_session)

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

test_backup = executable(
  'test_backup',
  files('tests/test_backup.c'),
  include_directories: include_directories('src'),
  link_with: blink_backup_lib,
  dependencies: [glib_dep],
)
test('backup', test_backup, args: files('tests/data/backup-v1.json'))

test_hydration = executable(
  'test_hydration',
  files('tests/test_hydration.c', 'src/hydration.c'),
  include_directories: include_directories('src'),
)
test('hydration', test_hydration)

test_hydration_store = executable(
  'test_hydration_store',
  files('tests/test_hydration_store.c', 'src/hydration_store.c', 'src/hydration.c'),
  include_directories: include_directories('src'),
  dependencies: [glib_dep],
)
test('hydration_store', test_hydration_store)
test_cli_remote = executable(
  'test_cli_remote',
  files('tests/test_cli_remote.c'),
  include_directories: include_directories('src'),
  link_with: blink_cli_remote_lib,
)
test('cli_remote', test_cli_remote)

test_display_backend = executable(
  'test_display_backend',
  files('tests/test_display_backend.c', 'src/display_backend.c'),
  include_directories: include_directories('src'),
  dependencies: [gtk_dep, wayland_dep],
  c_args: wayland_args,
)
test('display_backend', test_display_backend)

test_idle_state = executable(
  'test_idle_state',
  files('tests/test_idle_state.c', 'src/idle_state.c'),
  include_directories: include_directories('src'),
  dependencies: [glib_dep],
)
test('idle_state', test_idle_state)

test_sound = executable(
  'test_sound',
  files('tests/test_sound.c', 'src/sound.c'),
  include_directories: include_directories('src'),
  dependencies: [glib_dep, gtk_dep, canberra_dep],
)
test('sound', test_sound)

gnome = import('gnome')

blink_resources = gnome.compile_resources(
  'blink-resources',
  'data/blink.gresource.xml',
  source_dir: 'data',
)

executable(
  'blink',
  files('src/main.c', 'src/activity.c', 'src/idle_state.c',
        'src/backup_dialog.c',
  'src/display_backend.c', 'src/onboarding.c', 'src/overlay.c', 'src/settings.c',
        'src/sound.c', 'src/stats_window.c', 'src/tray.c', 'src/hydration.c',
        'src/hydration_store.c'),
  idle_notify_sources,
  blink_resources,
  c_args: idle_notify_args,
  link_with: [blink_timer_lib, blink_focus_session_lib, blink_cli_remote_lib, blink_config_lib,
              blink_stats_lib, blink_backup_lib],
  dependencies: [
    glib_dep,
    gio_dep,
    gtk_dep,
    appindicator_dep,
    x11_dep,
    xscrnsaver_dep,
    canberra_dep,
    wayland_dep,
  ] + idle_notify_deps,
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
