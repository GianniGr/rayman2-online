# The sound driver APMmxBVR (ADPCM streams: music, speech), linked into the exe, whose SND module calls
# it directly.
add_library(APMmxBVR STATIC src/SndAdpcm.c src/sdl_sndahead.c src/pc_sndxdadpcm.c src/mmx/sndadpcm_mmx_pc.c)
target_include_directories(APMmxBVR PRIVATE include ../WAVMWBVR.dll/include ${CMAKE_SOURCE_DIR}/Rayman2.exe/include)
target_link_libraries(APMmxBVR PRIVATE r2_common)
