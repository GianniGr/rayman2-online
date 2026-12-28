# Rayman 2: the engine as a program for Windows (32 and 64 bit) and Linux (x86_64, aarch64, i686).
#
#   cmake --preset windows-x64          (or windows-x86, linux, linux-i686: CMakePresets.json)
#   cmake --build --preset windows-x64
#
# SDL3 comes from vcpkg on Windows (vcpkg.json, the presets set it up) and from the system on Linux.
# The engine is Rayman2.exe/ (sources by module: Rayman2.exe/sources.cmake); the sound drivers
# (WAVMWBVR.dll, APMmxBVR.dll) and the renderer drivers (GliShared, GliGL3vf.dll, GliVKvf.dll) are
# static libraries linked into it.
cmake_minimum_required(VERSION 3.20)   # the presets need 3.24, warnings as errors too (older: ignored)

option(R2_GLI_VK "Vulkan renderer beside the OpenGL one (USE_GLI_VK; ubi.ini GLI_DllFile=GliVK)" OFF)
option(R2_REGRESS "The regression harness (src/app/regress.c; inactive unless R2_REGRESS_OUT is set)" ON)
option(R2_WIDE_LEVELS "32-bit: the level loaders of the 64-bit builds, which always use them (docs/PLAN.md 64-bit data)" OFF)
option(R2_DREAMCAST_LEVELS "Read the Dreamcast's levels (docs/PLAN.md Advanced settings; work in progress)" OFF)
option(R2_PROFILER "Profiler chronos sent to Tracy (USE_PROFILER; needs R2_TRACY_DIR)" OFF)

if(R2_GLI_VK)
  # read by the vcpkg toolchain at project(): SDL3 with its Vulkan surfaces (manifest feature "vulkan")
  list(APPEND VCPKG_MANIFEST_FEATURES vulkan)
endif()
project(Rayman2 C)
if(WIN32)
  enable_language(RC)
endif()
find_package(SDL3 CONFIG REQUIRED)
# keep any build tree out of git, whatever its name
file(WRITE ${CMAKE_BINARY_DIR}/.gitignore "*\n")

set(CMAKE_C_STANDARD 17)   # not C23, where an empty parameter list means void
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)   # the same on every generator
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)

# ---- r2_common: what every module compiles with: target macros (docs/PLAN.md "Platform macros"),
# compiler flags, warnings ----------------------------------------------------------------------
add_library(r2_common INTERFACE)
target_link_libraries(r2_common INTERFACE SDL3::SDL3)
if(WIN32)
  # _CRT_SECURE_NO_WARNINGS: strcpy, sprintf, fopen, ... are the standard's; no *_s variants elsewhere
  target_compile_definitions(r2_common INTERFACE WIN32 _CRT_SECURE_NO_WARNINGS)
else()
  target_compile_definitions(r2_common INTERFACE LINUX)
  # the target prefix, first in every file, as the console projects of the original engine structure
  target_compile_options(r2_common INTERFACE -include ${CMAKE_SOURCE_DIR}/Rayman2.exe/include/Linux_Precomp.h)
endif()
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  target_compile_definitions(r2_common INTERFACE WIDE_POINTERS $<$<BOOL:${WIN32}>:WIN64>)
endif()

# Every warning is an error on every target (cmake --compile-no-warning-as-error: not). Off are only
# the classes that object to the original engine's way of writing, not to a possible fault:
#   parameters a function of a common signature does not use (C4100, unused-parameter)
#   a value stored in a narrower type without a cast (C4244, C4267), a constant cut by its cast (C4310)
#   a block's variable named as an outer one (C4456, C4459), a union without a name (C4201: C11)
#   gcc and clang: a switch over some of an enumeration's values, a case that runs into the next, a
#   structure's last fields left to be 0, "register" after "static", a char as an index, indentation,
#   a file read without a check, a value stored and not read again, strncpy without its final 0,
#   "\xE9" "CRAN" (ends the character's code)
set(CMAKE_COMPILE_WARNING_AS_ERROR ON)
if(MSVC)
  target_compile_options(r2_common INTERFACE $<$<NOT:$<CONFIG:Debug>>:/O2 /Gy>
    /W4 /wd4100 /wd4201 /wd4244 /wd4267 /wd4310 /wd4456 /wd4459)
else()
  # MSVC's semantics, which the engine's code relies on: values read through a pointer of another
  # type (*(long *)&xFloat, everywhere in the math and the renderer), signed overflow that wraps, a
  # global defined in several files (its link merges them), a signed plain char (ARM's is unsigned),
  # and a product rounded before it is added (gcc fuses the two where the processor can, as on
  # aarch64: other last bits)
  target_compile_options(r2_common INTERFACE $<$<NOT:$<CONFIG:Debug>>:-O2>
    -fno-strict-aliasing -fwrapv -fcommon -fsigned-char -ffp-contract=off
    -Wall -Wextra -Wundef -Wvla -Wno-unused-parameter -Wno-switch -Wno-implicit-fallthrough
    -Wno-missing-field-initializers -Wno-missing-braces -Wno-char-subscripts
    -Wno-misleading-indentation -Wno-unused-result -Wno-unused-but-set-variable
    $<$<C_COMPILER_ID:GNU>:-Wlogical-op -Wduplicated-cond -Wno-old-style-declaration -Wno-stringop-truncation>
    $<$<C_COMPILER_ID:Clang>:-Wno-string-concatenation>)
endif()

# Profiler chronos (the PRF module; docs/PLAN.md Performance), sent to the Tracy profiler through its
# client library. R2_TRACY_DIR: the Tracy source tree; its version must be the profiler's.
if(R2_PROFILER)
  set(R2_TRACY_DIR "" CACHE PATH "Tracy source tree (public/TracyClient.cpp)")
  if(NOT EXISTS "${R2_TRACY_DIR}/public/TracyClient.cpp")
    message(FATAL_ERROR "R2_PROFILER needs R2_TRACY_DIR, the Tracy source tree of the profiler's version")
  endif()
  enable_language(CXX)
  add_library(TracyClient SHARED ${R2_TRACY_DIR}/public/TracyClient.cpp)
  set_target_properties(TracyClient PROPERTIES COMPILE_WARNING_AS_ERROR OFF)
  target_compile_definitions(TracyClient PUBLIC TRACY_ENABLE PRIVATE TRACY_EXPORTS INTERFACE TRACY_IMPORTS)
  target_include_directories(TracyClient PUBLIC ${R2_TRACY_DIR}/public)
  if(WIN32)
    target_link_libraries(TracyClient PRIVATE ws2_32 dbghelp)
  endif()
  target_compile_definitions(r2_common INTERFACE USE_PROFILER)
  target_link_libraries(r2_common INTERFACE TracyClient)
endif()

# ---- the drivers --------------------------------------------------------------------------------
add_subdirectory(WAVMWBVR.dll)
add_subdirectory(APMmxBVR.dll)
add_subdirectory(GliShared)
add_subdirectory(GliGL3vf.dll)
if(R2_GLI_VK)
  add_subdirectory(GliVKvf.dll)
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    add_subdirectory(GliModern)
  endif()
endif()

# ---- the game -----------------------------------------------------------------------------------
set(R2_DIR ${CMAKE_SOURCE_DIR}/Rayman2.exe)
include(${R2_DIR}/sources.cmake)
add_executable(Rayman2 WIN32 ${R2_SOURCES})
target_include_directories(Rayman2 PRIVATE ${R2_DIR}/include)
target_link_libraries(Rayman2 PRIVATE r2_common WAVMWBVR APMmxBVR GliGL3vf)
if(R2_GLI_VK)
  target_compile_definitions(Rayman2 PRIVATE USE_GLI_VK)
  target_link_libraries(Rayman2 PRIVATE GliVKvf)
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    # the modern renderer (docs/PLAN.md "Modern renderer"): 64-bit builds with Vulkan only
    target_sources(Rayman2 PRIVATE ${R2_MODERN_SOURCES})
    target_compile_definitions(Rayman2 PRIVATE RAYMAN2_MODERN)
    target_link_libraries(Rayman2 PRIVATE GliModern)
  endif()
endif()
if(R2_REGRESS)
  target_sources(Rayman2 PRIVATE ${R2_DIR}/src/app/regress.c)
  target_compile_definitions(Rayman2 PRIVATE RAYMAN2_REGRESS)
endif()
if(R2_WIDE_LEVELS OR CMAKE_SIZEOF_VOID_P EQUAL 8)
  target_sources(Rayman2 PRIVATE ${R2_WIDE_SOURCES})
  target_compile_definitions(Rayman2 PRIVATE RAYMAN2_WIDE_LEVELS)
endif()
if(R2_DREAMCAST_LEVELS)
  target_sources(Rayman2 PRIVATE ${R2_DREAMCAST_SOURCES})
  target_compile_definitions(Rayman2 PRIVATE RAYMAN2_DREAMCAST_LEVELS)
endif()
if(R2_PROFILER)
  target_sources(Rayman2 PRIVATE ${R2_DIR}/src/PRF/Profile.c)
endif()

# The version the log and the GitHub report name (at configure time); release tags only (v*): a test
# build's tag is no version
execute_process(COMMAND git describe --tags --match "v[0-9]*" --always --dirty WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                OUTPUT_VARIABLE R2_GIT_VERSION OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT R2_GIT_VERSION)
  set(R2_GIT_VERSION "unknown")
endif()
set_source_files_properties(${R2_DIR}/src/GAM/GAM_errlog.c PROPERTIES COMPILE_DEFINITIONS "RAYMAN2_VERSION=\"${R2_GIT_VERSION}\"")

if(WIN32)
  # Resources: the icon (generated), the manifest, and VERSIONINFO: vMAJOR.MINOR.PATCH and the
  # commits since the tag as the fourth number; 0.0.0.0 without a tag
  foreach(n MAJOR MINOR PATCH BUILD)
    set(R2_VI_${n} 0)
  endforeach()
  if(R2_GIT_VERSION MATCHES "^v([0-9]+)\\.([0-9]+)\\.([0-9]+)(-([0-9]+)-g)?")
    set(R2_VI_MAJOR ${CMAKE_MATCH_1})
    set(R2_VI_MINOR ${CMAKE_MATCH_2})
    set(R2_VI_PATCH ${CMAKE_MATCH_3})
    if(CMAKE_MATCH_5)
      set(R2_VI_BUILD ${CMAKE_MATCH_5})
    endif()
  endif()
  set(R2_VERSION_DIR ${CMAKE_BINARY_DIR}/gen/version)
  configure_file(${R2_DIR}/src/app/R2_Version.h.in ${R2_VERSION_DIR}/R2_Version.h @ONLY)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(R2_ICO ${CMAKE_BINARY_DIR}/Rayman2.ico)
  add_custom_command(OUTPUT ${R2_ICO}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/make_icon.py ${R2_ICO}
    DEPENDS ${CMAKE_SOURCE_DIR}/tools/make_icon.py
    COMMENT "Generating Rayman2.ico"
    VERBATIM)
  set(R2_RC ${R2_DIR}/src/app/Rayman2.rc)
  set_source_files_properties(${R2_RC} PROPERTIES OBJECT_DEPENDS
    "${R2_ICO};${R2_DIR}/src/app/Rayman2.manifest;${R2_DIR}/src/app/Version.rc2;${R2_VERSION_DIR}/R2_Version.h")
  target_sources(Rayman2 PRIVATE ${R2_RC} ${R2_ICO})
  target_include_directories(Rayman2 PRIVATE
    $<$<COMPILE_LANGUAGE:RC>:${CMAKE_BINARY_DIR};${R2_VERSION_DIR};${R2_DIR}/src/app>)
  # /MANIFEST:NO: the linker's default manifest (UAC only) would clash with the one in Rayman2.rc,
  # which makes the exe DPI aware
  target_link_options(Rayman2 PRIVATE /MAP /MANIFEST:NO)
else()
  # dladdr, the signal context's registers: the target prefix includes the system headers before the file's first line
  set_source_files_properties(${R2_DIR}/src/GAM/Specif/LNX_System.c PROPERTIES COMPILE_DEFINITIONS _GNU_SOURCE)
  target_link_libraries(Rayman2 PRIVATE m)
endif()
