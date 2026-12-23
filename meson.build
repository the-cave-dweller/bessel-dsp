project('jamesdsp-mobile', ['c', 'cpp'],
  version: run_command('cat', files('VERSION'), check: true).stdout().strip(),
  license: 'GPL-3.0-only',
  meson_version: '>= 1.0.0',
  default_options: [
    'cpp_std=c++17',
    'c_std=gnu11',
    'buildtype=release',
    'warning_level=2',
    'b_ndebug=if-release',
  ],
)

app_id = 'io.github.the_cave_dweller.JamesDSP'
app_name = 'jamesdsp-mobile'
pkgdatadir = get_option('prefix') / get_option('datadir') / app_name

subdir('engine')

pulse_dep = dependency('libpulse', version: '>= 12', required: get_option('app'))
gio_dep = dependency('gio-2.0', version: '>= 2.66', required: get_option('app'))
if pulse_dep.found() and gio_dep.found()
  subdir('src/audio')
  subdir('tests')
endif
if get_option('app')
  subdir('data')
  subdir('src')
endif
