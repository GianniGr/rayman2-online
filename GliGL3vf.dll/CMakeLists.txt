# OpenGL 3.3 renderer driver (docs/PLAN.md "OpenGL driver"), linked into the exe: its table is
# GLI_g_stDriverGL3 (src/driver/ogl_drv.c, GLI/Specif/GLI_Drivers.h), chosen by ubi.ini
# (GLI_DllFile=GliGL3, GLI_Dll=OpenGL3). Its own files (src/) are the device layer; the rest is
# GliShared.

set(R2_GL3_SOURCES
  src/driver/ogl_drv.c
  src/device/ogl_dev.c
  src/render/ogl_draw.c
  src/render/ogl_hw.c
  src/texture/ogl_tex.c)

# The shaders (shaders/, without #version: shared by the GL drivers) as string literals in a
# generated header, rebuilt when a shader file changes; the resident elements' lighting is the
# Vulkan driver's file (GliVKvf.dll/shaders/GLI_HwLight.glsl, its GLI_GL branch)
set(R2_GL3_SHADERS
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_TLVertex.vert
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_TLVertex.frag
  ${CMAKE_SOURCE_DIR}/GliVKvf.dll/shaders/GLI_HwLight.glsl
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwElement.vert)
set(R2_GL3_SHADER_H ${CMAKE_CURRENT_BINARY_DIR}/gen/GliGL3vf/GLI_Shaders.h)
add_custom_command(OUTPUT ${R2_GL3_SHADER_H}
  COMMAND ${CMAKE_COMMAND} "-DOUT=${R2_GL3_SHADER_H}"
          "-DNAMES=gs_szTLVertexShader$<SEMICOLON>gs_szTLFragmentShader$<SEMICOLON>gs_szHwLightShader$<SEMICOLON>gs_szHwElementShader"
          "-DFILES=$<JOIN:${R2_GL3_SHADERS},$<SEMICOLON>>"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/shaders/embed.cmake
  DEPENDS ${R2_GL3_SHADERS} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/embed.cmake
  COMMENT "GliGL3vf: shaders"
  VERBATIM)

add_library(GliGL3vf STATIC ${R2_GL3_SOURCES} ${R2_GL3_SHADER_H})
target_include_directories(GliGL3vf PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_SOURCE_DIR}/Rayman2.exe/include
  ${CMAKE_CURRENT_BINARY_DIR}/gen)
target_link_libraries(GliGL3vf PUBLIC GliShared)
