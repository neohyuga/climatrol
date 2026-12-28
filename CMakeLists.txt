cmake_minimum_required(VERSION 3.20)
project(climatrol C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(WARN -Wall -Werror -Wno-unused-label -Wno-unused-but-set-variable -Wno-format-truncation)

# The game's code: the English retranslation with the port's changes, built and lifted from your ROM
# (tools/build_edition.py, then CLIM_EDITION=rt tools/emit.py). Never committed.
set(GEN_DIR ${CMAKE_SOURCE_DIR}/build/gen-rt)
file(GLOB GEN_SOURCES CONFIGURE_DEPENDS ${GEN_DIR}/clim_*.c)
if(NOT GEN_SOURCES)
  message(FATAL_ERROR "No generated code in build/gen-rt: run tools/build_edition.py and CLIM_EDITION=rt tools/emit.py first")
endif()
# The difference from Rev A to that game, compiled in (tools/build_edition.py).
set(CLIM_DELTA ${CMAKE_SOURCE_DIR}/build/delta-rt/rt_delta.c)
if(NOT EXISTS ${CLIM_DELTA})
  message(FATAL_ERROR "No build/delta-rt/rt_delta.c: run tools/build_edition.py first")
endif()
# Item and technique descriptions the port draws (tools/gen_desc.py, run by build_edition.py).
set(CLIM_DESC ${CMAKE_SOURCE_DIR}/build/delta-rt/rt_desc.c)
# The battle backgrounds (tools/make_backdrops.py, run by build_edition.py).
set(CLIM_BACKDROP_ART ${CMAKE_SOURCE_DIR}/build/delta-rt/rt_backdrop.c)

# Where the dungeon map reads from (tools/gen_map.py).
set(CLIM_MAP_AT ${CMAKE_SOURCE_DIR}/build/delta-rt/rt_map.c)

# Recompiled game code + CPU semantics
add_library(clim_code STATIC ${GEN_SOURCES} climatrol/m68k.c climatrol/diag.c)
target_include_directories(clim_code PUBLIC climatrol ${GEN_DIR})
target_compile_options(clim_code PRIVATE ${WARN})

# The same with block tracing, for debugging (climatrol/trace.c)
add_library(clim_code_trace STATIC ${GEN_SOURCES} climatrol/m68k.c climatrol/diag.c climatrol/trace.c)
target_include_directories(clim_code_trace PUBLIC climatrol ${GEN_DIR})
target_compile_definitions(clim_code_trace PUBLIC CLIM_TRACE)
target_compile_options(clim_code_trace PRIVATE ${WARN})

# Sound chips, fetched into third_party/ (see README); ymfm is built without warnings-as-errors
set(YMFM_DIR ${CMAKE_SOURCE_DIR}/third_party/ymfm/src)
if(NOT EXISTS ${YMFM_DIR}/ymfm_opn.cpp)
  message(FATAL_ERROR "third_party/ymfm is missing: git clone https://github.com/aaronsgiles/ymfm third_party/ymfm")
endif()
set(CHIPS_DIR ${CMAKE_SOURCE_DIR}/third_party/chips/chips)
if(NOT EXISTS ${CHIPS_DIR}/z80.h)
  message(FATAL_ERROR "third_party/chips is missing: git clone --depth 1 https://github.com/floooh/chips third_party/chips")
endif()

# Hardware: bus, VDP, sound, frame loop. z80_impl.c is the chips header (zlib); its warnings are not ours.
find_package(Threads REQUIRED)
find_package(ZLIB REQUIRED)

add_library(clim_hw STATIC climatrol/bus.c climatrol/vdp.c climatrol/sound.c climatrol/psg.c climatrol/frame.c climatrol/run.c climatrol/userdir.c climatrol/wide.c climatrol/widemap.c climatrol/clouds.c climatrol/clouds_art.c climatrol/speed.c climatrol/z80_impl.c
  climatrol/music.c climatrol/patch.c ${CLIM_DELTA} climatrol/desc.c climatrol/picture.c climatrol/backdrop.c climatrol/battler.c ${CLIM_BACKDROP_ART} climatrol/slotinfo.c climatrol/places.c climatrol/mapdata.c climatrol/map.c ${CLIM_MAP_AT} ${CLIM_DESC} climatrol/slots.c climatrol/bestiary.c climatrol/stats.c climatrol/statscreen.c climatrol/musicscreen.c climatrol/mods.c
  climatrol/ym2612.cpp ${YMFM_DIR}/ymfm_opn.cpp ${YMFM_DIR}/ymfm_adpcm.cpp ${YMFM_DIR}/ymfm_ssg.cpp ${YMFM_DIR}/ymfm_misc.cpp)
target_include_directories(clim_hw PRIVATE ${YMFM_DIR} ${CHIPS_DIR})
target_include_directories(clim_hw PUBLIC climatrol)
target_link_libraries(clim_hw PUBLIC Threads::Threads ZLIB::ZLIB m)
if(NINTENDO_SWITCH)
  target_compile_definitions(clim_hw PUBLIC CLIM_SWITCH)   # userdir.c: the SD card paths
endif()
target_compile_options(clim_hw PRIVATE $<$<COMPILE_LANGUAGE:C>:${WARN}>)
set_source_files_properties(climatrol/z80_impl.c PROPERTIES COMPILE_OPTIONS "-w")

# Headless front end: scripted input, PPM screenshots
add_executable(climatrol_headless climatrol/platform_headless.c)
target_link_libraries(climatrol_headless PRIVATE clim_hw clim_code clim_hw)
target_compile_options(climatrol_headless PRIVATE ${WARN})

add_executable(climatrol_headless_trace climatrol/platform_headless.c)
target_link_libraries(climatrol_headless_trace PRIVATE clim_hw clim_code_trace clim_hw)
target_compile_options(climatrol_headless_trace PRIVATE ${WARN})

# Window config file, no SDL.
add_executable(clim_wincfg_test climatrol/wincfg_test.c climatrol/wincfg.c climatrol/settings.c climatrol/userdir.c)
target_include_directories(clim_wincfg_test PRIVATE climatrol)
target_compile_options(clim_wincfg_test PRIVATE ${WARN})

# Gamepad map, no SDL and no pad. 
add_executable(clim_padmap_test climatrol/padmap_test.c climatrol/padmap.c)
target_include_directories(clim_padmap_test PRIVATE climatrol)
target_compile_options(clim_padmap_test PRIVATE ${WARN})

# Which screens get plane margins. No SDL and no running game.
add_executable(clim_widemap_test climatrol/widemap_test.c climatrol/widemap.c)
target_include_directories(clim_widemap_test PRIVATE climatrol)
target_compile_options(clim_widemap_test PRIVATE ${WARN})

add_executable(clim_clouds_test climatrol/clouds_test.c climatrol/clouds_art.c)
target_include_directories(clim_clouds_test PRIVATE climatrol)
target_compile_options(clim_clouds_test PRIVATE ${WARN})

add_executable(clim_wide_test climatrol/wide_test.c)
target_include_directories(clim_wide_test PRIVATE climatrol)
target_compile_options(clim_wide_test PRIVATE ${WARN})

# The dungeon map's reading of the ROM. clim_map_test rom-rt.bin [level]
add_executable(clim_map_test climatrol/map_test.c climatrol/mapdata.c climatrol/places.c ${CLIM_MAP_AT})
target_include_directories(clim_map_test PRIVATE climatrol)
target_compile_options(clim_map_test PRIVATE ${WARN})

# On-screen pad map, no SDL and no touchscreen.
add_executable(clim_touch_test climatrol/touch_test.c climatrol/touch.c)
target_include_directories(clim_touch_test PRIVATE climatrol)
target_compile_options(clim_touch_test PRIVATE ${WARN})

# Launcher pages, no SDL and no window.
add_executable(clim_menu_test climatrol/menu_test.c climatrol/menu.c climatrol/settings.c climatrol/wincfg.c climatrol/userdir.c)
target_include_directories(clim_menu_test PRIVATE climatrol)
target_compile_options(clim_menu_test PRIVATE ${WARN})

# Save-path and in-game save check (no window). clim_save_test rom.bin save.sram
add_executable(clim_save_test climatrol/save_test.c)
target_link_libraries(clim_save_test PRIVATE clim_hw clim_code clim_hw)
target_compile_options(clim_save_test PRIVATE ${WARN})

# The BPS applier against a fake Rev A image. No SDL and no ROM file.
add_executable(clim_patch_test climatrol/patch_test.c climatrol/patch.c)
target_include_directories(clim_patch_test PRIVATE climatrol)
target_compile_options(clim_patch_test PRIVATE ${WARN})

# Save-slot dates. No SDL and no bus. clim_slots_test
add_executable(clim_slots_test climatrol/slots_test.c climatrol/slots.c climatrol/userdir.c)
target_include_directories(clim_slots_test PRIVATE climatrol)
target_compile_options(clim_slots_test PRIVATE ${WARN})

# Bestiary counts through the registers, on a temporary file.
add_executable(clim_bestiary_test climatrol/bestiary_test.c climatrol/bestiary.c climatrol/userdir.c)
target_include_directories(clim_bestiary_test PRIVATE climatrol)
target_compile_options(clim_bestiary_test PRIVATE ${WARN})

# Ten start-and-return trips, no window. clim_cycle_test rom.bin save.sram
# Play statistics and their file. clim_stats_test
add_executable(clim_stats_test climatrol/stats_test.c climatrol/stats.c climatrol/userdir.c)
target_include_directories(clim_stats_test PRIVATE climatrol)
target_compile_options(clim_stats_test PRIVATE ${WARN})

add_executable(clim_cycle_test climatrol/cycle_test.c)
target_link_libraries(clim_cycle_test PRIVATE clim_hw clim_code clim_hw)
target_compile_options(clim_cycle_test PRIVATE ${WARN})

# The game: SDL3 window, input, pacing, saves.
# Android's SDL activity loads libmain.so and calls SDL_main. Desktop stays an executable.
# The version shown: the release tag ("v0.4.0"), "+N" for N commits after it, or the commit in a clone without tags.
execute_process(
  COMMAND git describe --tags --match "v[0-9]*" --always
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  OUTPUT_VARIABLE CLIM_GIT_REV
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
  RESULT_VARIABLE CLIM_GIT_RC)
if(NOT CLIM_GIT_RC EQUAL 0 OR NOT CLIM_GIT_REV)
  set(CLIM_GIT_REV "dev")
endif()
string(REGEX REPLACE "-([0-9]+)-g[0-9a-f]+$" "+\\1" CLIM_GIT_REV "${CLIM_GIT_REV}")

if(NINTENDO_SWITCH)
  # Homebrew .nro (devkitA64 + libnx + switch-sdl2): packaging/build-switch.sh builds the climatrol_switch target.
  # SDL3 has no public Switch port, so the launcher's SDL3 calls go through climatrol/sdl3_on_sdl2.h (CLIM_SWITCH).
  add_executable(climatrol_switch climatrol/platform_switch.c climatrol/padmap.c climatrol/wincfg.c climatrol/settings.c climatrol/touch.c climatrol/menu.c
    climatrol/launcher.c climatrol/launcher_art.c climatrol/font_switch.c)
  target_include_directories(climatrol_switch PRIVATE ${DEVKITPRO}/portlibs/switch/include/SDL2 ${CMAKE_SOURCE_DIR}/third_party/stb)
  target_link_libraries(climatrol_switch PRIVATE clim_hw clim_code clim_hw SDL2 EGL glapi drm_nouveau nx)
  target_compile_definitions(climatrol_switch PRIVATE CLIM_VERSION="${CLIM_GIT_REV}"
    CLIM_FONT_TTF="${CMAKE_SOURCE_DIR}/res/fonts/NotoSans-Regular.ttf")
  target_compile_options(climatrol_switch PRIVATE ${WARN})
  set_source_files_properties(climatrol/font_switch.c PROPERTIES OBJECT_DEPENDS ${CMAKE_SOURCE_DIR}/res/fonts/NotoSans-Regular.ttf)
  add_custom_command(TARGET climatrol_switch POST_BUILD
    COMMAND ${DEVKITPRO}/tools/bin/nacptool --create "Climatrol" "Climatrol" "${CLIM_GIT_REV}" climatrol.nacp
    COMMAND ${DEVKITPRO}/tools/bin/elf2nro $<TARGET_FILE:climatrol_switch> climatrol.nro --nacp=climatrol.nacp --icon=${CMAKE_SOURCE_DIR}/packaging/climatrol.jpg
    BYPRODUCTS climatrol.nro climatrol.nacp)
  return()
endif()

find_package(SDL3 CONFIG)
if(SDL3_FOUND)
  set(CLIM_SDL_SOURCES climatrol/platform_sdl.c climatrol/padmap.c climatrol/wincfg.c climatrol/settings.c climatrol/touch.c climatrol/menu.c climatrol/launcher.c climatrol/launcher_art.c)
  if(ANDROID)
    list(APPEND CLIM_SDL_SOURCES climatrol/platform_android.c)
  endif()
  if(ANDROID)
    add_library(main SHARED ${CLIM_SDL_SOURCES})
    # ymfm is C++. The NDK only pulls in the static C++ runtime if the link is C++.
    set_property(TARGET main PROPERTY LINKER_LANGUAGE CXX)
    target_link_libraries(main PRIVATE clim_hw clim_code clim_hw SDL3::SDL3)
    target_include_directories(main PRIVATE ${CMAKE_SOURCE_DIR}/third_party/stb)
    target_compile_definitions(main PRIVATE CLIM_VERSION="${CLIM_GIT_REV}")
    target_compile_options(main PRIVATE ${WARN})
  else()
    # The music pack converter and its decoders: desktop only. The decoders' warnings are not ours.
    set(DR_LIBS_DIR ${CMAKE_SOURCE_DIR}/third_party/dr_libs)
    if(NOT EXISTS ${DR_LIBS_DIR}/dr_mp3.h)
      message(FATAL_ERROR "third_party/dr_libs is missing: git clone --depth 1 https://github.com/mackron/dr_libs third_party/dr_libs")
    endif()
    if(NOT EXISTS ${CMAKE_SOURCE_DIR}/third_party/stb/stb_vorbis.c)
      message(FATAL_ERROR "third_party/stb/stb_vorbis.c is missing: get it from https://github.com/nothings/stb")
    endif()
    # libarchive unpacks zip, 7z and rar. Built here with zlib and liblzma only: a system's copy brings in
    # tens of megabytes of libraries these formats do not need.
    if(NOT EXISTS ${CMAKE_SOURCE_DIR}/third_party/libarchive/CMakeLists.txt)
      message(FATAL_ERROR "third_party/libarchive is missing: git clone --depth 1 --branch v3.8.12 https://github.com/libarchive/libarchive third_party/libarchive")
    endif()
    find_package(LibLZMA REQUIRED)
    foreach(off MBEDTLS NETTLE OPENSSL LIBB2 LZ4 LZO ZSTD BZip2 LIBXML2 BSDXML EXPAT PCREPOSIX PCRE2POSIX
                LIBGCC TAR CPIO CAT UNZIP XATTR ACL TEST INSTALL WERROR)
      set(ENABLE_${off} OFF CACHE BOOL "" FORCE)
    endforeach()
    add_subdirectory(third_party/libarchive EXCLUDE_FROM_ALL)
    set_source_files_properties(climatrol/convert_libs.c PROPERTIES COMPILE_OPTIONS "-w")
    add_executable(climatrol ${CLIM_SDL_SOURCES} climatrol/convert.c climatrol/convert_libs.c)
    target_include_directories(climatrol PRIVATE ${DR_LIBS_DIR} ${CMAKE_SOURCE_DIR}/third_party/libarchive/libarchive)
    target_link_libraries(climatrol PRIVATE archive_static)
    target_link_libraries(climatrol PRIVATE clim_hw clim_code clim_hw SDL3::SDL3)
    target_include_directories(climatrol PRIVATE ${CMAKE_SOURCE_DIR}/third_party/stb)
    target_compile_definitions(climatrol PRIVATE CLIM_VERSION="${CLIM_GIT_REV}")
    target_compile_options(climatrol PRIVATE ${WARN})
  endif()
else()
  message(WARNING "SDL3 not found: building only the headless front end")
endif()
