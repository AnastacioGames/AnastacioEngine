# Indice de codigo: rendering

> Gerado por `tools/build_code_index.py` (regex sobre o codigo, sem LLM). Colunas: linhas | classes declaradas (.h) ou implementadas (.cpp).
> Arquivos com mais de 1500 linhas estao marcados com **grande**: nao leia inteiros; veja `docs/code-map-*.md` quando existir.

## source/source/gameengine/Rasterizer

| arquivo | linhas | classes |
|---|---:|---|
| RAS_2DFilter.cpp | 1110 | `RAS_2DFilter` |
| RAS_2DFilter.h | 337 | `RAS_2DFilter`, `FrameInputs` |
| RAS_2DFilterData.cpp | 35 |  |
| RAS_2DFilterData.h | 250 | `RAS_2DFilterData` |
| RAS_2DFilterManager.cpp | 1274 | `RAS_2DFilterManager` |
| RAS_2DFilterManager.h | 306 | `RAS_2DFilterManager`, `PrevViewProjection`, `TemporalHistory` |
| RAS_2DFilterOffScreen.cpp | 215 | `RAS_2DFilterOffScreen` |
| RAS_2DFilterOffScreen.h | 107 | `RAS_2DFilterOffScreen` |
| RAS_AttributeArray.cpp | 73 | `RAS_AttributeArray` |
| RAS_AttributeArray.h | 83 | `RAS_AttributeArray`, `Attrib` |
| RAS_AttributeArrayStorage.cpp | 24 | `RAS_AttributeArrayStorage` |
| RAS_AttributeArrayStorage.h | 23 | `RAS_AttributeArrayStorage` |
| RAS_BatchDisplayArray.cpp | 177 | `RAS_BatchDisplayArray` |
| RAS_BatchDisplayArray.h | 80 | `RAS_BatchDisplayArray`, `Part` |
| RAS_BatchGroup.cpp | 252 | `RAS_BatchGroup`, `Batch` |
| RAS_BatchGroup.h | 126 | `RAS_BatchGroup`, `Batch` |
| RAS_BoundingBox.cpp | 200 | `RAS_BoundingBox`, `RAS_MeshBoundingBox` |
| RAS_BoundingBox.h | 114 | `RAS_BoundingBox`, `RAS_MeshBoundingBox`, `DisplayArraySlot` |
| RAS_BoundingBoxManager.cpp | 81 | `RAS_BoundingBoxManager` |
| RAS_BoundingBoxManager.h | 72 | `RAS_BoundingBoxManager` |
| RAS_BucketManager.cpp | 590 | `RAS_BucketManager`, `SortedMeshSlot`, `backtofront`, `fronttoback` |
| RAS_BucketManager.h | 168 | `RAS_BucketManager`, `SortedMeshSlot`, `backtofront`, `fronttoback`, `TextData` |
| RAS_CameraData.h | 79 | `RAS_CameraData` |
| RAS_DebugDraw.cpp | 164 | `RAS_DebugDraw`, `Shape`, `Line`, `Aabb`, `Frustum`, `Text2d` |
| RAS_DebugDraw.h | 152 | `RAS_DebugDraw`, `Shape`, `Line`, `Aabb`, `Frustum`, `Text2d` |
| RAS_Deformer.cpp | 76 | `RAS_Deformer` |
| RAS_Deformer.h | 124 | `RAS_Deformer`, `DisplayArraySlot` |
| RAS_DisplayArray.cpp | 451 | `RAS_DisplayArray` |
| RAS_DisplayArray.h | 424 | `RAS_DisplayArray`, `Format`, `VertexData`, `VertexSpan` |
| RAS_DisplayArrayBucket.cpp | 493 | `RAS_DisplayArrayBucket` |
| RAS_DisplayArrayBucket.h | 126 | `RAS_DisplayArrayBucket` |
| RAS_DisplayArrayLayout.h | 19 | `RAS_DisplayArrayLayout` |
| RAS_DisplayArrayStorage.cpp | 93 | `RAS_DisplayArrayStorage` |
| RAS_DisplayArrayStorage.h | 53 | `RAS_DisplayArrayStorage` |
| RAS_DrawDebugger.cpp | 223 |  |
| RAS_DrawDebugger.h | 65 | `Event`, `MainPass`, `Draw` |
| RAS_FramingManager.cpp | 409 | `RAS_FramingManager` |
| RAS_FramingManager.h | 264 | `RAS_FrameSettings`, `RAS_FrameFrustum`, `RAS_FramingManager` |
| RAS_ICanvas.cpp | 348 | `RAS_ICanvas` |
| RAS_ICanvas.h | 251 | `RAS_ICanvas`, `Screenshot` |
| RAS_ILightObject.h | 183 | `RAS_ILightObject` |
| RAS_IMaterial.cpp | 185 | `RAS_IMaterial` |
| RAS_IMaterial.h | 182 | `RAS_IMaterial` |
| RAS_ISync.h | 48 | `RAS_ISync` |
| RAS_InstancingBuffer.cpp | 202 | `RAS_InstancingBuffer` |
| RAS_InstancingBuffer.h | 162 | `RAS_InstancingBuffer` |
| RAS_MaterialBucket.cpp | 231 | `RAS_MaterialBucket` |
| RAS_MaterialBucket.h | 114 | `RAS_MaterialBucket` |
| RAS_Mesh.cpp | 305 | `RAS_Mesh` |
| RAS_Mesh.h | 187 | `RAS_Mesh`, `Layer`, `LayersInfo`, `PolygonInfo`, `PolygonRangeInfo` |
| RAS_MeshMaterial.cpp | 87 | `RAS_MeshMaterial` |
| RAS_MeshMaterial.h | 77 | `RAS_MeshMaterial` |
| RAS_MeshSlot.cpp | 208 | `RAS_MeshSlot` |
| RAS_MeshSlot.h | 67 | `RAS_MeshSlot` |
| RAS_MeshUser.cpp | 258 | `RAS_MeshUser` |
| RAS_MeshUser.h | 117 | `RAS_MeshUser` |
| RAS_OffScreen.cpp | 288 | `RAS_OffScreen`, `Slot` |
| RAS_OffScreen.h | 142 | `RAS_OffScreen`, `Attachment` |
| RAS_ParticleBuffer.cpp | 778 | `RAS_ParticleBuffer` |
| RAS_ParticleBuffer.h | 396 | `RAS_ParticleBuffer`, `ConfigureResult` |
| RAS_ParticleShaderCache.cpp | 958 | `RAS_ParticleShaderCache` |
| RAS_ParticleShaderCache.h | 160 | `RAS_ParticleShaderCache` |
| RAS_Query.cpp | 77 | `RAS_Query` |
| RAS_Query.h | 76 | `RAS_Query` |
| RAS_Rasterizer.cpp **grande** | 1840 | `RAS_Rasterizer` |
| RAS_Rasterizer.h | 807 | `RAS_Rasterizer`, `RayCastTranform`, `OverrideShaderDrawFrameBufferInterface`, `OverrideShaderFsrEasuInterface`, `OverrideShaderFsrRcasInterface`, `OverrideShaderVRLensInterface` |
| RAS_Rect.h | 124 | `RAS_Rect` |
| RAS_Shader.cpp | 607 | `RAS_Shader`, `RAS_Uniform`, `UniformInfo` |
| RAS_Shader.h | 223 | `RAS_Shader`, `RAS_Uniform`, `RAS_DefUniform`, `UniformInfo` |
| RAS_TextUser.cpp | 149 | `RAS_TextUser` |
| RAS_TextUser.h | 103 | `RAS_TextUser` |
| RAS_Texture.cpp | 87 | `RAS_Texture` |
| RAS_Texture.h | 90 | `RAS_Texture` |
| RAS_TextureRenderer.cpp | 215 | `RAS_TextureRenderer`, `Face` |
| RAS_TextureRenderer.h | 100 | `RAS_TextureRenderer`, `Face` |
| RAS_TransformFeedbackShader.cpp | 143 | `RAS_TransformFeedbackShader` |
| RAS_TransformFeedbackShader.h | 79 | `RAS_TransformFeedbackShader` |
| RAS_VertexInfo.cpp | 42 |  |
| RAS_VertexInfo.h | 75 | `RAS_VertexInfo` |
| RAS_WebGLCompat.cpp | 280 |  |
| RAS_WebGLCompat.h | 152 |  |

## source/source/gameengine/Rasterizer/Node

| arquivo | linhas | classes |
|---|---:|---|
| RAS_BaseNode.h | 92 | `RAS_BaseNode` |
| RAS_DownwardNode.h | 149 | `RAS_DownwardNode` |
| RAS_DummyNode.h | 46 | `RAS_DummyNodeData`, `RAS_DummyNodeTuple`, `RAS_DummyNode` |
| RAS_RenderNode.h | 256 | `RAS_ManagerNodeData`, `RAS_MaterialNodeData`, `RAS_DisplayArrayNodeData`, `RAS_MeshSlotNodeData`, `RAS_MaterialNodeTuple`, `RAS_DisplayArrayNodeTuple` |
| RAS_UpwardNode.h | 92 | `RAS_UpwardNode` |
| RAS_UpwardNodeIterator.h | 135 | `RAS_DummyUpwardNodeIterator`, `RAS_UpwardNodeIterator` |

## source/source/gameengine/Rasterizer/RAS_OpenGLRasterizer

| arquivo | linhas | classes |
|---|---:|---|
| RAS_GLExtensionManager.h | 43 |  |
| RAS_OpenGLDebugDraw.cpp | 469 | `RAS_OpenGLDebugDraw` |
| RAS_OpenGLDebugDraw.h | 95 | `RAS_OpenGLDebugDraw` |
| RAS_OpenGLLight.cpp | 694 | `RAS_OpenGLLight` |
| RAS_OpenGLLight.h | 98 | `RAS_OpenGLLight` |
| RAS_OpenGLQuery.cpp | 118 | `RAS_OpenGLQuery` |
| RAS_OpenGLQuery.h | 56 | `RAS_OpenGLQuery` |
| RAS_OpenGLRasterizer.cpp | 758 | `RAS_OpenGLRasterizer`, `ScreenPlane` |
| RAS_OpenGLRasterizer.h | 152 | `RAS_OpenGLRasterizer`, `ScreenPlane` |
| RAS_OpenGLSync.cpp | 82 | `RAS_OpenGLSync` |
| RAS_OpenGLSync.h | 50 | `RAS_OpenGLSync` |
| RAS_StorageVao.cpp | 208 | `RAS_StorageVao` |
| RAS_StorageVao.h | 47 | `RAS_StorageVao` |
| RAS_StorageVbo.cpp | 189 | `RAS_StorageVbo` |
| RAS_StorageVbo.h | 70 | `RAS_StorageVbo` |

## source/source/blender/gpu

| arquivo | linhas | classes |
|---|---:|---|
| GPU_basic_shader.h | 134 |  |
| GPU_buffers.h | 278 |  |
| GPU_compositing.h | 179 |  |
| GPU_debug.h | 61 |  |
| GPU_draw.h | 187 |  |
| GPU_extensions.h | 93 |  |
| GPU_framebuffer.h | 106 |  |
| GPU_glew.h | 29 |  |
| GPU_init_exit.h | 44 |  |
| GPU_material.h | 716 | `GPUParticleInfo` |
| GPU_render_profile.h | 77 | `GPU_RenderProfileScope` |
| GPU_select.h | 54 |  |
| GPU_shader.h | 292 |  |
| GPU_texture.h | 165 |  |
| GPU_vertex_array.h | 44 |  |

## source/source/blender/gpu/intern

| arquivo | linhas | classes |
|---|---:|---|
| gpu_basic_shader.c | 777 |  |
| gpu_brdf_lut.h **grande** | 4105 |  |
| gpu_buffers.c **grande** | 2113 |  |
| gpu_codegen.c **grande** | 4372 |  |
| gpu_codegen.h | 268 | `GPUNode`, `GPUNodeLink`, `GPUPass` |
| gpu_compositing.c **grande** | 3855 |  |
| gpu_debug.c | 807 |  |
| gpu_draw.c **grande** | 3194 |  |
| gpu_extensions.c | 487 |  |
| gpu_framebuffer.c | 1117 |  |
| gpu_init_exit.c | 71 |  |
| gpu_material.c **grande** | 7493 |  |
| gpu_material_export.c | 332 |  |
| gpu_material_ies.c | 376 |  |
| gpu_material_intern.h | 299 | `GPUMaterial`, `GPULamp` |
| gpu_moon_surface.c | 80 |  |
| gpu_private.h | 39 |  |
| gpu_select.c | 228 |  |
| gpu_select_pick.c | 742 |  |
| gpu_select_private.h | 47 |  |
| gpu_select_sample_query.c | 207 |  |
| gpu_shader.c **grande** | 2137 |  |
| gpu_shader_editor_cache.c | 244 |  |
| gpu_texture.c **grande** | 1577 |  |
| gpu_vertex_array.c | 71 |  |
