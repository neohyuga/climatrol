cmake_minimum_required(VERSION 3.20)
project(psii_recomp C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(WARN -Wall -Werror -Wno-unused-label -Wno-unused-but-set-variable -Wno-format-truncation)

# The game's code: the English retranslation with the port's changes, built and lifted from your ROM
# (tools/build_edition.py, then PSII_EDITION=rt tools/emit.py). Never committed.
set(GEN_DIR ${CMAKE_SOURCE_DIR}/build/gen-rt)
file(GLOB GEN_SOURCES CONFIGURE_DEPENDS ${GEN_DIR}/psii_*.c)
if(NOT GEN_SOURCES)
  message(FATAL_ERROR "No generated code in build/gen-rt: run tools/build_edition.py and PSII_EDITION=rt tools/emit.py first")
endif()
# The difference from Rev A to that game, compiled in (tools/build_edition.py).
set(PSII_DELTA ${CMAKE_SOURCE_DIR}/build/delta-rt/rt_delta.c)
if(NOT EXISTS ${PSII_DELTA})
  message(FATAL_ERROR "No build/delta-rt/rt_delta.c: run tools/build_edition.py first")
endif()

# Recompiled game code + CPU semantics
add_library(psii_code STATIC ${GEN_SOURCES} psii/m68k.c psii/diag.c)
target_include_directories(psii_code PUBLIC psii ${GEN_DIR})
target_compile_options(psii_code PRIVATE ${WARN})

# The same with block tracing, for debugging (psii/trace.c)
add_library(psii_code_trace STATIC ${GEN_SOURCES} psii/m68k.c psii/diag.c psii/trace.c)
target_include_directories(psii_code_trace PUBLIC psii ${GEN_DIR})
target_compile_definitions(psii_code_trace PUBLIC PSII_TRACE)
target_compile_options(psii_code_trace PRIVATE ${WARN})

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

add_library(psii_hw STATIC psii/bus.c psii/vdp.c psii/sound.c psii/psg.c psii/frame.c psii/run.c psii/userdir.c psii/wide.c psii/widemap.c psii/speed.c psii/z80_impl.c
  psii/music.c psii/patch.c ${PSII_DELTA} psii/slots.c psii/mods.c
  psii/ym2612.cpp ${YMFM_DIR}/ymfm_opn.cpp ${YMFM_DIR}/ymfm_adpcm.cpp ${YMFM_DIR}/ymfm_ssg.cpp ${YMFM_DIR}/ymfm_misc.cpp)
target_include_directories(psii_hw PRIVATE ${YMFM_DIR} ${CHIPS_DIR})
target_include_directories(psii_hw PUBLIC psii)
target_link_libraries(psii_hw PUBLIC Threads::Threads ZLIB::ZLIB m)
if(NINTENDO_SWITCH)
  target_compile_definitions(psii_hw PUBLIC PSII_SWITCH)   # userdir.c: the SD card paths
endif()
target_compile_options(psii_hw PRIVATE $<$<COMPILE_LANGUAGE:C>:${WARN}>)
set_source_files_properties(psii/z80_impl.c PROPERTIES COMPILE_OPTIONS "-w")

# Headless front end: scripted input, PPM screenshots
add_executable(psii_headless psii/platform_headless.c)
target_link_libraries(psii_headless PRIVATE psii_hw psii_code psii_hw)
target_compile_options(psii_headless PRIVATE ${WARN})

add_executable(psii_headless_trace psii/platform_headless.c)
target_link_libraries(psii_headless_trace PRIVATE psii_hw psii_code_trace psii_hw)
target_compile_options(psii_headless_trace PRIVATE ${WARN})

# Window config file, no SDL.
add_executable(psii_wincfg_test psii/wincfg_test.c psii/wincfg.c psii/settings.c psii/userdir.c)
target_include_directories(psii_wincfg_test PRIVATE psii)
target_compile_options(psii_wincfg_test PRIVATE ${WARN})

# Gamepad map, no SDL and no pad. 
add_executable(psii_padmap_test psii/padmap_test.c psii/padmap.c)
target_include_directories(psii_padmap_test PRIVATE psii)
target_compile_options(psii_padmap_test PRIVATE ${WARN})

# Which screens get plane margins. No SDL and no running game.
add_executable(psii_widemap_test psii/widemap_test.c psii/widemap.c)
target_include_directories(psii_widemap_test PRIVATE psii)
target_compile_options(psii_widemap_test PRIVATE ${WARN})

add_executable(psii_wide_test psii/wide_test.c)
target_include_directories(psii_wide_test PRIVATE psii)
target_compile_options(psii_wide_test PRIVATE ${WARN})

# On-screen pad map, no SDL and no touchscreen.
add_executable(psii_touch_test psii/touch_test.c psii/touch.c)
target_include_directories(psii_touch_test PRIVATE psii)
target_compile_options(psii_touch_test PRIVATE ${WARN})

# Launcher pages, no SDL and no window.
add_executable(psii_menu_test psii/menu_test.c psii/menu.c psii/settings.c psii/wincfg.c psii/userdir.c)
target_include_directories(psii_menu_test PRIVATE psii)
target_compile_options(psii_menu_test PRIVATE ${WARN})

# Save-path and in-game save check (no window). psii_save_test rom.bin save.sram
add_executable(psii_save_test psii/save_test.c)
target_link_libraries(psii_save_test PRIVATE psii_hw psii_code psii_hw)
target_compile_options(psii_save_test PRIVATE ${WARN})

# The BPS applier against a fake Rev A image. No SDL and no ROM file.
add_executable(psii_patch_test psii/patch_test.c psii/patch.c)
target_include_directories(psii_patch_test PRIVATE psii)
target_compile_options(psii_patch_test PRIVATE ${WARN})

# Save-slot dates. No SDL and no bus. psii_slots_test
add_executable(psii_slots_test psii/slots_test.c psii/slots.c psii/userdir.c)
target_include_directories(psii_slots_test PRIVATE psii)
target_compile_options(psii_slots_test PRIVATE ${WARN})

# Ten start-and-return trips, no window. psii_cycle_test rom.bin save.sram
add_executable(psii_cycle_test psii/cycle_test.c)
target_link_libraries(psii_cycle_test PRIVATE psii_hw psii_code psii_hw)
target_compile_options(psii_cycle_test PRIVATE ${WARN})

# The game: SDL3 window, input, pacing, saves.
# Android's SDL activity loads libmain.so and calls SDL_main. Desktop stays an executable.
execute_process(
  COMMAND git rev-parse --short=12 HEAD
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  OUTPUT_VARIABLE PSII_GIT_REV
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
  RESULT_VARIABLE PSII_GIT_RC)
if(NOT PSII_GIT_RC EQUAL 0 OR NOT PSII_GIT_REV)
  set(PSII_GIT_REV "dev")
endif()

if(NINTENDO_SWITCH)
  # Homebrew .nro (devkitA64 + libnx + switch-sdl2): packaging/build-switch.sh builds the psii_switch target.
  # SDL3 has no public Switch port, so the launcher's SDL3 calls go through psii/sdl3_on_sdl2.h (PSII_SWITCH).
  add_executable(psii_switch psii/platform_switch.c psii/padmap.c psii/wincfg.c psii/settings.c psii/touch.c psii/menu.c
    psii/launcher.c psii/font_switch.c)
  target_include_directories(psii_switch PRIVATE ${DEVKITPRO}/portlibs/switch/include/SDL2 ${CMAKE_SOURCE_DIR}/third_party/stb)
  target_link_libraries(psii_switch PRIVATE psii_hw psii_code psii_hw SDL2 EGL glapi drm_nouveau nx)
  target_compile_definitions(psii_switch PRIVATE PSII_VERSION="${PSII_GIT_REV}"
    PSII_FONT_TTF="${CMAKE_SOURCE_DIR}/res/fonts/NotoSans-Regular.ttf")
  target_compile_options(psii_switch PRIVATE ${WARN})
  set_source_files_properties(psii/font_switch.c PROPERTIES OBJECT_DEPENDS ${CMAKE_SOURCE_DIR}/res/fonts/NotoSans-Regular.ttf)
  add_custom_command(TARGET psii_switch POST_BUILD
    COMMAND ${DEVKITPRO}/tools/bin/nacptool --create "Phantasy Star II" "psii-recomp" "${PSII_GIT_REV}" psii.nacp
    COMMAND ${DEVKITPRO}/tools/bin/elf2nro $<TARGET_FILE:psii_switch> psii.nro --nacp=psii.nacp --icon=${CMAKE_SOURCE_DIR}/packaging/psii-recomp.jpg
    BYPRODUCTS psii.nro psii.nacp)
  return()
endif()

find_package(SDL3 CONFIG)
if(SDL3_FOUND)
  set(PSII_SDL_SOURCES psii/platform_sdl.c psii/padmap.c psii/wincfg.c psii/settings.c psii/touch.c psii/menu.c psii/launcher.c)
  if(ANDROID)
    list(APPEND PSII_SDL_SOURCES psii/platform_android.c)
  endif()
  if(ANDROID)
    add_library(main SHARED ${PSII_SDL_SOURCES})
    # ymfm is C++. The NDK only pulls in the static C++ runtime if the link is C++.
    set_property(TARGET main PROPERTY LINKER_LANGUAGE CXX)
    target_link_libraries(main PRIVATE psii_hw psii_code psii_hw SDL3::SDL3)
    target_include_directories(main PRIVATE ${CMAKE_SOURCE_DIR}/third_party/stb)
    target_compile_definitions(main PRIVATE PSII_VERSION="${PSII_GIT_REV}")
    target_compile_options(main PRIVATE ${WARN})
  else()
    add_executable(psii ${PSII_SDL_SOURCES})
    target_link_libraries(psii PRIVATE psii_hw psii_code psii_hw SDL3::SDL3)
    target_include_directories(psii PRIVATE ${CMAKE_SOURCE_DIR}/third_party/stb)
    target_compile_definitions(psii PRIVATE PSII_VERSION="${PSII_GIT_REV}")
    target_compile_options(psii PRIVATE ${WARN})
  endif()
else()
  message(WARNING "SDL3 not found: building only the headless front end")
endif()
