gio_unix_dep = dependency('gio-unix-2.0')

app_defs = [
  '-DAPP_ID="@0@"'.format(app_id),
  '-DAPP_VERSION="@0@"'.format(meson.project_version()),
  '-DPKGDATADIR="@0@"'.format(pkgdatadir),
  '-DRESOURCE_PATH="/@0@"'.format(app_id.replace('.', '/')),
]

# Everything but the interface: settings, files, presets, the life of the
# program. The interfaces are built on it.
app_lib = static_library('jdsp_app',
  'app/Archive.cpp',
  'app/AutoEq.cpp',
  'app/Benchmark.cpp',
  'app/Core.cpp',
  'app/Correction.cpp',
  'app/DesktopConf.cpp',
  'app/Eq.cpp',
  'app/Files.cpp',
  'app/I18n.cpp',
  'app/Paths.cpp',
  'app/Program.cpp',
  'app/Script.cpp',
  'app/Store.cpp',
  'app/Studio.cpp',
  include_directories: include_directories('app'),
  dependencies: [audio_dep, gio_unix_dep],
  cpp_args: app_defs,
)
app_dep = declare_dependency(
  link_with: app_lib,
  include_directories: include_directories('app'),
  dependencies: [audio_dep, gio_unix_dep],
  compile_args: app_defs,
)

if get_option('ui') == 'gtk'
  subdir('gtk')
else
  subdir('qt')
endif
