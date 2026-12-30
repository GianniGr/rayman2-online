# The sound driver WAVMWBVR (samples, streams from disk, the mixer, output through SDL), linked into
# the exe, whose SND module calls it directly.
add_library(WAVMWBVR STATIC
  src/Win95/Sndstrm2.c src/Win95/pc_sndtrans.c src/sndvirt.c src/sndwave.c src/Sndxd.c src/sndxdwav.c
  src/mixer/sndmix_pc.c src/sdl_sndwave.c)
target_include_directories(WAVMWBVR PRIVATE include ${CMAKE_SOURCE_DIR}/Rayman2.exe/include)
target_link_libraries(WAVMWBVR PRIVATE r2_common)
