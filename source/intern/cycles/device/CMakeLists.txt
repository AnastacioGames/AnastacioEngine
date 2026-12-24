
set(INC
	..
	../../glew-mx
)

set(INC_SYS
	${GLEW_INCLUDE_DIR}
	../../../extern/clew/include
)

if(WITH_CUDA_DYNLOAD)
	list(APPEND INC
		../../../extern/cuew/include
	)
	add_definitions(-DWITH_CUDA_DYNLOAD)
else()
	list(APPEND INC_SYS
		${CUDA_TOOLKIT_INCLUDE}
	)
	add_definitions(-DCYCLES_CUDA_NVCC_EXECUTABLE="${CUDA_NVCC_EXECUTABLE}")
endif()

set(SRC
	device.cpp
	device_cpu.cpp
	device_cuda.cpp
	device_denoising.cpp
	device_memory.cpp
	device_multi.cpp
	device_opencl.cpp
	device_split_kernel.cpp
	device_task.cpp
)

set(SRC_OPENCL
	opencl/opencl.h
	opencl/memory_manager.h

	opencl/opencl_split.cpp
	opencl/opencl_util.cpp
	opencl/memory_manager.cpp
)

if(WITH_CYCLES_NETWORK)
	list(APPEND SRC
		device_network.cpp
	)
endif()

set(SRC_HEADERS
	device.h
	device_denoising.h
	device_memory.h
	device_intern.h
	device_network.h
	device_split_kernel.h
	device_task.h
)

set(LIB
	cycles_render
	cycles_kernel
	cycles_util
)

if(WITH_CUDA_DYNLOAD)
	list(APPEND LIB
		extern_cuew
	)
else()
	list(APPEND LIB
		${CUDA_CUDA_LIBRARY}
	)
endif()

add_definitions(${GL_DEFINITIONS})
if(WITH_CYCLES_NETWORK)
	add_definitions(-DWITH_NETWORK)
endif()
if(WITH_CYCLES_DEVICE_OPENCL)
	add_definitions(-DWITH_OPENCL)
	# device_opencl.cpp chama clew; sem isso o RangeRuntime nao resolve os
	# simbolos (o ld do Linux le os .a numa passada so).
	list(APPEND LIB
		extern_clew
	)
endif()
if(WITH_CYCLES_DEVICE_CUDA)
	add_definitions(-DWITH_CUDA)
endif()
# HIP (AMD, experimental): needs the HIP SDK; HIP_SDK_ROOT defaults to the HIP_PATH variable.
option(WITH_CYCLES_DEVICE_HIP "Enable Cycles HIP (AMD) compute support (experimental, needs the HIP SDK)" OFF)
if(WITH_CYCLES_DEVICE_HIP)
	set(HIP_SDK_ROOT "$ENV{HIP_PATH}" CACHE PATH "HIP SDK root folder")
	if(NOT EXISTS "${HIP_SDK_ROOT}/include/hip/hip_runtime_api.h")
		message(FATAL_ERROR "WITH_CYCLES_DEVICE_HIP: HIP SDK not found, set HIP_SDK_ROOT")
	endif()
	add_definitions(-DWITH_HIP)
	list(APPEND SRC device_hip.cpp)
	list(APPEND SRC_HEADERS device_hip_compat.h)
	list(APPEND INC_SYS "${HIP_SDK_ROOT}/include")
	list(APPEND LIB "${HIP_SDK_ROOT}/lib/amdhip64.lib")
endif()
if(WITH_CYCLES_DEVICE_MULTI)
	add_definitions(-DWITH_MULTI)
endif()

include_directories(${INC})
include_directories(SYSTEM ${INC_SYS})

cycles_add_library(cycles_device "${LIB}" ${SRC} ${SRC_OPENCL} ${SRC_HEADERS})
if(WITH_CYCLES_DEVICE_HIP AND WIN32)
	# The editor must start on machines without the HIP runtime (checked in device_hip_init).
	target_link_options(cycles_device INTERFACE "/DELAYLOAD:amdhip64_7.dll")
	target_link_libraries(cycles_device delayimp)
endif()
