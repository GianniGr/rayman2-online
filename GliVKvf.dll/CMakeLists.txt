# Vulkan 1.3 renderer driver module (docs/PLAN.md "Vulkan renderer"): DLL/GliVKvf.dll beside the
# exe, chosen by ubi.ini (GLI_DllFile=GliVK, GLI_Dll=Vulkan) as the retail game chooses its
# driver DLL. The OpenGL module's form: its own files (src/) are the device layer; the Direct3D
# 6 driver's device-independent files and the OpenGL module's texel conversion are compiled in.
# SDL3 must be a shared library (the exe's window, its Vulkan loader). Build needs: the Vulkan
# headers and glslc (the Vulkan SDK, or the system's packages); no Vulkan library is linked.

include(${CMAKE_SOURCE_DIR}/GliGL3vf.dll/dx6_sources.cmake)
set(R2_VK_SOURCES
  src/driver/vk_drv.c
  src/device/vk_dev.c
  src/render/vk_draw.c
  src/render/vk_hw.c
  src/texture/vk_tex.c
  ${CMAKE_SOURCE_DIR}/GliGL3vf.dll/src/texture/tex_convert.c
  ${CMAKE_SOURCE_DIR}/GliGL3vf.dll/src/render/hw_shared.c
  ${R2_GLI_DX6_SHARED})

find_path(R2_VULKAN_INCLUDE_DIR vulkan/vulkan.h HINTS "$ENV{VULKAN_SDK}/Include" "$ENV{VULKAN_SDK}/include")
find_program(R2_GLSLC glslc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin")
if(NOT R2_VULKAN_INCLUDE_DIR OR NOT R2_GLSLC)
  message(FATAL_ERROR "R2_GLI_VK needs the Vulkan headers and glslc (Vulkan SDK, or vulkan-headers and shaderc)")
endif()

# The shaders (shaders/) compiled to SPIR-V and embedded as word arrays in a generated header,
# rebuilt when a shader file changes. Target Vulkan 1.2's SPIR-V: there discard ends the
# invocation, as in GL (a 1.3 target makes it a demote to helper, which some drivers draw)
set(R2_VK_GEN ${CMAKE_CURRENT_BINARY_DIR}/gen/GliVKvf)
set(R2_VK_SPV)
foreach(szShader GLI_TLVertex.vert GLI_TLVertex.frag GLI_HwElement.vert GLI_ToneMap.vert GLI_ToneMap.frag
                 GLI_HwElement.frag)
  set(szSpv ${R2_VK_GEN}/${szShader}.spv)
  add_custom_command(OUTPUT ${szSpv}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${R2_VK_GEN}
    COMMAND ${R2_GLSLC} --target-env=vulkan1.2 -O -o ${szSpv} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${szShader}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${szShader} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwLight.glsl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_ToneMap.glsl
    COMMENT "GliVKvf: ${szShader}"
    VERBATIM)
  list(APPEND R2_VK_SPV ${szSpv})
endforeach()
# the resident elements' shader with the comparison of its lighting against the CPU's
# (GLI_HW_CHECK; chosen by the driver under R2_VK_LIGHTCHECK)
set(szSpv ${R2_VK_GEN}/GLI_HwElementCheck.vert.spv)
add_custom_command(OUTPUT ${szSpv}
  COMMAND ${CMAKE_COMMAND} -E make_directory ${R2_VK_GEN}
  COMMAND ${R2_GLSLC} --target-env=vulkan1.2 -O -DGLI_HW_CHECK -o ${szSpv} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwElement.vert
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwElement.vert ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwLight.glsl
  COMMENT "GliVKvf: GLI_HwElement.vert (check)"
  VERBATIM)
list(APPEND R2_VK_SPV ${szSpv})
# the resident elements' shader handing the fragment shader what per-pixel lighting takes
# (GLI_HW_PIXEL; the per-pixel lighting setting)
set(szSpv ${R2_VK_GEN}/GLI_HwElementPixel.vert.spv)
add_custom_command(OUTPUT ${szSpv}
  COMMAND ${CMAKE_COMMAND} -E make_directory ${R2_VK_GEN}
  COMMAND ${R2_GLSLC} --target-env=vulkan1.2 -O -DGLI_HW_PIXEL -o ${szSpv} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwElement.vert
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwElement.vert ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwLight.glsl
  COMMENT "GliVKvf: GLI_HwElement.vert (per pixel)"
  VERBATIM)
list(APPEND R2_VK_SPV ${szSpv})
# the per-pixel lighting's fragment shader with shadows by ray queries (GLI_HW_SHADOW; made
# only where the device has them)
set(szSpv ${R2_VK_GEN}/GLI_HwElementShadow.frag.spv)
add_custom_command(OUTPUT ${szSpv}
  COMMAND ${CMAKE_COMMAND} -E make_directory ${R2_VK_GEN}
  COMMAND ${R2_GLSLC} --target-env=vulkan1.2 -O -DGLI_HW_SHADOW -o ${szSpv} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwElement.frag
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwElement.frag ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwLight.glsl
  COMMENT "GliVKvf: GLI_HwElement.frag (shadows)"
  VERBATIM)
list(APPEND R2_VK_SPV ${szSpv})
# the drawn actors' shadow map, where the shadows are not ray traced: its depth-only vertex
# shader, and the elements' shaders that read it (GLI_HW_SHADOW_MAP, GLI_HwShadow.glsl); the
# moving lights' cubes: their pass (GLI_HW_POINT_MAP), read per pixel (GLI_HW_POINT_SHADOW); the
# bloom's pass and the tone map that adds it (GLI_BLOOM)
foreach(szMap "GLI_HwShadow.vert|GLI_HwShadow.vert|"
              "GLI_HwElementMap.vert|GLI_HwElement.vert|-DGLI_HW_SHADOW_MAP"
              "GLI_HwElementPixelMap.vert|GLI_HwElement.vert|-DGLI_HW_PIXEL;-DGLI_HW_SHADOW_MAP"
              "GLI_TLVertexMap.frag|GLI_TLVertex.frag|-DGLI_HW_SHADOW_MAP"
              "GLI_HwElementMap.frag|GLI_HwElement.frag|-DGLI_HW_SHADOW_MAP;-DGLI_HW_POINT_SHADOW"
              "GLI_HwShadow.frag|GLI_HwShadow.frag|"
              "GLI_HwShadowPoint.vert|GLI_HwShadow.vert|-DGLI_HW_POINT_MAP"
              "GLI_HwShadowPoint.frag|GLI_HwShadow.frag|-DGLI_HW_POINT_MAP"
              "GLI_Bloom.frag|GLI_Bloom.frag|"
              "GLI_ToneMapBloom.frag|GLI_ToneMap.frag|-DGLI_BLOOM")
  string(REPLACE "|" ";" lMap "${szMap}")
  list(GET lMap 0 szOut)
  list(GET lMap 1 szShader)
  list(LENGTH lMap lLength)
  set(lDefines)
  if(lLength GREATER 2)
    list(SUBLIST lMap 2 -1 lDefines)
  endif()
  set(szSpv ${R2_VK_GEN}/${szOut}.spv)
  add_custom_command(OUTPUT ${szSpv}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${R2_VK_GEN}
    COMMAND ${R2_GLSLC} --target-env=vulkan1.2 -O ${lDefines} -o ${szSpv} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${szShader}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${szShader} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwLight.glsl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_ToneMap.glsl
            ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwShadow.glsl
    COMMENT "GliVKvf: ${szShader} (${szOut})"
    VERBATIM)
  list(APPEND R2_VK_SPV ${szSpv})
endforeach()
set(R2_VK_SHADER_H ${R2_VK_GEN}/GLI_Shaders.h)
add_custom_command(OUTPUT ${R2_VK_SHADER_H}
  COMMAND ${CMAKE_COMMAND} "-DOUT=${R2_VK_SHADER_H}"
          "-DNAMES=gs_a_ulTLVertexShader$<SEMICOLON>gs_a_ulTLFragmentShader$<SEMICOLON>gs_a_ulHwElementShader$<SEMICOLON>gs_a_ulToneMapVertexShader$<SEMICOLON>gs_a_ulToneMapFragmentShader$<SEMICOLON>gs_a_ulHwFragmentShader$<SEMICOLON>gs_a_ulHwElementCheckShader$<SEMICOLON>gs_a_ulHwElementPixelShader$<SEMICOLON>gs_a_ulHwShadowFragmentShader$<SEMICOLON>gs_a_ulShadowMapShader$<SEMICOLON>gs_a_ulHwElementMapShader$<SEMICOLON>gs_a_ulHwElementPixelMapShader$<SEMICOLON>gs_a_ulTLMapFragmentShader$<SEMICOLON>gs_a_ulHwMapFragmentShader$<SEMICOLON>gs_a_ulShadowMapFragmentShader$<SEMICOLON>gs_a_ulPointShadowShader$<SEMICOLON>gs_a_ulPointShadowFragmentShader$<SEMICOLON>gs_a_ulBloomFragmentShader$<SEMICOLON>gs_a_ulToneMapBloomFragmentShader"
          "-DFILES=$<JOIN:${R2_VK_SPV},$<SEMICOLON>>"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/shaders/embed_spv.cmake
  DEPENDS ${R2_VK_SPV} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/embed_spv.cmake
  COMMENT "GliVKvf: shaders"
  VERBATIM)

add_library(GliVKvf SHARED ${R2_VK_SOURCES} ${R2_VK_SHADER_H})
# DLL/ beside the exe (a shared library is a LIBRARY output on Linux, a RUNTIME one on Windows);
# no "lib" prefix: the engine loads it by its driver name (GliVKvf.so, GLI/GLI_linkdrv.c)
set_target_properties(GliVKvf PROPERTIES
  PREFIX ""
  MSVC_RUNTIME_LIBRARY MultiThreadedDLL
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>/DLL
  LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>/DLL)
target_include_directories(GliVKvf PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_BINARY_DIR}/gen
  ${CMAKE_SOURCE_DIR}/GliGL3vf.dll/include
  ${CMAKE_SOURCE_DIR}/GliDX6vf.dll/include
  ${CMAKE_SOURCE_DIR}/Rayman2.exe/include
  ${R2_VULKAN_INCLUDE_DIR})
# USE_GLI_GL: the shared files' device calls go to the module's GLI_fn_v* (GliDX6vf_State.h)
target_compile_definitions(GliVKvf PRIVATE USE_GLI_GL USE_SDL inline=__inline)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  # WIDE_POINTERS: group macro of the 64-bit targets (docs/PLAN.md "Platform macros")
  target_compile_definitions(GliVKvf PRIVATE WIDE_POINTERS)
endif()
if(WIN32)
  target_compile_definitions(GliVKvf PRIVATE WIN32 _CRT_SECURE_NO_WARNINGS)
  # version resource (Rayman2.exe/src/app/Version.rc2)
  target_sources(GliVKvf PRIVATE src/GliVKvf.rc)
  target_include_directories(GliVKvf PRIVATE $<$<COMPILE_LANGUAGE:RC>:${R2_VERSION_RC_INCLUDES}>)
  set_source_files_properties(src/GliVKvf.rc PROPERTIES OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/Rayman2.exe/src/app/Version.rc2;${R2_VERSION_DIR}/R2_Version.h")
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    # WIN64: the Windows x64 target macro beside WIN32 (docs/PLAN.md "Platform macros")
    target_compile_definitions(GliVKvf PRIVATE WIN64)
  endif()
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_compile_definitions(GliVKvf PRIVATE LINUX)
  # the target's C runtime names and Windows paths the prefix maps (LDR/Specif/u_script.h,
  # u_files.h): the module's own copy
  target_sources(GliVKvf PRIVATE ${CMAKE_SOURCE_DIR}/Rayman2.exe/src/LDR/Specif/U_script.c
    ${CMAKE_SOURCE_DIR}/Rayman2.exe/src/LDR/Specif/U_files.c)
endif()
# the parent's compiler forms and target prefix (CMakeLists.txt)
target_compile_options(GliVKvf PRIVATE $<$<NOT:$<CONFIG:Debug>>:${R2_OPT_FLAGS}> ${R2_LAX_FLAGS}
  ${R2_TARGET_PREFIX})
target_link_libraries(GliVKvf PRIVATE SDL3::SDL3-shared)
if(R2_FIX_BUGS)
  # the shared files' driver fixes (docs/BUGS.md)
  target_compile_definitions(GliVKvf PRIVATE RAYMAN2_FIX_BUGS)
endif()
if(R2_PERFORMANCE)
  # the 16-bit blit's changed rows (src/driver/vk_drv.c), adaptive synchro (src/device/vk_dev.c)
  target_compile_definitions(GliVKvf PRIVATE RAYMAN2_PERFORMANCE)
endif()
if(R2_PROFILER)
  # the PRF chronos of the device layer (Rayman2.exe/include/PRF.h), to the exe's profiler client
  target_sources(GliVKvf PRIVATE ${CMAKE_SOURCE_DIR}/Rayman2.exe/src/PRF/Profile.c)
  target_compile_definitions(GliVKvf PRIVATE USE_PROFILER)
  target_link_libraries(GliVKvf PRIVATE TracyClient)
endif()
