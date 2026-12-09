project('helios-network', 'c',
  version : '0.12.1',
  default_options : ['c_std=c17']
)

add_project_arguments(
  '-D_POSIX_C_SOURCE=200809',
  '-D_GNU_SOURCE',
  '-DZSTD_DISABLE_ASM',
  language : 'c'
)

cvnetwork_src = files(
  'src/native/src/CXDictionary.c',
  'src/native/src/CXDistribution.c',
  'src/native/src/CXIndexManager.c',
  'src/native/src/CXNeighborStorage.c',
  'src/native/src/CXLeiden.c',
  'src/native/src/CXEdgeLanes.c',
  'src/native/src/CXNetwork.c',
  'src/native/src/CXNetworkGenerators.c',
  'src/native/src/CXNetworkMeasurement.c',
  'src/native/src/CXNetworkQuery.c',
  'src/native/src/CXNetworkBXNet.c',
  'src/native/src/CXNetworkGT.c',
  'src/native/src/CXNetworkInterchange.c',
  'src/native/src/CXNetworkXNet.c',
  'src/native/src/CXSortTest.c',
  'src/native/src/CXSet.c',
  'src/native/src/CXSimpleQueue.c',
  'src/native/src/CXZstd.c',
  'src/native/src/fib/fib.c',
  'src/native/libraries/htslib/bgzf.c',
  'src/native/libraries/htslib/hfile.c',
  'src/native/libraries/htslib/textutils.c',
  'src/native/libraries/htslib/kstring.c',
  'src/native/libraries/htslib/kfunc.c',
  'src/native/libraries/htslib/thread_pool.c',
  'src/native/libraries/htslib/cram/pooled_alloc.c',
  'src/native/libraries/htslib/hts_shim.c',
  'src/native/libraries/zstd/common/debug.c',
  'src/native/libraries/zstd/common/entropy_common.c',
  'src/native/libraries/zstd/common/error_private.c',
  'src/native/libraries/zstd/common/fse_decompress.c',
  'src/native/libraries/zstd/common/xxhash.c',
  'src/native/libraries/zstd/common/zstd_common.c',
  'src/native/libraries/zstd/decompress/huf_decompress.c',
  'src/native/libraries/zstd/decompress/zstd_ddict.c',
  'src/native/libraries/zstd/decompress/zstd_decompress.c',
  'src/native/libraries/zstd/decompress/zstd_decompress_block.c',
)

include_dirs = include_directories(
  'src/native/include/helios',
  'src/native/third_party',
  'src/native/libraries/htslib',
  'src/native/libraries/zstd',
  'src/native/libraries/zstd/common',
  'src/native/libraries/zstd/decompress',
)

if host_machine.system() == 'emscripten'
  zlib_dep = declare_dependency(compile_args: ['-sUSE_ZLIB=1'])
else
  zlib_dep = dependency('zlib')
endif

py = import('python').find_installation(required : true)
exported_functions_output = run_command(
  py,
  files('scripts/exported-functions.py'),
  '--format', 'lines',
  check: true
).stdout().strip()
exported_functions = exported_functions_output == '' ? [] : exported_functions_output.split('\n')

emcc_args = [
  '-O3',
  '-Wall',
  '-Isrc/native/include/helios',
  '-Isrc/native/libraries/htslib',
  '-Isrc/native/libraries/zstd',
  '-Isrc/native/libraries/zstd/common',
  '-Isrc/native/libraries/zstd/decompress',
  '-D_POSIX_C_SOURCE=200809',
  '-DHTS_DISABLE_BGZF_THREADS',
  '-DZSTD_DISABLE_ASM',
  '-s', 'EXPORT_ES6=1',
  '-s', 'MODULARIZE=1',
  '-s', 'ALLOW_MEMORY_GROWTH=1',
  '-s', 'EXPORT_NAME=HeliosNetwork',
  '-s', 'EXPORTED_FUNCTIONS=[' + ','.join(exported_functions) + ']',
  '-s', 'EXPORTED_RUNTIME_METHODS=["cwrap","ccall","getValue","setValue","UTF8ToString","stringToUTF8","lengthBytesUTF8","HEAP8","HEAPU8","HEAP32","HEAPU32","HEAPF32","HEAPF64","FS"]',
  '-s', 'USE_ZLIB=1',
  '-s', 'ASSERTIONS=1',
  '-s', 'MAXIMUM_MEMORY=4gb',
]

# Compile the force adjacency passes with optimization before the WASM link.
force_topology = static_library(
  'force-topology',
  'src/native/src/CXNetworkForceTopology.c',
  include_directories: include_dirs,
  override_options: ['optimization=3'],
  install: false,
)

cxnetwork_js = executable(
  'CXNetwork',
  cvnetwork_src,
  include_directories: include_dirs,
  dependencies: [zlib_dep],
  link_with: force_topology,
  override_options: ['c_std=c17'],
  install: false,
  link_args: ['-Wl,--whole-archive'] + emcc_args,
)

compiled_dir = meson.current_source_dir() / 'compiled'
copy_script = [py.path(), '-c',
  'import os, shutil, sys; src, dst_dir, name = sys.argv[1:4]; os.makedirs(dst_dir, exist_ok=True); shutil.copy(src, os.path.join(dst_dir, name))'
]

custom_target(
  'copy_mjs',
  input: cxnetwork_js,
  output: 'CXNetwork.mjs',
  command: copy_script + ['@INPUT@', compiled_dir, '@OUTPUT@'],
  build_always_stale: true,
  build_by_default: true,
)

custom_target(
  'copy_wasm',
  output: 'CXNetwork.wasm',
  command: copy_script + ['CXNetwork.wasm', compiled_dir, 'CXNetwork.wasm'],
  depends: cxnetwork_js,
  build_always_stale: true,
  build_by_default: true,
)
