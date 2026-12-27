cmake_minimum_required(VERSION 3.10)
project(wibwob-dos-app CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# wwdos app (primary playground). Its files are listed in sources.cmake, shared with app/web.
include(sources.cmake)
add_executable(wwdos ${WWDOS_SOURCES})
target_include_directories(wwdos PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
include(nano/embed.cmake)
nano_embed(wwdos)
# The TR-808 finds modules/tr808/samples in the source tree when run from elsewhere.
set_source_files_properties(tr808_audio.cpp PROPERTIES COMPILE_DEFINITIONS "WWDOS_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\"")
# Scores, places and the small voice are found in scores/, places/, tools/voice and voice/ of the source tree when run from elsewhere.
set_source_files_properties(sound/sound_host.cpp sound/voice.cpp door_window.cpp PROPERTIES COMPILE_DEFINITIONS "WWDOS_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\"")
target_link_libraries(wwdos PRIVATE tvision tvterm-core)
include(build_number.cmake)
# The machine's sound stream (app/sound/stream.cpp) plays through an AudioQueue.
if(APPLE)
    target_link_libraries(wwdos PRIVATE "-framework AudioToolbox" "-framework CoreFoundation" "-framework CoreMIDI")
endif()

# On Linux, api_ipc.cpp uses OpenSSL for HMAC (macOS uses CommonCrypto)
if(NOT APPLE)
    find_package(OpenSSL REQUIRED)
    target_link_libraries(wwdos PRIVATE OpenSSL::Crypto)
endif()

# simple_tui (minimal reference app)
add_executable(simple_tui
    simple_tui.cpp
)
target_link_libraries(simple_tui PRIVATE tvision)

# frame_file_player (CLI player for frame-delimited text)
add_executable(frame_file_player
    frame_file_player_main.cpp
    frame_file_player_view.cpp
    ega_theme.cpp
)
target_link_libraries(frame_file_player PRIVATE tvision)

# ansi_viewer (one ANSI file in a window)
add_executable(ansi_viewer
    ansi_viewer_main.cpp
    ansi_view.cpp
)
target_link_libraries(ansi_viewer PRIVATE tvision)

# tuiforge_viewer (static viewer for tuiforge classified renders)
add_executable(tuiforge_viewer
    tuiforge_viewer.cpp
)
target_link_libraries(tuiforge_viewer PRIVATE tvision)

# mycelium_pc (standalone interactive scene: Prof. Mycelium's HyphaeCom-1)
# Loads tuiforge render at 80x50 and overlays click/key-driven state:
# calc cycles, palette rotates, sporensi spores drop, Mycelium blinks,
# LEDs flash. Default render path is $HOME/Repos/tuiforge/renders/
# mycelium-pc-1985/default (override via argv[1]).
add_executable(mycelium_pc
    mycelium_pc.cpp
    desk_clock.cpp
)
target_link_libraries(mycelium_pc PRIVATE tvision)

# paint_tui (painting MVP)
add_executable(paint_tui
    paint/paint_app.cpp
    paint/paint_canvas.cpp
    paint/paint_panels.cpp
    paint/paint_wwp_codec.cpp
    paint/paint_window.cpp
    paint/figlet_stamp_dialog.cpp
    figlet_utils.cpp
    art_view.cpp
    desk_clock.cpp
)
target_include_directories(paint_tui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(paint_tui PRIVATE tvision)

# tv_ascii_view (POC: Turbo Vision image→ASCII viewer)
add_executable(tv_ascii_view
    tvision_ascii_view_poc.cpp
    ascii_image_view.cpp
    image_to_text.cpp
    art_view.cpp
    desk_clock.cpp
)
target_compile_definitions(tv_ascii_view PRIVATE TVISION_AVAILABLE)
target_include_directories(tv_ascii_view PRIVATE ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(tv_ascii_view PRIVATE tvision)

# ascii_dump (POC fallback: stdout-only)
add_executable(ascii_dump
    tvision_ascii_view_poc.cpp
    image_to_text.cpp
)
target_include_directories(ascii_dump PRIVATE ${CMAKE_CURRENT_LIST_DIR})

# tr808_engine_test (sequencer timing, swing, pattern edits; no tvision)
add_executable(tr808_engine_test tr808_engine_test.cpp tr808_engine.cpp)
add_test(NAME tr808_engine COMMAND tr808_engine_test)

# sound_test (the machine's synth, ears and scores rendered to buffers; no tvision)
add_executable(sound_test sound/sound_test.cpp sound/synth.cpp sound/mixer.cpp sound/ears.cpp sound/score.cpp sound/tracker.cpp sound/jam_rule.cpp sound/voice.cpp)
add_test(NAME sound COMMAND sound_test)

# OSC 7501 parser, store and scanner (docs/program-status.md)
add_executable(program_status_test program_status_test.cpp program_status.cpp)
add_test(NAME program_status COMMAND program_status_test)

# scramble_engine_test (KB queries, rate limiter, engine integration)
add_executable(scramble_engine_test EXCLUDE_FROM_ALL
    scramble_engine_test.cpp
    scramble_engine.cpp
    llm/base/auth_config.cpp
)
target_link_libraries(scramble_engine_test PRIVATE tvision)

add_test(NAME scramble_engine COMMAND scramble_engine_test)

# Micropolis native Stage-0 integration (no wasm/embind glue)
file(GLOB MICROPOLIS_ENGINE_SRCS
    ${CMAKE_SOURCE_DIR}/vendor/MicropolisCore/MicropolisEngine/src/*.cpp
)
list(FILTER MICROPOLIS_ENGINE_SRCS EXCLUDE REGEX ".*emscripten\\.cpp$")

add_library(micropolis_native STATIC
    ${MICROPOLIS_ENGINE_SRCS}
)
if (CMAKE_CXX_FLAGS MATCHES "-fsanitize")     # its own code reads one past a list, which ends a desk that checks its memory (tools/shake.py)
    target_compile_options(micropolis_native PRIVATE -fno-sanitize=all)
endif()
target_include_directories(micropolis_native PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/micropolis/compat
    ${CMAKE_SOURCE_DIR}/vendor/MicropolisCore/MicropolisEngine/src
)

add_library(micropolis_bridge STATIC
    micropolis/micropolis_bridge.cpp
)
target_include_directories(micropolis_bridge PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/micropolis
)
target_link_libraries(micropolis_bridge PUBLIC micropolis_native)

add_executable(micropolis_determinism_test
    micropolis_determinism_test.cpp
)
target_link_libraries(micropolis_determinism_test PRIVATE micropolis_bridge)
add_test(NAME micropolis_determinism COMMAND micropolis_determinism_test)

add_executable(micropolis_no_ansi_test
    micropolis_no_ansi_test.cpp
)
target_link_libraries(micropolis_no_ansi_test PRIVATE micropolis_bridge)
add_test(NAME micropolis_no_ansi COMMAND micropolis_no_ansi_test)

# Main app can open the Micropolis ASCII MVP window.
target_link_libraries(wwdos PRIVATE micropolis_bridge)
