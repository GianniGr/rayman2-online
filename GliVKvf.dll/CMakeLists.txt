# Vulkan 1.3 renderer driver (docs/PLAN.md "Vulkan renderer"), linked into the exe: its table is
# GLI_g_stDriverVK (src/driver/vk_drv.c, GLI/Specif/GLI_Drivers.h), chosen by ubi.ini
# (GLI_DllFile=GliVK, GLI_Dll=Vulkan). The OpenGL driver's form: its own files (src/) are the
# device layer, the rest is GliShared. Build needs: the Vulkan headers and glslc (the Vulkan SDK,
# or the system's packages); no Vulkan library is linked (SDL loads it).

set(R2_VK_SOURCES
  src/driver/vk_drv.c
  src/device/vk_dev.c
  src/render/vk_draw.c
  src/render/vk_hw.c
  src/texture/vk_tex.c)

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
foreach(szShader GLI_TLVertex.vert GLI_TLVertex.frag GLI_HwElement.vert)
  set(szSpv ${R2_VK_GEN}/${szShader}.spv)
  add_custom_command(OUTPUT ${szSpv}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${R2_VK_GEN}
    COMMAND ${R2_GLSLC} --target-env=vulkan1.2 -O -o ${szSpv} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${szShader}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${szShader} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLI_HwLight.glsl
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
set(R2_VK_SHADER_H ${R2_VK_GEN}/GLI_Shaders.h)
add_custom_command(OUTPUT ${R2_VK_SHADER_H}
  COMMAND ${CMAKE_COMMAND} "-DOUT=${R2_VK_SHADER_H}"
          "-DNAMES=gs_a_ulTLVertexShader$<SEMICOLON>gs_a_ulTLFragmentShader$<SEMICOLON>gs_a_ulHwElementShader$<SEMICOLON>gs_a_ulHwElementCheckShader"
          "-DFILES=$<JOIN:${R2_VK_SPV},$<SEMICOLON>>"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/shaders/embed_spv.cmake
  DEPENDS ${R2_VK_SPV} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/embed_spv.cmake
  COMMENT "GliVKvf: shaders"
  VERBATIM)

add_library(GliVKvf STATIC ${R2_VK_SOURCES} ${R2_VK_SHADER_H})
target_include_directories(GliVKvf PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_SOURCE_DIR}/Rayman2.exe/include
  ${CMAKE_CURRENT_BINARY_DIR}/gen
  ${R2_VULKAN_INCLUDE_DIR})
target_link_libraries(GliVKvf PUBLIC GliShared)
