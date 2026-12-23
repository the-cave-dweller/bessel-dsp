qt6 = import('qt6')
# Network is for the catalogue of AutoEq.
qt_modules = ['Core', 'Gui', 'Qml', 'Quick', 'QuickControls2', 'Svg', 'Network']
qt_dep = dependency('qt6', version: '>= 6.8', modules: qt_modules)

# Classes with Q_OBJECT: every bridge between the core and QML adds its header.
qt_headers = files(
  'App.h',
  'Apps.h',
  'AutoEqBridge.h',
  'Cards.h',
  'Catalogue.h',
  'CurveView.h',
  'Equalizers.h',
  'Library.h',
  'Liveprog.h',
  'Maps.h',
  'Nav.h',
  'ResponseView.h',
  'SettingsBridge.h',
  'Status.h',
  'Theme.h',
  'Ui.h',
  'Window.h',
)
qt_sources = files(
  'main.cpp',
  'App.cpp',
  'Apps.cpp',
  'AutoEqBridge.cpp',
  'Cards.cpp',
  'Catalogue.cpp',
  'CurveView.cpp',
  'Download.cpp',
  'Equalizers.cpp',
  'Icons.cpp',
  'Library.cpp',
  'Liveprog.cpp',
  'Loop.cpp',
  'Maps.cpp',
  'Nav.cpp',
  'Portal.cpp',
  'ResponseView.cpp',
  'SettingsBridge.cpp',
  'Status.cpp',
  'Theme.cpp',
  'Ui.cpp',
  'Window.cpp',
)
# One list of QML files per area, so that they can grow side by side.
qt_resources = files(
  'main.qrc',
  'equalizers.qrc',
  'library.qrc',
  'settings.qrc',
)

executable(app_name,
  qt_sources,
  qt6.compile_moc(headers: qt_headers, dependencies: qt_dep),
  qt6.compile_resources(sources: qt_resources),
  resources,
  dependencies: [app_dep, qt_dep],
  # Nothing Qt had already deprecated in 6.8 may slip in unnoticed.
  cpp_args: ['-DQT_NO_KEYWORDS', '-DQT_DISABLE_DEPRECATED_UP_TO=0x060800'],
  install: true,
)
