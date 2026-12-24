cmake_minimum_required(VERSION 3.10)
project(wibwob-dos-app CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Common sources used by multiple apps
set(TV_COMMON_SOURCES
    test_pattern.cpp
    gradient.cpp
    glitch_engine.cpp
    frame_capture.cpp
    api_ipc.cpp
    command_registry.cpp
    resident_input.cpp
    resident_senses.cpp
    resident_acts.cpp
    desk_sprites.cpp
    desk_mosh.cpp
    resident_life.cpp
    resident_tool.cpp
    describe.cpp
    resident_hands.cpp
    resident_teach.cpp
    resident_listen.cpp
    resident_room.cpp
    wibwob_background.cpp
    window_type_registry.cpp
    theme_manager.cpp
    ega_theme.cpp
    wibwob_view.cpp
    wibwob_engine.cpp
    room_chat_view.cpp
    llm/base/auth_config.cpp
    llm/base/llm_config.cpp
    llm/base/llm_provider_factory.cpp
    llm/base/tool_executor.cpp
    llm/providers/claude_code_sdk_provider.cpp
    llm/providers/anthropic_api_provider.cpp
    llm/tools/time_tools.cpp
    llm/tools/tui_tools.cpp
)

# wwdos app (primary playground)
add_executable(wwdos
    wwdos_app.cpp
    ${TV_COMMON_SOURCES}
    ascii_grid_view.cpp
    ascii_image_view.cpp
    frame_file_player_view.cpp
    art_view.cpp
    animated_blocks_view.cpp
    animated_gradient_view.cpp
    animated_score_view.cpp
    animated_ascii_view.cpp
    game_of_life_view.cpp
    quadra_view.cpp
    snake_view.cpp
    tr808_engine.cpp
    tr808_audio.cpp
    tr808_view.cpp
    sound/synth.cpp
    sound/mixer.cpp
    sound/stream.cpp
    sound/sound_host.cpp
    sound/synth_view.cpp
    sound/ears.cpp
    sound/score.cpp
    sound/score_view.cpp
    sound/tracker.cpp
    sound/tracker_view.cpp
    sound/midi.cpp
    sound/midi_view.cpp
    sound/jam.cpp
    sound/jam_rule.cpp
    sound/voice.cpp
    rogue_view.cpp
    deep_signal_view.cpp
    app_launcher_view.cpp
    ascii_gallery_view.cpp
    generative_verse_view.cpp
    generative_orbit_view.cpp
    generative_mycelium_view.cpp
    generative_torus_view.cpp
    generative_monster_portal_view.cpp
    generative_cube_view.cpp
    generative_monster_verse_view.cpp
    generative_monster_cam_view.cpp
    # DISABLED: generative_ascii_cam_view.cpp
    text_editor_view.cpp
    browser_view.cpp
    text_wrap.cpp
    transparent_text_view.cpp
    ansi_view.cpp
    wibwob_scroll_test.cpp
    contour_map_view.cpp
    generative_lab_view.cpp
    scramble_view.cpp
    scramble_engine.cpp
    paint/paint_canvas.cpp
    paint/paint_palette.cpp
    paint/paint_status.cpp
    paint/paint_tools.cpp
    paint/paint_wwp_codec.cpp
    paint/paint_window.cpp
    windows/frame_animation_window.cpp
    paint/figlet_stamp_dialog.cpp
    micropolis_ascii_view.cpp
    micropolis_tool_palette.cpp
    tvterm_view.cpp
    terminal_transport.cpp
    cast_record.cpp
    cast_player.cpp
    figlet_utils.cpp
    figlet_text_view.cpp
    backrooms_tv_view.cpp
    feed_view.cpp
    program_status.cpp
    desk_status.cpp
    rex_sense.cpp
)
target_include_directories(wwdos PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# The TR-808 finds modules/tr808/samples in the source tree when run from elsewhere.
set_source_files_properties(tr808_audio.cpp PROPERTIES COMPILE_DEFINITIONS "WWDOS_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\"")
# Scores are found in scores/ of the source tree when run from elsewhere.
set_source_files_properties(sound/sound_host.cpp PROPERTIES COMPILE_DEFINITIONS "WWDOS_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\"")
target_link_libraries(wwdos PRIVATE tvision tvterm-core)
# Help > About shows a build number (commits on this branch) and the short commit, read when cmake configures.
execute_process(COMMAND git rev-list --count HEAD WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                OUTPUT_VARIABLE WWDOS_BUILD_NO OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
execute_process(COMMAND git rev-parse --short HEAD WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                OUTPUT_VARIABLE WWDOS_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
set_source_files_properties(wwdos_app.cpp PROPERTIES COMPILE_DEFINITIONS
    "WWDOS_BUILD_NO=\"${WWDOS_BUILD_NO}\";WWDOS_COMMIT=\"${WWDOS_COMMIT}\"")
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

# ansi_viewer (optional demo; only if main exists)
if (EXISTS ${CMAKE_CURRENT_LIST_DIR}/ansi_viewer_main.cpp)
    add_executable(ansi_viewer
        ansi_viewer_main.cpp
        ansi_view.cpp
    )
    target_link_libraries(ansi_viewer PRIVATE tvision)
endif()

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
)
target_link_libraries(mycelium_pc PRIVATE tvision)

# tvision_listbox_min (isolated scroll test used during tuiforge_viewer
# debugging — standalone TListBox in a TWindow to rule out env issues.)
add_executable(tvision_listbox_min tvision_listbox_min.cpp)
target_link_libraries(tvision_listbox_min PRIVATE tvision)

# paint_tui (painting MVP)
add_executable(paint_tui
    paint/paint_app.cpp
    paint/paint_canvas.cpp
    paint/paint_palette.cpp
    paint/paint_status.cpp
    paint/paint_tools.cpp
    paint/paint_wwp_codec.cpp
    paint/paint_window.cpp
    paint/figlet_stamp_dialog.cpp
    figlet_utils.cpp
)
target_include_directories(paint_tui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(paint_tui PRIVATE tvision)

# tv_ascii_view (POC: Turbo Vision image→ASCII viewer)
add_executable(tv_ascii_view
    tvision_ascii_view_poc.cpp
)
target_compile_definitions(tv_ascii_view PRIVATE TVISION_AVAILABLE)
target_include_directories(tv_ascii_view PRIVATE ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(tv_ascii_view PRIVATE tvision)

# ascii_dump (POC fallback: stdout-only)
add_executable(ascii_dump
    tvision_ascii_view_poc.cpp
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

# command_registry_test (native ctest coverage for registry capability payload)
add_executable(command_registry_test EXCLUDE_FROM_ALL
    command_registry_test.cpp
    command_registry.cpp
    resident_input.cpp
    resident_senses.cpp
    resident_acts.cpp
    desk_mosh.cpp
    ega_theme.cpp
    resident_life.cpp
    resident_tool.cpp
    describe.cpp
    resident_hands.cpp
    resident_teach.cpp
    resident_listen.cpp
    resident_room.cpp
    desk_status.cpp
    program_status.cpp
    rex_sense.cpp
)
target_link_libraries(command_registry_test PRIVATE tvision)

add_test(NAME command_registry COMMAND command_registry_test)

# scramble_engine_test (KB queries, rate limiter, engine integration)
add_executable(scramble_engine_test EXCLUDE_FROM_ALL
    scramble_engine_test.cpp
    scramble_engine.cpp
    command_registry.cpp
    resident_input.cpp
    resident_senses.cpp
    resident_acts.cpp
    desk_mosh.cpp
    ega_theme.cpp
    resident_life.cpp
    resident_tool.cpp
    describe.cpp
    resident_hands.cpp
    resident_teach.cpp
    resident_listen.cpp
    resident_room.cpp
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
