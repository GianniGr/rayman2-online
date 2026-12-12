# OpenGL 3.3 renderer driver module (docs/PLAN.md "OpenGL driver"): DLL/GliGL3vf.dll beside the
# exe, chosen by ubi.ini (GLI_DllFile=GliGL3, GLI_Dll=OpenGL3) as the retail game chooses its
# driver DLL. Its own files (src/) are the device layer; the Direct3D 6 driver's
# device-independent files are compiled in from GliDX6vf.dll/ (their device calls take the
# USE_GLI_GL branch of GliDX6vf_State.h). SDL3 must be a shared library: the exe and the
# driver use the same SDL (its window, its GL context).

include(${CMAKE_CURRENT_SOURCE_DIR}/dx6_sources.cmake)
set(R2_GL3_SOURCES
  src/driver/ogl_drv.c
  src/device/ogl_dev.c
  src/render/ogl_draw.c
  src/render/ogl_hw.c
  src/render/hw_shared.c
  src/texture/ogl_tex.c
  src/texture/tex_convert.c
  ${R2_GLI_DX6_SHARED})

# The shaders (shaders/, without #version: shared by the GL drivers) as string literals in a
# generated header, rebuilt when a shader file changes; the resident elements' lighting is the
# Vulkan driver's file (GliVKvf.dll/shaders/GLI_HwLight.glsl, its GLI_GL branch), and so is
# the actors' shadow at a point (GLI_HwShadow.glsl) and the tone map's curve (GLI_ToneMap.glsl)
set(R2_GL3_SHADERS
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_TLVertex.vert
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_TLVertex.frag
  ${CMAKE_SOURCE_DIR}/GliVKvf.dll/shaders/GLI_HwLight.glsl
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwElement.vert
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwElement.frag
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwShadow.vert
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwShadow.frag
  ${CMAKE_SOURCE_DIR}/GliVKvf.dll/shaders/GLI_HwShadow.glsl
  ${CMAKE_SOURCE_DIR}/GliVKvf.dll/shaders/GLI_ToneMap.glsl
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_ToneMap.vert
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_ToneMap.frag
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_Bloom.frag)
set(R2_GL3_SHADER_H ${CMAKE_CURRENT_BINARY_DIR}/gen/GliGL3vf/GLI_Shaders.h)
add_custom_command(OUTPUT ${R2_GL3_SHADER_H}
  COMMAND ${CMAKE_COMMAND} "-DOUT=${R2_GL3_SHADER_H}"
          "-DNAMES=gs_szTLVertexShader$<SEMICOLON>gs_szTLFragmentShader$<SEMICOLON>gs_szHwLightShader$<SEMICOLON>gs_szHwElementShader$<SEMICOLON>gs_szHwFragmentShader$<SEMICOLON>gs_szHwShadowShader$<SEMICOLON>gs_szHwShadowFragmentShader$<SEMICOLON>gs_szHwShadowShade$<SEMICOLON>gs_szToneMapCurve$<SEMICOLON>gs_szToneMapVertexShader$<SEMICOLON>gs_szToneMapFragmentShader$<SEMICOLON>gs_szBloomFragmentShader"
          "-DFILES=$<JOIN:${R2_GL3_SHADERS},$<SEMICOLON>>"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/shaders/embed.cmake
  DEPENDS ${R2_GL3_SHADERS} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/embed.cmake
  COMMENT "GliGL3vf: shaders"
  VERBATIM)

add_library(GliGL3vf SHARED ${R2_GL3_SOURCES} ${R2_GL3_SHADER_H})
# DLL/ beside the exe (a shared library is a LIBRARY output on Linux, a RUNTIME one on Windows);
# no "lib" prefix: the engine loads it by its driver name (GliGL3vf.so, GLI/GLI_linkdrv.c)
set_target_properties(GliGL3vf PROPERTIES
  PREFIX ""
  MSVC_RUNTIME_LIBRARY MultiThreadedDLL
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>/DLL
  LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>/DLL)
target_include_directories(GliGL3vf PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_BINARY_DIR}/gen
  ${CMAKE_SOURCE_DIR}/GliDX6vf.dll/include
  ${CMAKE_SOURCE_DIR}/Rayman2.exe/include)
target_compile_definitions(GliGL3vf PRIVATE USE_GLI_GL USE_SDL inline=__inline)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  # WIDE_POINTERS: group macro of the 64-bit targets (docs/PLAN.md "Platform macros")
  target_compile_definitions(GliGL3vf PRIVATE WIDE_POINTERS)
endif()
if(WIN32)
  target_compile_definitions(GliGL3vf PRIVATE WIN32 _CRT_SECURE_NO_WARNINGS)
  # version resource (Rayman2.exe/src/app/Version.rc2)
  target_sources(GliGL3vf PRIVATE src/GliGL3vf.rc)
  target_include_directories(GliGL3vf PRIVATE $<$<COMPILE_LANGUAGE:RC>:${R2_VERSION_RC_INCLUDES}>)
  set_source_files_properties(src/GliGL3vf.rc PROPERTIES OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/Rayman2.exe/src/app/Version.rc2;${R2_VERSION_DIR}/R2_Version.h")
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    # WIN64: the Windows x64 target macro beside WIN32 (docs/PLAN.md "Platform macros")
    target_compile_definitions(GliGL3vf PRIVATE WIN64)
  endif()
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_compile_definitions(GliGL3vf PRIVATE LINUX)
  # the target's C runtime names and Windows paths the prefix maps (LDR/Specif/u_script.h,
  # u_files.h): the module's own copy
  target_sources(GliGL3vf PRIVATE ${CMAKE_SOURCE_DIR}/Rayman2.exe/src/LDR/Specif/U_script.c
    ${CMAKE_SOURCE_DIR}/Rayman2.exe/src/LDR/Specif/U_files.c)
endif()
# the parent's compiler forms and target prefix (CMakeLists.txt)
target_compile_options(GliGL3vf PRIVATE $<$<NOT:$<CONFIG:Debug>>:${R2_OPT_FLAGS}> ${R2_LAX_FLAGS}
  ${R2_TARGET_PREFIX})
target_link_libraries(GliGL3vf PRIVATE SDL3::SDL3-shared)
if(R2_FIX_BUGS)
  # the shared files' driver fixes (docs/BUGS.md)
  target_compile_definitions(GliGL3vf PRIVATE RAYMAN2_FIX_BUGS)
endif()
if(R2_PERFORMANCE)
  # draws kept back per frame, one buffer store per flush, cached GL states (src/render/ogl_draw.c),
  # adaptive synchro (src/device/ogl_dev.c)
  target_compile_definitions(GliGL3vf PRIVATE RAYMAN2_PERFORMANCE)
endif()
if(R2_PROFILER)
  # the PRF chronos of the device layer (Rayman2.exe/include/PRF.h), to the exe's profiler client
  target_sources(GliGL3vf PRIVATE ${CMAKE_SOURCE_DIR}/Rayman2.exe/src/PRF/Profile.c)
  target_compile_definitions(GliGL3vf PRIVATE USE_PROFILER)
  target_link_libraries(GliGL3vf PRIVATE TracyClient)
endif()
