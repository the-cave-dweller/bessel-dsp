gtk_dep = dependency('gtk4', version: '>= 4.12')
adw_dep = dependency('libadwaita-1', version: '>= 1.5')
gio_unix_dep = dependency('gio-unix-2.0')

app_args = [
  '-DAPP_ID="@0@"'.format(app_id),
  '-DAPP_VERSION="@0@"'.format(meson.project_version()),
  '-DPKGDATADIR="@0@"'.format(pkgdatadir),
  '-DRESOURCE_PATH="/@0@"'.format(app_id.replace('.', '/')),
  # Nothing newer than what Debian 13 has may slip in unnoticed.
  '-DGDK_VERSION_MIN_REQUIRED=GDK_VERSION_4_12',
  '-DGDK_VERSION_MAX_ALLOWED=GDK_VERSION_4_12',
  '-DADW_VERSION_MIN_REQUIRED=ADW_VERSION_1_5',
  '-DADW_VERSION_MAX_ALLOWED=ADW_VERSION_1_5',
  # Rows and sliders are described with their first fields only.
  '-Wno-missing-field-initializers',
]

app_sources = files(
  'main.cpp',
  'app/Archive.cpp',
  'app/Benchmark.cpp',
  'app/Core.cpp',
  'app/Correction.cpp',
  'app/Eq.cpp',
  'app/Files.cpp',
  'app/I18n.cpp',
  'app/Paths.cpp',
  'app/Script.cpp',
  'app/Store.cpp',
  'ui/Apps.cpp',
  'ui/AutoEq.cpp',
  'ui/Cards.cpp',
  'ui/Curves.cpp',
  'ui/Equalizers.cpp',
  'ui/Knob.cpp',
  'ui/Library.cpp',
  'ui/Liveprog.cpp',
  'ui/Settings.cpp',
  'ui/Surface.cpp',
  'ui/Widgets.cpp',
  'ui/Window.cpp',
)

autoeq_dep = dependency('libsoup-3.0', required: get_option('autoeq'))
if autoeq_dep.found()
  app_args += '-DHAVE_AUTOEQ'
endif

executable(app_name,
  app_sources, resources,
  include_directories: include_directories('app', 'ui'),
  dependencies: [audio_dep, gtk_dep, adw_dep, gio_unix_dep, autoeq_dep],
  cpp_args: app_args,
  install: true,
)
