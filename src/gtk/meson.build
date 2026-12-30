gtk_dep = dependency('gtk4', version: '>= 4.12')
adw_dep = dependency('libadwaita-1', version: '>= 1.5')

gtk_args = [
  # Nothing newer than what Debian 13 has may slip in unnoticed.
  '-DGDK_VERSION_MIN_REQUIRED=GDK_VERSION_4_12',
  '-DGDK_VERSION_MAX_ALLOWED=GDK_VERSION_4_12',
  '-DADW_VERSION_MIN_REQUIRED=ADW_VERSION_1_5',
  '-DADW_VERSION_MAX_ALLOWED=ADW_VERSION_1_5',
  # Rows and sliders are described with their first fields only.
  '-Wno-missing-field-initializers',
]

# Downloads from the catalogue of AutoEq.
autoeq_dep = dependency('libsoup-3.0', required: get_option('autoeq'))
if autoeq_dep.found()
  gtk_args += '-DHAVE_AUTOEQ'
endif

executable(app_name,
  'main.cpp',
  'Apps.cpp',
  'AutoEq.cpp',
  'Cards.cpp',
  'Curves.cpp',
  'Equalizers.cpp',
  'Knob.cpp',
  'Library.cpp',
  'Liveprog.cpp',
  'Settings.cpp',
  'Surface.cpp',
  'StudioPanel.cpp',
  'Widgets.cpp',
  'Window.cpp',
  resources,
  dependencies: [app_dep, gtk_dep, adw_dep, autoeq_dep],
  cpp_args: gtk_args,
  install: true,
)
