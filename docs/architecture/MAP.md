# Where everything is

One page to find a file by what it does. The traps are in `docs/gotchas.md` (search it) and `CLAUDE.md`; a header's opening comment says how its
part works.

## The desktop (`app/`)

| you want | look in |
|---|---|
| the application and its event loop; which file holds menus, workspaces and the rest | `app/wwdos_app.cpp`; the list at the top of `app/wwdos_app.h` |
| which files are built | `app/sources.cmake`, one list for the terminal and browser builds |
| every command and its description | `app/command_registry.cpp` |
| the Unix socket: reading, authentication, dispatch | `app/api_ipc.cpp` |
| window types (`create_window type=`) | `app/window_type_registry.cpp` |
| palettes and window colours | `app/ega_theme.cpp` |
| the screen as text, screenshots, `desk_record` | `app/screen_text.cpp` |
| terminals: the window, pause and resume, casts | `app/tvterm_view.cpp`, `app/terminal_transport.cpp`, `app/cast_record.cpp`, `app/cast_player.cpp` |
| the camera over an unbounded desk | `app/pan_mode.cpp`, `docs/pan-mode.md` |
| what the desk tells its host terminal and hears from Rex | `app/program_status.cpp`, `app/desk_status.cpp`, `app/rex_sense.cpp` |
| the desktop broken in time with a beat | `app/desk_mosh.cpp` |
| text figures walking over the desk | `app/desk_sprites.cpp` |
| Scramble asleep on the warm window; weather; undo; what moved while you were away; the layout check | `app/warm_spot.cpp`, `app/desk_weather.cpp`, `app/desk_undo.cpp`, `app/came_back.cpp`, `app/layout_check.cpp` |
| Things that cross between windows, desks and pages; shared values; Scramble's one place among desks | `app/crossing.cpp`, `embed/gap/`, `tools/gap/hub.mjs`, `docs/crossings.md` |
| a sentence that the desk does; the model and its language | `app/ask.cpp`, `app/nano/`, `docs/ask.md` |
| finding anything, one box; tidying | `app/finder.cpp`, `app/finder_window.cpp`, `docs/find.md` |
| apps made from a sentence, and what they may do | `app/desk_app*.cpp`, `docs/desk-apps.md` |
| tapes: recording a desk, watching it, going on from there | `app/tape.cpp`, `app/tape_window.cpp`, `docs/tape.md` |
| jobs done at night, and the changelog | `app/night_shift.cpp`, `docs/night-shift.md` |
| what happens outside: clocks, tapes, chains | `app/outside.cpp`, `embed/gap/sources.js`, `tools/gap/source.mjs`, `docs/sources.md` |
| One cat, the twelve houses, and their contract | `app/house_life.cpp`, `app/one_cat.cpp`, `app/house.cpp`, `contracts/`, `docs/house.md` |
| which command needs which leave | `app/command_scope.cpp`, `tools/api_server/visitors.py`, `docs/agent-api.md` |
| The message board, for agents and people | `app/board.cpp`, `tools/board.py`, `tools/api_server/board.py`, `docs/board.md` |
| a drawing left for the next person, the residents' notebooks | `app/leave_window.cpp`, `app/notebook_window.cpp` |
| paint, Micropolis | `app/paint/`, `app/micropolis/` |
| chat with a model: providers, the Node bridge | `app/llm/`, `app/wibwob_view.cpp`, `docs/architecture/chat-message-flow.md` |
| Scramble the cat | `app/scramble_engine.cpp`, `app/scramble_view.cpp` |

One window is usually one `app/*_view.cpp`.

## Seams: how to add something

| to add | use | rule |
|---|---|---|
| commands, a window type, menu items, a tick | `app/desk_feature.h` | one `.cpp`, no edit to the app or the registries |
| a moving picture | `app/art_view.h` | one `.cpp`, one line in `app/art_windows.h` |
| any window class | `app/describe.h` | it says what it is, or `tools/describe_audit.py` fails |
| a file of the desk's own, under `WWDOS_HOME` | `app/shelf.h` | named by a slug, written whole or not at all |
| a call to a larger model | `app/mind.h` | asked, then looked at from a tick; there are rules for when there is none |
| a line to type in | `app/line_edit.h` | |
| words and JSON | `app/core/` | `core::lower`, `json_quote`; no copies |
| something from outside | a function in `embed/gap/sources.js` | it answers with the events since it was last asked |
| any file | `app/sources.cmake` | once; name a browser stand-in when it needs a PTY or tvterm |

A command line takes one path whether it comes from the socket, HTTP, MCP or a resident: `ApiIpcServer`'s
dispatcher (`app/api_ipc.cpp`), then the registry. The older menu items are handled in `app/wwdos_app.cpp`.

## Residents

Wib, Wob and visiting agents use the desk as the person does.

| part | file | doc |
|---|---|---|
| keys and pointer | `app/resident_input.cpp` | `docs/resident-input.md` |
| looking, acts, standing | `app/resident_senses.cpp`, `app/resident_acts.cpp` | `docs/resident-senses.md` |
| hands, teaching errors, tools they write | `app/resident_hands.cpp`, `app/resident_teach.cpp`, `app/resident_tool.cpp` | `docs/resident-world.md` |
| listening and the room | `app/resident_listen.cpp`, `app/resident_room.cpp` | `docs/resident-room.md` |
| the self on disk, sleep, dreams | `app/resident_life.cpp` | `docs/resident-life.md` |

## Sound

`app/sound/` is one mixer whose samples are the clock: synth, tracker, event scores, MIDI, voices, jam and ears
(`docs/machine-sound.md`). The drum machine is `app/tr808_engine.cpp`, `app/tr808_voice.cpp` (its sound) and
`app/tr808_view.cpp`; the TB-303 and MS-20 are `app/tb303_*`, `app/ms20_*` and `app/synth_panel.cpp`, and all three
keep time by `app/band.cpp` (`docs/band.md`). Music lives in `scores/` and `tracks/`.

## Films and other homes

| | where | doc |
|---|---|---|
| terminal films: the stage driver and its desktop | `app/stage/`, `app/film/`, page in `tfilm/` | `docs/stage-driver.md` |
| in a browser | `app/web/`, `kernel/` | `docs/web-port.md` |
| inside a PDF | `kernel/build-pdf.sh`, built copy in `pdf/` | `docs/pdf-port.md` |
| as an operating system in a tab | `unkernel/` | `unkernel/README.md` |
| on Sprites, many people at once | `partykit/`, `tools/room/`, `scripts/sprite-setup.sh` | `docs/sprites/README.md` |

The film build is compared byte for byte with another repository: read `CLAUDE.md` before touching it.

## Tools (`tools/`)

| | where |
|---|---|
| HTTP and MCP server, show layer, director surface | `tools/api_server/` (start: `start_api_server.sh`) |
| the door for outside agents | `tools/door/`, `docs/agent-door.md` |
| a private desk for a test or an agent | `tools/rexdesk.py`, `docs/rex.md` |
| a desk in a terminal a person watches | `tools/desk_term.py`, `docs/development/terminals.md` |
| stories and actors on the desk | `tools/desk_story.py`, `tools/desk_actors.py`, `docs/desk-stories.md` |
| pictures and video of a desk | `tools/ansi_to_png.py`, `tools/cast_to_video.py`, `tools/frames_to_png.py` |
| shows and launchers | `scripts/` |

## Small programs beside the desktop

`app/CMakeLists.txt` also builds `simple_tui`, `frame_file_player`, `ansi_viewer`, `paint_tui`, `tuiforge_viewer`,
`mycelium_pc`, `tv_ascii_view`, `ascii_dump` and `tvision_listbox_min`. The vintage Borland demos are in
`app/demos/`, built on their own; what porting them taught is in `TVISION_DEV.md`.

## Content

`modules/` holds primers, fonts, tapes and samples (`modules/README.md`); `modules-private` is another repository.
`paintings/`, `casts/`, `rooms/` and `residents/` hold files the desktop and the tools open. Beings are canon: copy, never redraw.
Beliefs: `docs/master-philosophy.md`, `docs/manifestos/`.

## Tests

Build first: `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --target wwdos`. `WWDOS_BIN` picks
another binary.

| what | run |
|---|---|
| residents, terminals, pan, mosh, sprites, sound: each starts its own silent desk in tmux | `python3 tests/resident/test_<name>.py` |
| every window describes itself | `python3 tools/describe_audit.py` |
| a refactor changed nothing: frames and command answers against a commit | `tests/compare_builds.sh COMMIT` |
| engine units: drum machine, synth, status parser, Micropolis, Scramble | `cmake --build build --target all scramble_engine_test && ctest --test-dir build` |
| the HTTP layer against a fake desk (needs the server's venv) | `tools/api_server/venv/bin/python -m unittest tests/test_show_api.py tests/test_show_ops.py tests/test_show_stage.py tests/test_tr808_api.py` |
| the agent door | `python3 tests/door/test_door.py` |
| Rex, phone and program status | `python3 tests/rex/test_program_status.py`, and its neighbours |
| rooms | `python3 -m pytest tests/room` |
| the stage's command table | `python3 tests/stage/test_commands_def.py` |
| built browser pages | `uv run tests/web/smoke.py`, `uv run tests/web/sound.py` |

Two checkouts testing at once need their own desk names: `RESIDENT_TEST_NAME`, `SENSES_TEST_NAME` and the others
each suite reads near its top.
