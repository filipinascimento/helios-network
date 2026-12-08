project('helios-network-python', 'c', version : '0.11.1', default_options: ['c_std=c17'])

cc = meson.get_compiler('c')

extra_options = [
  '-D_POSIX_C_SOURCE=200809',
  '-D_GNU_SOURCE',
  '-DHTS_DISABLE_BGZF_THREADS',
  '-DZSTD_DISABLE_ASM',
]

host_system = host_machine.system()
if host_system == 'darwin'
  extra_options += ['-D_DARWIN_C_SOURCE']
elif host_system == 'windows'
  if cc.get_argument_syntax() == 'msvc'
    extra_options += ['/DWIN32', '/D__WIN32__']
  else
    extra_options += ['-DWIN32', '-D__WIN32__']
  endif
else
  extra_options += ['-DLinux']
endif

add_project_arguments(extra_options, language: 'c')

py = import('python').find_installation(required: true, pure: false)
meson.add_dist_script(py, files('stage_native_sources.py'))

native_root = '../src/native'

include_dirs = include_directories(
  native_root / 'include/helios',
  native_root / 'third_party',
  native_root / 'libraries/htslib',
  native_root / 'libraries/zstd',
  native_root / 'libraries/zstd/common',
  native_root / 'libraries/zstd/decompress',
)

zlib_dep = dependency('zlib')
native_deps = [zlib_dep]
if host_system == 'windows'
  native_deps += cc.find_library('ws2_32', required: true)
endif

cvnetwork_src = files(
  native_root / 'src/CXDictionary.c',
  native_root / 'src/CXDistribution.c',
  native_root / 'src/CXIndexManager.c',
  native_root / 'src/CXNeighborStorage.c',
  native_root / 'src/CXLeiden.c',
  native_root / 'src/CXEdgeLanes.c',
  native_root / 'src/CXNetwork.c',
  native_root / 'src/CXNetworkForceTopology.c',
  native_root / 'src/CXNetworkGenerators.c',
  native_root / 'src/CXNetworkMeasurement.c',
  native_root / 'src/CXNetworkQuery.c',
  native_root / 'src/CXNetworkBXNet.c',
  native_root / 'src/CXNetworkGT.c',
  native_root / 'src/CXNetworkInterchange.c',
  native_root / 'src/CXNetworkXNet.c',
  native_root / 'src/CXSortTest.c',
  native_root / 'src/CXSet.c',
  native_root / 'src/CXSimpleQueue.c',
  native_root / 'src/CXZstd.c',
  native_root / 'src/fib/fib.c',
  native_root / 'libraries/htslib/bgzf.c',
  native_root / 'libraries/htslib/hfile.c',
  native_root / 'libraries/htslib/textutils.c',
  native_root / 'libraries/htslib/kstring.c',
  native_root / 'libraries/htslib/kfunc.c',
  native_root / 'libraries/htslib/thread_pool.c',
  native_root / 'libraries/htslib/cram/pooled_alloc.c',
  native_root / 'libraries/htslib/hts_shim.c',
  native_root / 'libraries/zstd/common/debug.c',
  native_root / 'libraries/zstd/common/entropy_common.c',
  native_root / 'libraries/zstd/common/error_private.c',
  native_root / 'libraries/zstd/common/fse_decompress.c',
  native_root / 'libraries/zstd/common/xxhash.c',
  native_root / 'libraries/zstd/common/zstd_common.c',
  native_root / 'libraries/zstd/decompress/huf_decompress.c',
  native_root / 'libraries/zstd/decompress/zstd_ddict.c',
  native_root / 'libraries/zstd/decompress/zstd_decompress.c',
  native_root / 'libraries/zstd/decompress/zstd_decompress_block.c',
)

py.extension_module(
  '_core',
  sources: cvnetwork_src + files('src/helios_network/_core.c'),
  include_directories: include_dirs,
  dependencies: native_deps,
  install: true,
  subdir: 'helios_network'
)

py.install_sources('src/helios_network/__init__.py', subdir: 'helios_network')
py.install_sources('src/helios_network/_conversions.py', subdir: 'helios_network')
py.install_sources('src/helios_network/_node_link_json.py', subdir: 'helios_network')
py.install_sources('src/helios_network/_wrapper.py', subdir: 'helios_network')
py.install_sources('src/helios_network/umap.py', subdir: 'helios_network')
