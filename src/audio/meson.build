audio_lib = static_library('jdsp_audio',
  'Guardian.cpp',
  'Pulse.cpp',
  'Realtime.cpp',
  dependencies: [engine_dep, pulse_dep, gio_dep],
)
audio_dep = declare_dependency(
  link_with: audio_lib,
  include_directories: include_directories('.'),
  dependencies: [engine_dep, pulse_dep, gio_dep],
)
