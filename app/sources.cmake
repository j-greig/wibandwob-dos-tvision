# The one source list of the desktop (wwdos), read by app/CMakeLists.txt (the terminal build)
# and app/web/CMakeLists.txt (the browser build). Add a new file once, here, one per line.
# Link order is the order below. It decides the order of static registrations, so add at the end
# of a group and do not sort.
#
# A file the browser cannot build (it needs tvterm, a PTY or a system library) is also named in
# WWDOS_NATIVE_ONLY, and its stand-in under app/web/ goes in WWDOS_WEB_STUBS.
set(WWDOS_SOURCES
    wwdos_app.cpp
    test_pattern.cpp
    gradient.cpp
    screen_text.cpp
    api_ipc.cpp
    command_registry.cpp
    desk_feature.cpp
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
    ega_theme.cpp
    wibwob_view.cpp
    wibwob_engine.cpp
    room_chat_view.cpp
    llm/base/auth_config.cpp
    llm/base/llm_config.cpp
    llm/providers/claude_code_sdk_provider.cpp
    llm/providers/anthropic_api_provider.cpp
    ascii_grid_view.cpp
    ascii_image_view.cpp
    frame_file_player_view.cpp
    art_view.cpp
    hill_view.cpp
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
    text_editor_view.cpp
    browser_view.cpp
    text_wrap.cpp
    transparent_text_view.cpp
    contour_map_view.cpp
    generative_lab_view.cpp
    scramble_view.cpp
    scramble_engine.cpp
    paint/paint_canvas.cpp
    paint/paint_wwp_codec.cpp
    paint/paint_window.cpp
    windows/frame_animation_window.cpp
    paint/figlet_stamp_dialog.cpp
    micropolis_ascii_view.cpp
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
    app_chrome.cpp
    app_menus.cpp
    app_residents.cpp
    app_scramble.cpp
    app_workspace.cpp
    api_spawn.cpp
    api_windows.cpp
    api_content.cpp
    api_paint.cpp
    api_desktop.cpp
    game_terminals.cpp
    pan_mode.cpp
    pattern_windows.cpp
    image_to_text.cpp
    script_view.cpp
    paint/paint_panels.cpp
    chat_speech.cpp
)

# Left out of the browser build.
set(WWDOS_NATIVE_ONLY
    cast_player.cpp
)

# Added to the browser build only.
#   tvterm_stub: a placeholder window; tvterm_view.cpp itself compiles to nothing there (no PTY).
#   cast_player_stub: the cast player needs tvterm's emulator.
#   micropolis_stub: replaces micropolis_bridge, the engine library the native target links.
set(WWDOS_WEB_STUBS
    web/tvterm_stub.cpp
    web/cast_player_stub.cpp
    web/micropolis_stub.cpp
)
