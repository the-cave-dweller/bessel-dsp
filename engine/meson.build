# libjamesdsp of James Fung, in the copy that JDSP4Linux keeps as a subtree.
jd_root = meson.project_source_root() / 'libjamesdsp/subtree/Main/libjamesdsp/jni/jamesdsp'
jd_sources = run_command('find', jd_root / 'jdsp', '-name', '*.c', check: true).stdout().strip().split('\n')

cc = meson.get_compiler('c')
threads = dependency('threads')
libdl = cc.find_library('dl', required: false)
libm = cc.find_library('m', required: false)

# The library is where the time of every block goes: it gets full optimization
# whatever the build type. Not -ffast-math, although its Android build uses
# -Ofast: with GCC 14 on ARM64 that turns the tables of the rate converter into
# NaN (crossfeed and resampled impulse responses go silent), and on ARM64 and
# x86-64 it saves under a tenth of the time.
jd_args = [
  '-w', '-O3', '-fvisibility=hidden',
  '-include', meson.current_source_dir() / 'glue/compat.h',
  '-DCUSTOM_CMD', '-DJD_SYNC_TAIL', '-fno-math-errno',
]
jd_args += cc.get_supported_arguments(
  '-Wno-error=incompatible-pointer-types',
  '-Wno-error=implicit-int',
  '-Wno-error=implicit-function-declaration',
  '-Wno-error=int-conversion',
)

jd_inc = include_directories(
  '../libjamesdsp/subtree/Main/libjamesdsp/jni/jamesdsp/jdsp',
  '../libjamesdsp/subtree/Main/libjamesdsp/jni/jamesdsp',
  'glue',
)

jamesdsp_lib = static_library('jamesdsp',
  jd_sources,
  'glue/EELStdOutExtension.c',
  'glue/PrintfStdOutExtension.c',
  'glue/JdspImpResToolbox.c',
  include_directories: jd_inc,
  c_args: jd_args,
  override_options: ['warning_level=0', 'b_ndebug=true'],
  dependencies: [threads, libm, libdl],
)

# Sums may be reordered, which is what lets the resampler of the drift buffer
# use vector instructions. Not -ffast-math: the engine tests for NaN.
cxx = meson.get_compiler('cpp')
engine_args = ['-O3', '-DJD_SYNC_TAIL'] + cxx.get_supported_arguments(
  '-fno-math-errno', '-fassociative-math', '-fno-signed-zeros', '-fno-trapping-math')

engine_inc = include_directories('src')
engine_lib = static_library('jdsp_engine',
  'src/DriftBuffer.cpp',
  'src/Engine.cpp',
  'src/Direct.cpp',
  'src/Plugin.cpp',
  'src/Enhance.cpp',
  'src/Json.cpp',
  'src/ParametricEq.cpp',
  'src/Settings.cpp',
  include_directories: [engine_inc, jd_inc, include_directories('vendor')],
  cpp_args: engine_args,
  link_with: jamesdsp_lib,
  dependencies: [threads, libm, libdl],
)
engine_dep = declare_dependency(
  link_with: engine_lib,
  include_directories: engine_inc,
  dependencies: [threads, libm, libdl],
)

assets_dir = meson.project_source_root() / 'data/assets'
test('engine', executable('engine_test', 'tests/engine_test.cpp', dependencies: engine_dep),
  args: [assets_dir], timeout: 600)
test('drift', executable('drift_test', 'tests/drift_test.cpp', dependencies: engine_dep), timeout: 300)
test('enhance', executable('enhance_test', 'tests/enhance_test.cpp', dependencies: engine_dep), timeout: 300)
