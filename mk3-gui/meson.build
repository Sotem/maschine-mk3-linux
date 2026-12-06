project('mk3-gui', 'cpp', 'c',
  version: '0.1.0',
  license: 'MIT',
  default_options: [
    'cpp_std=c++17',
    'warning_level=2',
    'buildtype=release',
  ])

gtkmm_dep   = dependency('gtkmm-4.0', version: '>=4.10')
alsa_dep    = dependency('alsa')
jsoncpp_dep = dependency('jsoncpp')

deps = [gtkmm_dep, alsa_dep, jsoncpp_dep]

# freestanding C core shared with the mk3 kernel driver
mk3_core_sources = files(
  '../mk3-core/control_table.c',
  '../mk3-core/palette.c',
  '../mk3-core/palette_hue.c',
  '../mk3-core/curve.c',
  '../mk3-core/mk3_cfg.c',
  '../mk3-core/default_map.c',
  '../mk3-core/led_render.c',
)

sources = files(
  'main.cpp',
  'device/alsa_seq.cpp',
  'driver/driver_iface.cpp',
  'model/config.cpp',
  'midi/mapper.cpp',
  'screensaver/patterns.cpp',
  'screensaver/engine.cpp',
  'ui/main_window.cpp',
  'ui/device_widget.cpp',
  'ui/control_editor.cpp',
  'ui/curve_editor.cpp',
  'ui/global_settings.cpp',
  'ui/screensaver_settings.cpp',
  'ui/tray_icon.cpp',
)

executable('mk3-gui', sources + mk3_core_sources,
  dependencies: deps,
  include_directories: include_directories('.', '..'),
  install: true)

# unit tests for the non-UI logic (layout table, mapper, curve, leds,
# patterns, config io, driver sysfs interface)
test_sources = files(
  'tests/test_main.cpp',
  'driver/driver_iface.cpp',
  'model/config.cpp',
  'midi/mapper.cpp',
  'screensaver/patterns.cpp',
)

test_exe = executable('mk3-gui-test', test_sources + mk3_core_sources,
  dependencies: deps,
  include_directories: include_directories('.', '..'),
  install: false)

test('unit', test_exe)

# golden equivalence check: mk3_core's LED rendering must reproduce the
# pre-port mk3-gui output byte for byte (captured from the C++ implementation)
golden_exe = executable('mk3-core-golden',
  files('../mk3-core/tests/golden_check.c') + mk3_core_sources,
  include_directories: include_directories('..'),
  install: false)

test('golden-leds', golden_exe)
