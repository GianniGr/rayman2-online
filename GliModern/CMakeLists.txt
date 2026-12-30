# The modern renderer (docs/PLAN.md "Modern renderer"): draws the world of the engine's scene feed on
# the Vulkan driver's device, in the driver's frame. 64-bit builds with the Vulkan driver only.
set(R2_GLM_SOURCES
  src/GLM_frame.c
  src/GLM_bloom.c
  src/GLM_bounce.c
  src/GLM_glow.c
  src/GLM_motion.c
  src/GLM_pass.c
  src/GLM_scene.c
  src/GLM_shadow.c)

set(R2_GLM_GEN ${CMAKE_CURRENT_BINARY_DIR}/gen/GliModern)
set(R2_GLM_SPV)
foreach(szShader GLM_Scene.vert GLM_Scene.frag GLM_Image.vert GLM_Image.frag GLM_Shadow.vert GLM_Shadow.frag GLM_Shade.vert GLM_Shade.frag GLM_Glow.frag GLM_Tone.frag GLM_Bloom.frag GLM_Show.frag
    GLM_Still.frag GLM_Moved.vert GLM_Moved.frag)
  set(szSpv ${R2_GLM_GEN}/${szShader}.spv)
  add_custom_command(OUTPUT ${szSpv}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${R2_GLM_GEN}
    COMMAND ${R2_GLSLC} --target-env=vulkan1.2 -O -o ${szSpv} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${szShader}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${szShader} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLM_Scene.glsl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLM_Place.glsl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/GLM_Motion.glsl
    COMMENT "GliModern: ${szShader}"
    VERBATIM)
  list(APPEND R2_GLM_SPV ${szSpv})
endforeach()
set(R2_GLM_EMBED ${CMAKE_SOURCE_DIR}/GliVKvf.dll/shaders/embed_spv.cmake)
list(GET R2_GLM_SPV 0 1 szSceneSpv)
list(GET R2_GLM_SPV 2 3 9 10 11 szImageSpv)
list(GET R2_GLM_SPV 4 5 6 7 szShadowSpv)
list(GET R2_GLM_SPV 2 8 szGlowSpv)
list(GET R2_GLM_SPV 2 12 13 14 szMotionSpv)
set(R2_GLM_SHADER_H ${R2_GLM_GEN}/GLM_Shaders.h ${R2_GLM_GEN}/GLM_PassShaders.h ${R2_GLM_GEN}/GLM_ShadowShader.h
  ${R2_GLM_GEN}/GLM_GlowShader.h ${R2_GLM_GEN}/GLM_MotionShader.h)
add_custom_command(OUTPUT ${R2_GLM_SHADER_H}
  COMMAND ${CMAKE_COMMAND} "-DOUT=${R2_GLM_GEN}/GLM_Shaders.h"
          "-DNAMES=GLM_gs_a_ulSceneVertex$<SEMICOLON>GLM_gs_a_ulSceneFragment"
          "-DFILES=$<JOIN:${szSceneSpv},$<SEMICOLON>>"
          -P ${R2_GLM_EMBED}
  COMMAND ${CMAKE_COMMAND} "-DOUT=${R2_GLM_GEN}/GLM_PassShaders.h"
          "-DNAMES=GLM_gs_a_ulImageVertex$<SEMICOLON>GLM_gs_a_ulImageFragment$<SEMICOLON>GLM_gs_a_ulToneFragment$<SEMICOLON>GLM_gs_a_ulBloomFragment$<SEMICOLON>GLM_gs_a_ulShowFragment"
          "-DFILES=$<JOIN:${szImageSpv},$<SEMICOLON>>"
          -P ${R2_GLM_EMBED}
  COMMAND ${CMAKE_COMMAND} "-DOUT=${R2_GLM_GEN}/GLM_ShadowShader.h" "-DNAMES=GLM_gs_a_ulShadowVertex;GLM_gs_a_ulShadowFragment;GLM_gs_a_ulShadeVertex;GLM_gs_a_ulShadeFragment"
          "-DFILES=${szShadowSpv}" -P ${R2_GLM_EMBED}
  COMMAND ${CMAKE_COMMAND} "-DOUT=${R2_GLM_GEN}/GLM_GlowShader.h" "-DNAMES=GLM_gs_a_ulGlowVertex;GLM_gs_a_ulGlowFragment" "-DFILES=${szGlowSpv}" -P ${R2_GLM_EMBED}
  COMMAND ${CMAKE_COMMAND} "-DOUT=${R2_GLM_GEN}/GLM_MotionShader.h" "-DNAMES=GLM_gs_a_ulStillVertex;GLM_gs_a_ulStillFragment;GLM_gs_a_ulMovedVertex;GLM_gs_a_ulMovedFragment"
          "-DFILES=${szMotionSpv}" -P ${R2_GLM_EMBED}
  DEPENDS ${R2_GLM_SPV} ${R2_GLM_EMBED}
  COMMENT "GliModern: shaders"
  VERBATIM)

add_library(GliModern STATIC ${R2_GLM_SOURCES} ${R2_GLM_SHADER_H})
target_include_directories(GliModern PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include PRIVATE
  ${CMAKE_SOURCE_DIR}/GliVKvf.dll/include
  ${CMAKE_SOURCE_DIR}/Rayman2.exe/include
  ${CMAKE_CURRENT_BINARY_DIR}/gen
  ${R2_VULKAN_INCLUDE_DIR})
target_link_libraries(GliModern PUBLIC GliVKvf)
target_compile_definitions(GliModern PRIVATE RAYMAN2_MODERN RAYMAN2_WIDE_LEVELS USE_GLI_VK)
