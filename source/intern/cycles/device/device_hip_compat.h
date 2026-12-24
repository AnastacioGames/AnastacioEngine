/*
 * HIP compat layer for device_hip.cpp (spike): maps the CUDA driver API names used by device_cuda.cpp to HIP.
 * Only the subset that file uses. Host code only (no hipcc needed), links against amdhip64.
 */
#ifndef __DEVICE_HIP_COMPAT_H__
#define __DEVICE_HIP_COMPAT_H__

#ifndef __HIP_PLATFORM_AMD__
#  define __HIP_PLATFORM_AMD__
typedef void *CUgraphicsResource;
#define CU_GRAPHICS_MAP_RESOURCE_FLAGS_NONE 0
/* No GL interop on HIP (the bake is background-only). */
#define cuGraphicsGLRegisterBuffer(a, b, c) hipErrorNotSupported
#define cuGraphicsMapResources(a, b, c) hipErrorNotSupported
#define cuGraphicsResourceGetMappedPointer(a, b, c) hipErrorNotSupported
#define cuGraphicsUnmapResources(a, b, c) hipErrorNotSupported
#define cuGraphicsUnregisterResource(a) hipErrorNotSupported

#endif
#include <hip/hip_runtime_api.h>

/* Integer device pointer, as in CUDA (hipDeviceptr_t is a void*, without arithmetic). */
typedef unsigned long long CUdeviceptr;
#define HIP_PTR(p) ((hipDeviceptr_t)(uintptr_t)(p))
#define CUdevice hipDevice_t
#define CUcontext hipCtx_t
#define CUmodule hipModule_t
#define CUfunction hipFunction_t
#define CUresult hipError_t
#define CUarray hipArray_t
#define CUtexObject hipTextureObject_t
#define CUDA_SUCCESS hipSuccess
#define CUDA_ERROR_NO_DEVICE hipErrorNoDevice
#define CUDA_ERROR_FILE_NOT_FOUND hipErrorFileNotFound
#define CUDA_ERROR_OUT_OF_MEMORY hipErrorOutOfMemory
#define CUDA_VERSION 0

#define cuInit hipInit
#define cuDeviceGet hipDeviceGet
#define cuDeviceGetCount hipGetDeviceCount
#define cuDeviceGetName hipDeviceGetName
#define cuDeviceGetAttribute hipDeviceGetAttribute
#define cuCtxCreate hipCtxCreate
#define cuGLCtxCreate hipCtxCreate
#define cuCtxDestroy hipCtxDestroy
#define cuCtxPushCurrent hipCtxPushCurrent
#define cuCtxPopCurrent hipCtxPopCurrent
/* hipCtxSynchronize is not implemented on the AMD platform. */
#define cuCtxSynchronize hipDeviceSynchronize
#define cuModuleLoadData hipModuleLoadData
#define cuModuleLoad hipModuleLoad
#define cuModuleGetFunction hipModuleGetFunction
#define cuLaunchKernel hipModuleLaunchKernel
#define cuOccupancyMaxPotentialBlockSize(blocks, threads, f, cb, dyn, limit) \
	hipModuleOccupancyMaxPotentialBlockSize((blocks), (threads), (f), (dyn), (limit))
#define cuMemFree(p) hipFree(HIP_PTR(p))
#define cuMemcpyHtoD(d, h, n) hipMemcpyHtoD(HIP_PTR(d), (h), (n))
#define cuMemcpyDtoH(h, d, n) hipMemcpyDtoH((h), HIP_PTR(d), (n))
#define cuMemsetD8(d, v, n) hipMemsetD8(HIP_PTR(d), (v), (n))
#define cuMemGetInfo hipMemGetInfo
#define cuMemFreeHost hipHostFree
#define cuMemHostGetDevicePointer_v2(dp, hp, fl) hipHostGetDevicePointer((void**)(dp), (hp), (fl))
#define cuMemHostGetDevicePointer cuMemHostGetDevicePointer_v2
#define cuMemHostAlloc hipHostMalloc
#define CU_MEMHOSTALLOC_DEVICEMAP hipHostMallocMapped
#define CU_MEMHOSTALLOC_WRITECOMBINED hipHostMallocWriteCombined
#define cuArrayDestroy hipArrayDestroy
#define cuArray3DCreate hipArray3DCreate
#define cuMemcpy3D hipDrvMemcpy3D
#define cuMemcpy2DUnaligned hipDrvMemcpy2DUnaligned
#define cuTexObjectCreate hipTexObjectCreate
#define cuTexObjectDestroy hipTexObjectDestroy
#define CUDA_ARRAY3D_DESCRIPTOR HIP_ARRAY3D_DESCRIPTOR
#define CUDA_MEMCPY3D HIP_MEMCPY3D
#define CUDA_MEMCPY2D hip_Memcpy2D
#define CUDA_RESOURCE_DESC HIP_RESOURCE_DESC
#define CUDA_TEXTURE_DESC HIP_TEXTURE_DESC
#define CUarray_format_enum hipArray_Format
#define CUfilter_mode HIPfilter_mode
#define CUaddress_mode HIPaddress_mode
#define CU_AD_FORMAT_UNSIGNED_INT8 HIP_AD_FORMAT_UNSIGNED_INT8
#define CU_AD_FORMAT_UNSIGNED_INT16 HIP_AD_FORMAT_UNSIGNED_INT16
#define CU_AD_FORMAT_UNSIGNED_INT32 HIP_AD_FORMAT_UNSIGNED_INT32
#define CU_AD_FORMAT_SIGNED_INT32 HIP_AD_FORMAT_SIGNED_INT32
#define CU_AD_FORMAT_HALF HIP_AD_FORMAT_HALF
#define CU_AD_FORMAT_FLOAT HIP_AD_FORMAT_FLOAT
#define CU_TR_ADDRESS_MODE_WRAP HIP_TR_ADDRESS_MODE_WRAP
#define CU_TR_ADDRESS_MODE_CLAMP HIP_TR_ADDRESS_MODE_CLAMP
#define CU_TR_ADDRESS_MODE_BORDER HIP_TR_ADDRESS_MODE_BORDER
#define CU_TR_FILTER_MODE_POINT HIP_TR_FILTER_MODE_POINT
#define CU_TR_FILTER_MODE_LINEAR HIP_TR_FILTER_MODE_LINEAR
#define CU_TRSF_NORMALIZED_COORDINATES HIP_TRSF_NORMALIZED_COORDINATES
#define CU_RESOURCE_TYPE_ARRAY HIP_RESOURCE_TYPE_ARRAY
#define CU_RESOURCE_TYPE_LINEAR HIP_RESOURCE_TYPE_LINEAR
#define CU_RESOURCE_TYPE_PITCH2D HIP_RESOURCE_TYPE_PITCH2D
#define CU_MEMORYTYPE_HOST hipMemoryTypeHost
#define CU_MEMORYTYPE_DEVICE hipMemoryTypeDevice
#define CU_MEMORYTYPE_ARRAY hipMemoryTypeArray
#define CU_CTX_MAP_HOST hipDeviceMapHost
#define CU_CTX_LMEM_RESIZE_TO_MAX hipDeviceLmemResizeToMax
#define CU_FUNC_CACHE_PREFER_L1 0
#define CU_FUNC_CACHE_PREFER_SHARED 0
#define CU_FUNC_ATTRIBUTE_MAX_THREADS_PER_BLOCK HIP_FUNC_ATTRIBUTE_MAX_THREADS_PER_BLOCK
#define CU_DEVICE_ATTRIBUTE_CAN_MAP_HOST_MEMORY hipDeviceAttributeCanMapHostMemory
#define CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MAJOR hipDeviceAttributeComputeCapabilityMajor
#define CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MINOR hipDeviceAttributeComputeCapabilityMinor
#define CU_DEVICE_ATTRIBUTE_KERNEL_EXEC_TIMEOUT hipDeviceAttributeKernelExecTimeout
#define CU_DEVICE_ATTRIBUTE_COMPUTE_PREEMPTION_SUPPORTED hipDeviceAttributeComputePreemptionSupported
#define CU_DEVICE_ATTRIBUTE_TEXTURE_PITCH_ALIGNMENT hipDeviceAttributeTexturePitchAlignment
#define CU_DEVICE_ATTRIBUTE_PCI_BUS_ID hipDeviceAttributePciBusId
#define CU_DEVICE_ATTRIBUTE_PCI_DEVICE_ID hipDeviceAttributePciDeviceId
#define CU_DEVICE_ATTRIBUTE_PCI_DOMAIN_ID hipDeviceAttributePciDomainID

/* Not available through HIP module functions: no-ops / stubs. */
static inline hipError_t cuFuncSetCacheConfig(hipFunction_t, int) { return hipSuccess; }
static inline hipError_t cuMemAlloc(CUdeviceptr *p, size_t n) { return hipMalloc((void**)p, n); }
static inline hipError_t cuModuleGetGlobal(CUdeviceptr *p, size_t *n, hipModule_t m, const char *name) {
	return hipModuleGetGlobal((hipDeviceptr_t*)p, n, m, name);
}
static inline hipError_t cuFuncGetAttribute(int *v, int attr, hipFunction_t f) {
	return hipFuncGetAttribute(v, (hipFunction_attribute)attr, f);
}

typedef void *CUgraphicsResource;
#define CU_GRAPHICS_MAP_RESOURCE_FLAGS_NONE 0
/* No GL interop on HIP (the bake is background-only). */
#define cuGraphicsGLRegisterBuffer(a, b, c) hipErrorNotSupported
#define cuGraphicsMapResources(a, b, c) hipErrorNotSupported
#define cuGraphicsResourceGetMappedPointer(a, b, c) hipErrorNotSupported
#define cuGraphicsUnmapResources(a, b, c) hipErrorNotSupported
#define cuGraphicsUnregisterResource(a) hipErrorNotSupported

#endif
