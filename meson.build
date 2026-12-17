project('vfio_driver_libs', 'cpp')

# Define VFIO library
vfio = static_library('vfio', ['vfio/vfio_uapi.cpp', 'vfio/data_buffer.cpp'], include_directories: 'vfio')
vfio_dep = declare_dependency(include_directories: 'vfio', link_with: vfio)

# Define Wupper module
wupper = library('wupper', 'modules/wupper/wupper.cpp', include_directories: 'modules/wupper', dependencies: vfio_dep)

# (Optional) Build example applications
if get_option('examples')
  executable('setup_test', 'examples/wupper/setup_test.cpp', link_with: [wupper])
  executable('dma_single_transfer', 'examples/wupper/dma_single_transfer.cpp', link_with: [wupper])
  executable('dma_multi_transfers', 'examples/wupper/dma_multi_transfers.cpp', link_with: [wupper])
  executable('interrupt_test', 'examples/wupper/interrupt_test.cpp', link_with: [wupper])
endif
