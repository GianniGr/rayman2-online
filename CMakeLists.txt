# Modern toolchain build of Rayman2.exe (32-bit x86, current MSVC or clang-cl).
#
# MSVC (Visual Studio generator):
#   cmake -S . -B build-cmake -A Win32
#   cmake --build build-cmake --config Release
# clang-cl (from an x86 developer prompt, vcvars32.bat; any single-config generator):
#   cmake -S . -B build-clang -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
#         -DCMAKE_C_COMPILER=clang-cl -DCMAKE_C_COMPILER_TARGET=i686-pc-windows-msvc
#         -DCMAKE_LINKER=lld-link
#   cmake --build build-clang
#
# The translation units and their link order come from Rayman2.exe/tu.json, so TUs added upstream
# build without edits here. Paths to the non-shipped inputs come from local.json (see BUILDING.md):
#   vc6  Visual C++ 6.0, for DINPUT.LIB (DirectInputCreateA and the c_dfDI* data formats; current
#        SDKs ship only the DirectInput 8 library)
#
# SDL3 platform backend (R2_USE_SDL, off by default; docs/PLAN.md Phase 5): SDL3 comes from vcpkg
# in manifest mode (vcpkg.json, feature "sdl"), linked statically:
#   cmake -S . -B build-sdl -A Win32 -DR2_USE_SDL=ON -DVCPKG_TARGET_TRIPLET=x86-windows-static-md
#         -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake
#
# Linux (i686, gcc; docs/PLAN.md Phase 5 step 8): the SDL backend, the sound drivers linked in and
# the OpenGL 3.3 renderer module; SDL3 from the system (libsdl3-dev:i386):
#   cmake -S . -B build-linux -G Ninja --toolchain tools/linux-i686.cmake -DCMAKE_BUILD_TYPE=Release
#         -DR2_USE_SDL=ON -DR2_SND_LINKED=ON -DR2_GLI_DX6=OFF -DR2_GLI_GL3=ON
#   cmake --build build-linux
cmake_minimum_required(VERSION 3.20)
option(R2_USE_SDL "Window, events and timers through SDL3 (USE_SDL; needs the vcpkg toolchain)" OFF)
if(R2_USE_SDL)
  # Read by the vcpkg toolchain at project(): installs the manifest's "sdl" feature.
  list(APPEND VCPKG_MANIFEST_FEATURES sdl)
endif()
option(R2_GLI_VK "Build the Vulkan renderer driver module (DLL/GliVKvf.dll)" OFF)
if(R2_GLI_VK)
  # SDL3 with its Vulkan surfaces (manifest feature "vulkan")
  list(APPEND VCPKG_MANIFEST_FEATURES vulkan)
endif()
project(Rayman2 C)
if(WIN32)
  enable_language(RC)
endif()

# 64-bit targets need the level data built at native size (R2_WIDE_LEVELS, docs/PLAN.md "64-bit data")
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4 AND NOT R2_WIDE_LEVELS)
  message(FATAL_ERROR "Rayman2 builds as 32-bit x86 only, or 64-bit with -DR2_WIDE_LEVELS=ON: configure with -A Win32 (Linux: --toolchain tools/linux-i686.cmake)")
endif()
# Compiler forms used below: MSVC's optimisation flags or gcc/clang's; the warning policy of the
# compilers that make these C89-era forms errors (clang, clang-cl, gcc 14 and later).
if(MSVC)
  set(R2_OPT_FLAGS /O2 /Gy)
else()
  # MSVC's semantics, which the engine's code relies on: values read through a pointer of another
  # type (*(long *)&xFloat, everywhere in the math and the renderer) and signed overflow that wraps
  set(R2_OPT_FLAGS -O2 -fno-strict-aliasing -fwrapv)
endif()
set(R2_LAX_FLAGS)
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
  # MSVC only warns on these (C4133, C4013, C4047): Phase 4 cleans them.
  set(R2_LAX_FLAGS -Wno-error=incompatible-pointer-types -Wno-error=implicit-function-declaration
    -Wno-error=int-conversion)
endif()
if(NOT MSVC)
  # gnu17, not the compiler's default (gcc 15: C23, where an empty parameter list means void and
  # bool/true/false are keywords).
  set(CMAKE_C_STANDARD 17)
  set(CMAKE_C_EXTENSIONS ON)
endif()
# Keep any build tree out of git, whatever its name.
file(WRITE ${CMAKE_BINARY_DIR}/.gitignore "*
")

set(R2_DIR ${CMAKE_SOURCE_DIR}/Rayman2.exe)

# ---- local.json ---------------------------------------------------------------------------------
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${R2_DIR}/tu.json ${R2_DIR}/exports.txt)
if(WIN32)
  set(R2_LOCAL ${CMAKE_SOURCE_DIR}/local.json)
  if(NOT EXISTS ${R2_LOCAL})
    message(FATAL_ERROR "local.json missing: run `python tools/build.py --vc5 .. --vc6 .. --gog ..` once (BUILDING.md)")
  endif()
  file(READ ${R2_LOCAL} R2_LOCAL_JSON)
  string(JSON R2_VC6 GET ${R2_LOCAL_JSON} vc6)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${R2_LOCAL})
endif()

# ---- translation units, in link order ---------------------------------------------------------
file(READ ${R2_DIR}/tu.json R2_TU_JSON)
string(JSON R2_TU_COUNT LENGTH ${R2_TU_JSON} link_order)
math(EXPR R2_TU_LAST "${R2_TU_COUNT} - 1")
set(R2_SOURCES)
foreach(i RANGE ${R2_TU_LAST})
  string(JSON src GET ${R2_TU_JSON} link_order ${i} src)
  list(APPEND R2_SOURCES ${R2_DIR}/${src})
  # Per-TU retail flags (G6 = Pentium Pro scheduling, MD = DLL CRT, none) only matter for byte
  # matching; the modern build uses one codegen for every TU.
endforeach()

# ---- resources: own icon and manifest (src/app/Rayman2.rc); the icon is generated ------------
set(R2_RC)
set(R2_ICO)
# the version the log, the GitHub report and the modules' version resource name (at configure time);
# release tags only (v*): a test build's tag (test-issue4-...) is no version
execute_process(COMMAND git describe --tags --match "v[0-9]*" --always --dirty WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                OUTPUT_VARIABLE R2_GIT_VERSION OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT R2_GIT_VERSION)
  set(R2_GIT_VERSION "unknown")
endif()
if(WIN32)
  # VERSIONINFO numbers: vMAJOR.MINOR.PATCH, commits since the tag as the fourth; 0.0.0.0 without
  # a tag. R2_Version.h is included by src/app/Version.rc2 (each module's .rc).
  set(R2_VI_MAJOR 0)
  set(R2_VI_MINOR 0)
  set(R2_VI_PATCH 0)
  set(R2_VI_BUILD 0)
  if(R2_GIT_VERSION MATCHES "^v([0-9]+)\\.([0-9]+)\\.([0-9]+)")
    set(R2_VI_MAJOR ${CMAKE_MATCH_1})
    set(R2_VI_MINOR ${CMAKE_MATCH_2})
    set(R2_VI_PATCH ${CMAKE_MATCH_3})
    if(R2_GIT_VERSION MATCHES "^v[0-9.]+-([0-9]+)-g")
      set(R2_VI_BUILD ${CMAKE_MATCH_1})
    endif()
  endif()
  set(R2_VERSION_DIR ${CMAKE_BINARY_DIR}/gen/version)
  configure_file(${R2_DIR}/src/app/R2_Version.h.in ${R2_VERSION_DIR}/R2_Version.h @ONLY)
  # the resource compiler's include path of every module .rc: R2_Version.h and Version.rc2
  set(R2_VERSION_RC_INCLUDES ${R2_VERSION_DIR} ${R2_DIR}/src/app)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(R2_ICO ${CMAKE_BINARY_DIR}/Rayman2.ico)
  add_custom_command(
    OUTPUT ${R2_ICO}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/make_icon.py ${R2_ICO}
    DEPENDS ${CMAKE_SOURCE_DIR}/tools/make_icon.py
    COMMENT "Generating Rayman2.ico"
    VERBATIM)
  set(R2_RC ${R2_DIR}/src/app/Rayman2.rc)
  set_source_files_properties(${R2_RC} PROPERTIES OBJECT_DEPENDS
    "${R2_ICO};${R2_DIR}/src/app/Rayman2.manifest;${R2_DIR}/src/app/Version.rc2;${R2_VERSION_DIR}/R2_Version.h")
endif()

# ---- exports: the sound driver DLLs call back into these ---------------------------------------
file(STRINGS ${R2_DIR}/exports.txt R2_EXPORTS)
set(R2_EXPORT_FLAGS)
foreach(e ${R2_EXPORTS})
  string(STRIP "${e}" e)
  if(e)
    list(APPEND R2_EXPORT_FLAGS "/EXPORT:${e}")
  endif()
endforeach()

# ---- Linux: the configuration it builds, and its files ------------------------------------------
# One configuration (docs/PLAN.md Phase 5 step 8): window, input, timers and sound output through
# SDL; the sound drivers linked in (no driver DLLs); the OpenGL 3.3 renderer module, the only
# renderer without Direct3D. The target prefix Linux_Precomp.h comes first in every file (exe and
# both driver kinds), as the console projects of the original engine structure include theirs.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  # (checked here, before the options below get their Windows defaults)
  if(NOT R2_USE_SDL OR NOT R2_SND_LINKED OR NOT DEFINED R2_GLI_DX6 OR R2_GLI_DX6 OR NOT R2_GLI_GL3)
    message(FATAL_ERROR "Linux builds with -DR2_USE_SDL=ON -DR2_SND_LINKED=ON -DR2_GLI_DX6=OFF -DR2_GLI_GL3=ON")
  endif()
  set(R2_TARGET_PREFIX -include ${R2_DIR}/include/Linux_Precomp.h)
  # The Linux target's C runtime names and Windows paths (LDR/Specif/u_script.h, u_files.h) and the
  # renderer module loader (GLI/GLI_linkdrv.c, SDL_LoadObject).
  list(APPEND R2_SOURCES ${R2_DIR}/src/LDR/Specif/U_script.c ${R2_DIR}/src/LDR/Specif/U_files.c
    ${R2_DIR}/src/GLI/GLI_linkdrv.c)
  # The sound drivers spell some includes with a backslash (SND\snddef.h, the original's form): a
  # forwarder per name, generated (no such file name on Windows).
  set(R2_FWD_DIR ${CMAKE_BINARY_DIR}/linux_fwd)
  foreach(h snddef sndhandl)
    file(WRITE "${R2_FWD_DIR}/SND\\${h}.h" "#include \"SND/${h}.h\"\n")
  endforeach()
endif()

# ---- fork-only code (Rayman2.exe/src/app), each part behind its own define -----------------------
option(R2_REGRESS "Compile in the regression harness (src/app/regress.c; inactive unless R2_REGRESS_OUT is set)" ON)
set(R2_FORK_DEFINES)
if(R2_REGRESS)
  list(APPEND R2_SOURCES ${R2_DIR}/src/app/regress.c)
  list(APPEND R2_FORK_DEFINES RAYMAN2_REGRESS)
endif()
option(R2_NO_PROTECTION "Exclude the copy protection (RAYMAN2_NO_PROTECTION, docs/PLAN.md Phase 2)" ON)
if(R2_NO_PROTECTION)
  list(APPEND R2_FORK_DEFINES RAYMAN2_NO_PROTECTION)
endif()
option(R2_WIDESCREEN "Hor+ 3D view and 4:3 UI at wide modes (RAYMAN2_WIDESCREEN, docs/PLAN.md Display)" ON)
if(R2_WIDESCREEN)
  list(APPEND R2_SOURCES ${R2_DIR}/src/GLI/GLI_ratio.c)
  list(APPEND R2_FORK_DEFINES RAYMAN2_WIDESCREEN)
endif()
option(R2_HIGH_RESOLUTION "Display modes beyond the original's: a 32-bit ubi.ini mode takes its size at 16 bits (RAYMAN2_HIGH_RESOLUTION, docs/PLAN.md Display)" ON)
if(R2_HIGH_RESOLUTION)
  list(APPEND R2_FORK_DEFINES RAYMAN2_HIGH_RESOLUTION)
endif()
option(R2_FAST_LOADING "Refresh the loading screen progress bar at a bounded rate (RAYMAN2_FAST_LOADING)" ON)
if(R2_FAST_LOADING)
  list(APPEND R2_SOURCES ${R2_DIR}/src/GLI/GLI_fastload.c)
  list(APPEND R2_FORK_DEFINES RAYMAN2_FAST_LOADING)
endif()
option(R2_LOCAL_UBIINI "Read ubi.ini from the working directory, not the Windows directory (RAYMAN2_LOCAL_UBIINI)" ON)
if(R2_LOCAL_UBIINI)
  list(APPEND R2_FORK_DEFINES RAYMAN2_LOCAL_UBIINI)
endif()
# ubi.ini, options and saves in the user's folders unless the game folder has portable.txt
# (Windows: Documents\UbiSoft\Rayman 2; Linux: the XDG config and data folders); the folders come
# from SDL, so only with R2_USE_SDL (docs/PLAN.md User folder).
option(R2_USER_FOLDER "ubi.ini, options and saves in the user's folders (RAYMAN2_USER_FOLDER, docs/PLAN.md User folder)" ON)
if(R2_USER_FOLDER AND R2_USE_SDL)
  list(APPEND R2_SOURCES ${R2_DIR}/src/GAM/GAM_userdir.c)
  list(APPEND R2_FORK_DEFINES RAYMAN2_USER_FOLDER)
endif()
option(R2_LANGUAGE_ONCE "Language screen only until a language was chosen (RAYMAN2_LANGUAGE_ONCE, docs/PLAN.md Advanced settings)" ON)
if(R2_LANGUAGE_ONCE)
  list(APPEND R2_SOURCES ${R2_DIR}/src/GAM/GAM_langonce.c)
  list(APPEND R2_FORK_DEFINES RAYMAN2_LANGUAGE_ONCE)
endif()
option(R2_ADVANCED_SETTINGS "Port Options page in place of the website entry (RAYMAN2_ADVANCED_SETTINGS, docs/PLAN.md Advanced settings)" ON)
if(R2_ADVANCED_SETTINGS)
  list(APPEND R2_SOURCES ${R2_DIR}/src/GAM/GAM_advset.c ${R2_DIR}/src/GLI/DevQual.c
                         ${R2_DIR}/src/SCT/Specif/SectLgt.c ${R2_DIR}/src/SCT/Specif/SectMov.c ${R2_DIR}/src/SHW/Specif/ShwLevel.c)
  list(APPEND R2_FORK_DEFINES RAYMAN2_ADVANCED_SETTINGS)
endif()
# Gamepad rumble: the Dreamcast's vibration request as a script procedure (GAM/Specif/Rumble.c),
# sent to the SDL gamepads (INO/INO_rumble.h); docs/PLAN.md "Gamepad rumble".
option(R2_RUMBLE "Gamepad rumble from the Dreamcast's vibration calls (RAYMAN2_RUMBLE, docs/PLAN.md Gamepad rumble)" ON)
if(R2_RUMBLE)
  list(APPEND R2_SOURCES ${R2_DIR}/src/GAM/Specif/Rumble.c)
  list(APPEND R2_FORK_DEFINES RAYMAN2_RUMBLE)
endif()
# The hardware transform-and-lighting branch of GLI (GLI/GLI_hwdrv.c): the entry points beside the
# 42 bound when the driver offers them (the Vulkan module); DX6 and GL3 bind none. docs/PLAN.md
# "Vulkan renderer".
option(R2_GLI_HW "GLI hardware transform-and-lighting branch, bound from a driver that offers it (USE_GLI_HW, docs/PLAN.md Vulkan renderer)" ON)
if(R2_GLI_HW)
  list(APPEND R2_SOURCES ${R2_DIR}/src/GLI/GLI_hwdrv.c)
  list(APPEND R2_FORK_DEFINES USE_GLI_HW)
endif()
# Reading the Dreamcast data (DCDATA/ from the player's own disc): work in progress, so far the
# texture decoder (GLI/GLI_pvr.c, checked by tools/dc_tex_check.py) and the walk that finds the
# images' pointer slots, then the structures rebuilt in the PC's layout (GAM/Specif/DCLoad.c,
# DCWalk.c, DCConv.c, checked by tools/dc_walk_check.py); off until levels load.
option(R2_DREAMCAST_LEVELS "Read the Dreamcast levels (RAYMAN2_DREAMCAST_LEVELS, docs/PLAN.md Advanced settings; work in progress)" OFF)
if(R2_DREAMCAST_LEVELS)
  list(APPEND R2_SOURCES ${R2_DIR}/src/GLI/GLI_pvr.c
                         ${R2_DIR}/src/GLI/GLI_pvrtex.c
                         ${R2_DIR}/src/GAM/Specif/DCLoad.c
                         ${R2_DIR}/src/GAM/Specif/DCWalk.c
                         ${R2_DIR}/src/GAM/Specif/DCConv.c
                         ${R2_DIR}/src/GAM/Specif/DCLevel.c
                         ${R2_DIR}/src/GAM/Specif/DCInput.c
                         ${R2_DIR}/src/GAM/Specif/DCScript.c)
  list(APPEND R2_FORK_DEFINES RAYMAN2_DREAMCAST_LEVELS)
endif()
# Level data for targets with wide pointers (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"): the
# 32-bit images of the level blocks and their pointer slots kept beside the PC's relocated copy
# (MMG/SNA_wide.c), the .gpt streams read again as the roots of the per-module loaders
# (GAM/Specif/WideLoad.c). Work in progress: on x86 a check beside the PC's load (coverage report
# to the file named by R2_WIDE_REPORT); the only load path of 64-bit targets once the loaders exist.
option(R2_WIDE_LEVELS "Level data read at the retail layout for wide pointers (RAYMAN2_WIDE_LEVELS, docs/PLAN.md 64-bit data; work in progress)" OFF)
if(R2_WIDE_LEVELS)
  list(APPEND R2_SOURCES ${R2_DIR}/src/MMG/SNA_wide.c
                         ${R2_DIR}/src/GAM/Specif/WideLoad.c
                         ${R2_DIR}/src/GAM/Specif/WideLvl.c
                         ${R2_DIR}/src/GAM/Specif/WideFml.c
                         ${R2_DIR}/src/GAM/Specif/WideTbl.c
                         ${R2_DIR}/src/GAM/Specif/WideAni.c
                         ${R2_DIR}/src/GAM/Specif/WideStdG.c
                         ${R2_DIR}/src/GAM/Specif/WideOTyp.c
                         ${R2_DIR}/src/GAM/Specif/WideAlw.c
                         ${R2_DIR}/src/GAM/Specif/WideDynm.c
                         ${R2_DIR}/src/GAM/Specif/WideCine.c
                         ${R2_DIR}/src/GAM/Specif/WideMicr.c
                         ${R2_DIR}/src/GAM/Specif/WideWLst.c
                         ${R2_DIR}/src/GAM/Specif/WideColl.c
                         ${R2_DIR}/src/GAM/Specif/WideZdx.c
                         ${R2_DIR}/src/GAM/Specif/WideAcz.c
                         ${R2_DIR}/src/GAM/Specif/WideSnd.c
                         ${R2_DIR}/src/SND/Specif/WideBnk.c
                         ${R2_DIR}/src/GAM/Specif/WideLgt.c
${R2_DIR}/src/GAM/Specif/WideSwap.c
${R2_DIR}/src/GAM/Specif/WideEng.c
${R2_DIR}/src/GLI/Specif/WideCam.c
${R2_DIR}/src/GLI/Specif/WideTex.c
                         ${R2_DIR}/src/SCT/Specif/WideSct.c
                         ${R2_DIR}/src/HIE/Specif/WideHie.c
                         ${R2_DIR}/src/PO/Specif/WidePO.c
                         ${R2_DIR}/src/PO/Specif/WideVS.c
                         ${R2_DIR}/src/PO/Specif/WideCS.c
                         ${R2_DIR}/src/GLI/Specif/WideGeo.c
                         ${R2_DIR}/src/GLI/Specif/WideLight.c
                         ${R2_DIR}/src/GLI/Specif/WideVmt.c
                         ${R2_DIR}/src/COL/Specif/WideOct.c
                         ${R2_DIR}/src/IPT/Specif/WideIpt.c
                         ${R2_DIR}/src/FON/Specif/WideFon.c
                         ${R2_DIR}/src/IPO/Specif/WideIPO.c
                         ${R2_DIR}/src/AI/Specif/WideRule.c
                         ${R2_DIR}/src/AI/Specif/WideDsg.c
                         ${R2_DIR}/src/AI/Specif/WideWP.c
                         ${R2_DIR}/src/AI/Specif/WideGrph.c
                         ${R2_DIR}/src/MEC/Specif/WideDnm.c
                         ${R2_DIR}/src/GMT/Specif/WideGmt.c)
  list(APPEND R2_FORK_DEFINES RAYMAN2_WIDE_LEVELS)
endif()
option(R2_HIGH_FRAMERATE "Game logic at a fixed 60 Hz step on every display (RAYMAN2_HIGH_FRAMERATE, docs/PLAN.md Display)" ON)
if(R2_HIGH_FRAMERATE)
  list(APPEND R2_FORK_DEFINES RAYMAN2_HIGH_FRAMERATE)
  list(APPEND R2_SOURCES ${R2_DIR}/src/HIE/HieBlend.c ${R2_DIR}/src/POS/PosBlend.c ${R2_DIR}/src/GLI/DevLimit.c
                          ${R2_DIR}/src/GAM/PlayAnim/PlaBlend.c)
endif()
option(R2_FIX_BUGS "Fix the original engine's crashes and undefined behaviour (RAYMAN2_FIX_BUGS, docs/BUGS.md)" ON)
if(R2_FIX_BUGS)
  list(APPEND R2_FORK_DEFINES RAYMAN2_FIX_BUGS)
endif()
# Fewer calls per frame on slow machines (RAYMAN2_PERFORMANCE, docs/PLAN.md Performance): the same
# picture and the same game, with less driver and engine work per frame.
option(R2_PERFORMANCE "Less work per frame for slow machines, same picture and game (RAYMAN2_PERFORMANCE, docs/PLAN.md Performance)" ON)
if(R2_PERFORMANCE)
  list(APPEND R2_FORK_DEFINES RAYMAN2_PERFORMANCE)
endif()
# Profiler chronos (USE_PROFILER: the PRF module, src/PRF/Profile.c; docs/PLAN.md Performance),
# sent to the Tracy profiler through its client library, built here as TracyClient (shared: the exe
# and the renderer module send to one client). R2_TRACY_DIR: the Tracy source tree; its version must
# be the profiler's.
option(R2_PROFILER "Profiler chronos sent to Tracy (USE_PROFILER; needs R2_TRACY_DIR)" OFF)
if(R2_PROFILER)
  set(R2_TRACY_DIR "" CACHE PATH "Tracy source tree (public/TracyClient.cpp)")
  if(NOT EXISTS "${R2_TRACY_DIR}/public/TracyClient.cpp")
    message(FATAL_ERROR "R2_PROFILER needs R2_TRACY_DIR, the Tracy source tree of the profiler's version")
  endif()
  enable_language(CXX)
  add_library(TracyClient SHARED ${R2_TRACY_DIR}/public/TracyClient.cpp)
  set_target_properties(TracyClient PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreadedDLL
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG> LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)
  target_compile_definitions(TracyClient PUBLIC TRACY_ENABLE PRIVATE TRACY_EXPORTS INTERFACE TRACY_IMPORTS)
  target_include_directories(TracyClient PUBLIC ${R2_TRACY_DIR}/public)
  if(WIN32)
    target_link_libraries(TracyClient PRIVATE ws2_32 dbghelp)
  endif()
  list(APPEND R2_SOURCES ${R2_DIR}/src/PRF/Profile.c)
  list(APPEND R2_FORK_DEFINES USE_PROFILER)
endif()
# C runtime branches beside the Win32 ones: level data files (MMG/SNA_file.c), sound files
# (SND/SND_file.c), ini files
# (FIL/FIL_ini.c), the temp folder (FIL/FIL_path.c), the save code's copy and current folder
# (FIL/FIL_file.c), memory (MMG/PrivMmg.h). Windows keeps the Win32 API (FILE_MODE_C_WIN95); this
# option takes the C runtime there too, to check it against the regression run (docs/PLAN.md
# Phase 5, step 3).
option(R2_C_RUNTIME "C runtime instead of the Win32 API for files, ini files and memory (RAYMAN2_C_RUNTIME)" OFF)
list(APPEND R2_SOURCES ${R2_DIR}/src/MMG/SNA_file.c ${R2_DIR}/src/SND/SND_file.c ${R2_DIR}/src/FIL/FIL_ini.c
  ${R2_DIR}/src/FIL/FIL_path.c ${R2_DIR}/src/FIL/FIL_file.c)
# The C branch of the MTH matrix product (MTH/MTH_Debug.c; MTH_C_DEV targets, docs/PLAN.md Phase 4).
list(APPEND R2_SOURCES ${R2_DIR}/src/MTH/MTH_Debug.c)
if(R2_C_RUNTIME)
  list(APPEND R2_FORK_DEFINES RAYMAN2_C_RUNTIME)
endif()
# The Direct3D 6 renderer driver is built from GliDX6vf.dll/ (its tu.json, in link order) and
# linked in; ubi.ini's GLI_DllFile=GliDX6 then selects it instead of DLL/GliDX6vf.dll. Other
# drivers are still loaded from the DLL folder (GLI/GLI_linkdrv.c, DEVIATIONS 13).
option(R2_GLI_DX6 "Link the Direct3D 6 renderer driver into the exe (USE_GLI_DX6)" ON)
if(R2_GLI_DX6)
  set(R2_GLI_DIR ${CMAKE_SOURCE_DIR}/GliDX6vf.dll)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${R2_GLI_DIR}/tu.json)
  file(READ ${R2_GLI_DIR}/tu.json R2_GLI_TU_JSON)
  string(JSON R2_GLI_TU_COUNT LENGTH ${R2_GLI_TU_JSON} link_order)
  math(EXPR R2_GLI_TU_LAST "${R2_GLI_TU_COUNT} - 1")
  set(R2_GLI_SOURCES)
  foreach(i RANGE ${R2_GLI_TU_LAST})
    string(JSON src GET ${R2_GLI_TU_JSON} link_order ${i} src)
    list(APPEND R2_GLI_SOURCES ${R2_GLI_DIR}/src/${src})
  endforeach()
  add_library(GliDX6vf STATIC ${R2_GLI_SOURCES})
  set_target_properties(GliDX6vf PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
  # tu.json's include list (relative to the repo root, in search order): the driver's own headers,
  # then the exe's (GLI/GLI_BigGlobals.h, shared with the engine).
  string(JSON R2_GLI_INC_COUNT LENGTH ${R2_GLI_TU_JSON} include)
  math(EXPR R2_GLI_INC_LAST "${R2_GLI_INC_COUNT} - 1")
  foreach(i RANGE ${R2_GLI_INC_LAST})
    string(JSON inc GET ${R2_GLI_TU_JSON} include ${i})
    target_include_directories(GliDX6vf PRIVATE ${CMAKE_SOURCE_DIR}/${inc})
  endforeach()
  target_include_directories(GliDX6vf INTERFACE ${R2_GLI_DIR}/include)
  # inline=__inline: as tu.json's base_flags and the Rayman2 target (the engine headers write inline).
  target_compile_definitions(GliDX6vf PRIVATE inline=__inline)
  if(R2_FIX_BUGS)
    # the driver's fixes (docs/BUGS.md)
    target_compile_definitions(GliDX6vf PRIVATE RAYMAN2_FIX_BUGS)
  endif()
  target_compile_options(GliDX6vf PRIVATE $<$<NOT:$<CONFIG:Debug>>:${R2_OPT_FLAGS}> ${R2_LAX_FLAGS})
  list(APPEND R2_SOURCES ${R2_DIR}/src/GLI/GLI_linkdrv.c)
  list(APPEND R2_FORK_DEFINES USE_GLI_DX6)
endif()
# The sound drivers WAVMWBVR (samples, mixer, waveOut) and APMmxBVR (ADPCM streams) built from
# their folders (tu.json, in link order, without the DLL glue snddll.c) and linked in, the original
# engine's static form: without _DLL_COMPILATION_MODE the exe's SND calls them directly and loads no
# driver DLL. The retail DLL/Snd_Cpa.ini binds only these two (DLL_Sxd, DLL_Adpcm); MPEG, Midi, CD
# and record have no driver section, so retail runs them on the no-module defaults. The original
# engine's DISABLE_* switches drop those modules; their call sites give the same values.
option(R2_SND_LINKED "Link the sound drivers into the exe (no _DLL_COMPILATION_MODE)" OFF)
if(R2_SND_LINKED)
  set(R2_SND_DISABLE DISABLE_MPEG DISABLE_MIDI DISABLE_CD DISABLE_RECORD)
  list(APPEND R2_FORK_DEFINES ${R2_SND_DISABLE})
  # The drivers' MMX asm (WAVMWBVR src/mixer/mix*.asm, APMmxBVR src/mmx/mmx*.asm) or their C branches
  # (src/mixer/sndmix_pc.c, src/mmx/sndadpcm_mmx_pc.c): C by default, on every target. The asm only on
  # request and only on 32-bit x86 with MSVC or clang-cl (OPTIMIZED_FOR_MMX_WITH_ASM), for comparison;
  # the mixer's asm relies on the retail DLL's .bss layout, which this link does not reproduce (PLAN
  # Sound item 14).
  option(R2_SND_MMX_ASM "Sound drivers' MMX asm instead of their C branches (32-bit x86 MSVC only)" OFF)
  if(R2_SND_MMX_ASM AND NOT (MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 4))
    message(FATAL_ERROR "R2_SND_MMX_ASM needs a 32-bit x86 MSVC or clang-cl build")
  endif()
  if(R2_SND_MMX_ASM)
    enable_language(ASM_MASM)
  endif()
  foreach(drv WAVMWBVR APMmxBVR)
    set(dir ${CMAKE_SOURCE_DIR}/${drv}.dll)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${dir}/tu.json)
    file(READ ${dir}/tu.json json)
    string(JSON n LENGTH ${json} link_order)
    math(EXPR last "${n} - 1")
    set(srcs)
    foreach(i RANGE ${last})
      string(JSON src GET ${json} link_order ${i} src)
      if(NOT src MATCHES "(^|/)snddll\.c$|\.rc$" AND NOT (R2_USE_SDL AND src STREQUAL "pc_mixervol.c")
         AND NOT (src MATCHES "^(mixer|mmx)/.*\.asm$" AND NOT R2_SND_MMX_ASM))
        list(APPEND srcs ${dir}/src/${src})
      endif()
    endforeach()
    if(drv STREQUAL "WAVMWBVR")
      list(APPEND srcs ${dir}/src/mixer/sndmix_pc.c)
    else()
      list(APPEND srcs ${dir}/src/mmx/sndadpcm_mmx_pc.c)
    endif()
    if(R2_USE_SDL AND drv STREQUAL "WAVMWBVR")
      # Output and volume through SDL instead of waveOut and the system mixer (pc_mixervol.c).
      list(APPEND srcs ${dir}/src/sdl_sndwave.c)
    endif()
    add_library(${drv} STATIC ${srcs})
    set_target_properties(${drv} PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
    target_include_directories(${drv} PRIVATE ${dir}/include ${CMAKE_SOURCE_DIR}/WAVMWBVR.dll/include)
    target_compile_definitions(${drv} PRIVATE VISUAL ${R2_SND_DISABLE} _CRT_SECURE_NO_WARNINGS
      $<$<BOOL:${R2_USE_SDL}>:USE_SDL> $<$<BOOL:${R2_C_RUNTIME}>:RAYMAN2_C_RUNTIME>
      $<$<BOOL:${R2_SND_MMX_ASM}>:OPTIMIZED_FOR_MMX_WITH_ASM>)
    target_compile_options(${drv} PRIVATE $<$<AND:$<COMPILE_LANGUAGE:C>,$<NOT:$<CONFIG:Debug>>>:${R2_OPT_FLAGS}>
      $<$<COMPILE_LANGUAGE:C>:${R2_LAX_FLAGS}>)
    if(R2_TARGET_PREFIX)
      target_compile_options(${drv} PRIVATE ${R2_TARGET_PREFIX} -idirafter ${R2_FWD_DIR})
    endif()
  endforeach()
else()
  list(APPEND R2_FORK_DEFINES _DLL_COMPILATION_MODE)
endif()
# USE_SDL also leaves FILE_MODE_C_WIN95 unset (SND/snddef.h): the C runtime branches come with it.
if(R2_USE_SDL)
  find_package(SDL3 CONFIG REQUIRED)
  # Window, events and engine loop on the main thread, beside GAM/pc_winmain.c's Win32 parts;
  # timer counters beside the PC ones (GLI/cpu_timer.c, GLI/timer_sub2.c); input devices beside
  # INO/INO.c's DirectInput parts; the error manager's message box beside ERM/CpaError.c's; the sound
  # module's locks, threads and driver tests beside SND/snddef.h's Win32 calls.
  list(APPEND R2_SOURCES ${R2_DIR}/src/GAM/sdl_main.c)
  list(APPEND R2_SOURCES ${R2_DIR}/src/GAM/GAM_gamedir.c)
  list(APPEND R2_SOURCES ${R2_DIR}/src/GAM/GAM_errlog.c)
  # the version the log and the GitHub report name (R2_GIT_VERSION, resources section above);
  # _GNU_SOURCE for the Linux crash line (dladdr, the signal context's registers): the target
  # prefix includes the system headers before the file's first line
  set_source_files_properties(${R2_DIR}/src/GAM/GAM_errlog.c PROPERTIES
                              COMPILE_DEFINITIONS "RAYMAN2_VERSION=\"${R2_GIT_VERSION}\";$<$<PLATFORM_ID:Linux>:_GNU_SOURCE>")
  list(APPEND R2_SOURCES ${R2_DIR}/src/TMR/sdl_timer.c)
  list(APPEND R2_SOURCES ${R2_DIR}/src/INO/sdl_ino.c)
  list(APPEND R2_SOURCES ${R2_DIR}/src/IPT/Specif/sdl_ipt.c)
  list(APPEND R2_SOURCES ${R2_DIR}/src/MMG/sdl_mmg.c)
  list(APPEND R2_SOURCES ${R2_DIR}/src/ERM/sdl_erm.c)
  list(APPEND R2_SOURCES ${R2_DIR}/src/SND/sdl_snd.c)
  list(APPEND R2_FORK_DEFINES USE_SDL)
endif()
# OpenGL 3.3 renderer driver module (GliGL3vf.dll/, docs/PLAN.md "OpenGL driver"): built into
# DLL/ beside the exe; ubi.ini GLI_DllFile=GliGL3 selects it. Needs the SDL backend with SDL3 as
# a shared library (triplet x86-windows), which the exe and the driver share.
option(R2_GLI_GL3 "Build the OpenGL 3.3 renderer driver module (DLL/GliGL3vf.dll)" OFF)
if(R2_GLI_GL3)
  if(NOT R2_USE_SDL OR NOT TARGET SDL3::SDL3-shared)
    message(FATAL_ERROR "R2_GLI_GL3 needs R2_USE_SDL with SDL3 as a shared library (-DVCPKG_TARGET_TRIPLET=x86-windows)")
  endif()
  add_subdirectory(GliGL3vf.dll)
endif()
# Vulkan renderer driver module (GliVKvf.dll/, docs/PLAN.md "Vulkan renderer"): GL3's form on
# Vulkan 1.3, ubi.ini GLI_DllFile=GliVK. Same needs as the OpenGL module, plus the Vulkan headers
# and glslc (the Vulkan SDK, or the system's packages).
if(R2_GLI_VK)
  if(NOT R2_USE_SDL OR NOT TARGET SDL3::SDL3-shared)
    message(FATAL_ERROR "R2_GLI_VK needs R2_USE_SDL with SDL3 as a shared library (-DVCPKG_TARGET_TRIPLET=x86-windows)")
  endif()
  add_subdirectory(GliVKvf.dll)
endif()

add_executable(Rayman2 WIN32 ${R2_SOURCES} ${R2_RC} ${R2_ICO})
# <build>/<configuration>/ on every generator (Visual Studio's default; Ninja's is <build>/), with the
# driver modules' DLL/ beside it
set_target_properties(Rayman2 PROPERTIES OUTPUT_NAME Rayman2 MSVC_RUNTIME_LIBRARY MultiThreadedDLL
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)
target_include_directories(Rayman2 PRIVATE ${R2_DIR}/include
  $<$<COMPILE_LANGUAGE:RC>:${CMAKE_BINARY_DIR};${R2_VERSION_RC_INCLUDES}>)
# NO_STRICT: VC5-era windows.h typed handles as void * (STRICT was opt-in); the sources declare
# Win32 APIs that way.
# RAYMAN2_WINDOW_ICON: the window class loads icon group 1 of Rayman2.rc (DEVIATIONS 12).
# _DLL_COMPILATION_MODE (R2_FORK_DEFINES unless R2_SND_LINKED): as tu.json, the retail exe's sound
# binding layer (SND loads its drivers as DLLs).
target_compile_definitions(Rayman2 PRIVATE inline=__inline RAYMAN2_STANDALONE ${R2_FORK_DEFINES})
# WIN32: the Windows target macro (docs/PLAN.md "Platform macros"). MSVC got it only from CMake's
# default flags, clang-cl did not.
# _CRT_SECURE_NO_WARNINGS: the sources use the standard C string and file functions (strcpy,
# sprintf, fopen, ...) on every target; the Microsoft C runtime flags them as deprecated in favour
# of its own *_s variants, which the other targets do not have.
if(WIN32)
  target_compile_definitions(Rayman2 PRIVATE WIN32 _CRT_SECURE_NO_WARNINGS NO_STRICT RAYMAN2_WINDOW_ICON)
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    # WIN64: the Windows x64 target macro beside WIN32 (docs/PLAN.md "Platform macros")
    target_compile_definitions(Rayman2 PRIVATE WIN64)
    foreach(drv WAVMWBVR APMmxBVR)
      if(TARGET ${drv})
        target_compile_definitions(${drv} PRIVATE WIN64)
      endif()
    endforeach()
  endif()
  if(TARGET GliDX6vf)
    target_compile_definitions(GliDX6vf PRIVATE WIN32 _CRT_SECURE_NO_WARNINGS)
  endif()
  foreach(drv WAVMWBVR APMmxBVR)
    if(TARGET ${drv})
      target_compile_definitions(${drv} PRIVATE WIN32)
    endif()
  endforeach()
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  # LINUX: the Linux target macro (docs/PLAN.md "Platform macros").
  target_compile_definitions(Rayman2 PRIVATE LINUX)
  target_compile_definitions(WAVMWBVR PRIVATE LINUX)
  target_compile_definitions(APMmxBVR PRIVATE LINUX)
endif()
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  # WIDE_POINTERS: group macro of the 64-bit targets (WIN64, x86_64 LINUX), where pointers take
  # 8 bytes (docs/PLAN.md "Platform macros")
  target_compile_definitions(Rayman2 PRIVATE WIDE_POINTERS)
  foreach(drv WAVMWBVR APMmxBVR)
    if(TARGET ${drv})
      target_compile_definitions(${drv} PRIVATE WIDE_POINTERS)
    endif()
  endforeach()
endif()
# Debug (--config Debug): CMake's /Od /RTC1 instead, to run the regression with run-time checks
# (docs/BUGS.md). /O2 would conflict with /RTC1.
target_compile_options(Rayman2 PRIVATE $<$<NOT:$<CONFIG:Debug>>:${R2_OPT_FLAGS}> ${R2_LAX_FLAGS} ${R2_TARGET_PREFIX})
if(WIN32)
  if(CMAKE_C_COMPILER_ID STREQUAL "Clang")
    # DINPUT.LIB (VC6) has no SEH tables: link.exe then drops SAFESEH silently, lld-link stops.
    target_link_options(Rayman2 PRIVATE /SAFESEH:NO)
  endif()
  # /MANIFEST:NO: the linker's default manifest (UAC only) would clash with the one in Rayman2.rc,
  # which makes the exe DPI aware.
  target_link_options(Rayman2 PRIVATE /MAP /MANIFEST:NO)
  if(NOT R2_SND_LINKED)
    # Linked-in drivers call SND directly; only driver DLLs need the exports.
    target_link_options(Rayman2 PRIVATE ${R2_EXPORT_FLAGS})
  endif()
  target_link_libraries(Rayman2 PRIVATE
    kernel32 user32 gdi32 winmm advapi32 shell32
    # The sources call some CRT functions through their import slots (_imp__fprintf, ...). The UCRT
    # inlines the printf family, so it has no fprintf slot; this library supplies one.
    legacy_stdio_definitions
    ${R2_VC6}/VC98/Lib/DINPUT.LIB dxguid)
else()
  # the C library's math functions (libm)
  target_link_libraries(Rayman2 PRIVATE m)
endif()
if(R2_GLI_DX6)
  # ddraw: DirectDrawCreate and DirectDrawEnumerateExA, the driver's only imports beyond kernel32/user32.
  target_link_libraries(Rayman2 PRIVATE GliDX6vf ddraw)
endif()
if(R2_SND_LINKED)
  target_link_libraries(Rayman2 PRIVATE WAVMWBVR APMmxBVR)
endif()
if(R2_PROFILER)
  target_link_libraries(Rayman2 PRIVATE TracyClient)
endif()
if(R2_USE_SDL)
  target_link_libraries(Rayman2 PRIVATE SDL3::SDL3)
  if(TARGET WAVMWBVR)
    target_link_libraries(WAVMWBVR PRIVATE SDL3::SDL3)
    if(R2_PROFILER)
      # the output thread's feed step is a PRF chrono (Rayman2.exe/include/PRF.h); only that file
      # sees it, through a folder holding PRF.h alone: the exe's other headers share names with
      # the sound module's own (SND/sndtype.h), and gcc would take the exe's
      configure_file(${CMAKE_SOURCE_DIR}/Rayman2.exe/include/PRF.h ${CMAKE_BINARY_DIR}/prf_include/PRF.h COPYONLY)
      set_source_files_properties(${CMAKE_SOURCE_DIR}/WAVMWBVR.dll/src/sdl_sndwave.c PROPERTIES
        INCLUDE_DIRECTORIES ${CMAKE_BINARY_DIR}/prf_include COMPILE_DEFINITIONS USE_PROFILER)
    endif()
  endif()
endif()
