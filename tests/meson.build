archive_test = executable('archive_test',
  'archive_test.cpp', '../src/app/Archive.cpp', '../src/app/Script.cpp',
  include_directories: [include_directories('../src/app'), engine_inc],
  dependencies: gio_dep,
)
test('archive', archive_test, args: [assets_dir])

desktopconf_test = executable('desktopconf_test',
  'desktopconf_test.cpp', '../src/app/DesktopConf.cpp', '../src/app/Archive.cpp', '../src/app/Script.cpp',
  include_directories: [include_directories('../src/app'), engine_inc],
  dependencies: gio_dep,
)
test('desktopconf', desktopconf_test)

correction_test = executable('correction_test',
  'correction_test.cpp', '../src/app/Correction.cpp',
  include_directories: include_directories('../src/app'),
)
test('correction', correction_test)

# Needs a sound server: run by hand or by tests/pulse_bench.sh, which starts
# a PulseAudio of its own when there is one installed.
pulse_test = executable('pulse_test', 'pulse_test.cpp', dependencies: audio_dep)
test('codecs', executable('codecs_test', 'codecs_test.cpp', dependencies: audio_dep))

if get_option('app')
  studio_test = executable('studio_test', 'studio_test.cpp', dependencies: app_dep)
  if host_machine.cpu_family() in ['x86_64','aarch64']
    vst_fixture = shared_module('Half','vst_fixture.cpp', include_directories: include_directories('../engine/vendor'))
    test('studio',studio_test,args: [vst_fixture])
  else
    test('studio',studio_test)
  endif
endif
