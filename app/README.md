# TUI Applications (C++ Source Guide)

This directory contains the C++ Turbo Vision applications built in this repo.

Where each part lives and how to run the tests: [docs/architecture/MAP.md](../docs/architecture/MAP.md). API server behavior and endpoints live in `../tools/api_server/README.md`.

## Applications

### wwdos
The desktop itself: windows, residents, sound, terminals, paint, games and pictures.
- **Build**: `cmake . -B ./build && cmake --build ./build`
- **Run**: `./build/app/wwdos`
- **Debug logging**: `app/run_wwdos_logged.sh` (stderr to `app/logs/wwdos_<time>.log`: session IDs, raw JSON, IPC traces)

### simple_tui
Basic TUI application demonstrating fundamental Turbo Vision usage:
- **Features**: Simple window with basic menu and status line
- **Purpose**: Learning/reference implementation
- **Build**: `cmake . -B ./build && cmake --build ./build`
- **Run**: `./build/app/simple_tui`

### frame_file_player
Timer-based ASCII animation player that loads frame files:
- **Features**: Plays frame-delimited text files using UI timers (no threads), configurable FPS, working menubar
- **File format**: Frames separated by `----` lines, optional `FPS=NN` header
- **Build**: `cmake . -B ./build && cmake --build ./build`
- **Run**: `./build/app/frame_file_player --file app/frames_demo.txt [--fps NN]`
- **Documentation**: See [FRAME_PLAYER.md](FRAME_PLAYER.md)

## Window Auto-sizing

When using File → Open Text/Animation… in the wwdos app, the window automatically sizes to fit the content:
- Text files: width = longest line; height = total lines.
- Animation files (`----`-delimited): sized to the largest frame (max width/height across frames).
The window never exceeds the desktop area and uses sensible minimum dimensions.

## Filming the desk

- `desk_record action=start file=/tmp/a.cast fps=12` writes what the desk shows as an asciicast; `action=stop` ends it.
- `python3 tools/cast_to_video.py /tmp/a.cast out.mp4` makes the video; `--stills` saves pictures.
- `open_cast` plays the same file in a window.
- `tools/deskfilm.py` films a picture you write as one function of time, with real windows moved by command: `play()` films it,
  `preview()` shows single frames without a desk. `python3 tools/deskfilm.py /tmp/a.cast` films a short example.
- A desk of any size filmed frame by frame, 4K included: `tools/widefilm.py` and `tools/cells_paint.py`, `docs/wide-desk.md`.
- `scroll_window id=ID to=LINE` (or `by=LINES`) scrolls a window that has a vertical scroll bar; with neither it only reports `line` and `last`.

## The Hill

- `open_hill` opens the built-in text (`hills/sea.inc`); `open_hill path=FILE` opens your own in the same format.
- `[words]` marks a group that can be taken out; groups nest. The text must still read well after each cut.
- `@N who words` is a line somebody says after N cuts.

## Checking a change

- `tests/compare_builds.sh COMMIT` builds that commit beside the working tree and compares every picture window's
  frames, every command's answer to good and bad parameters, and the screens while a person types and clicks
  (`tests/desk_screens.py`). A mosh step or a clock can fall differently on a busy machine: run it again before
  believing a small difference.
- `WWDOS_BIN=<wwdos> python3 tests/resident/test_desk_keeps.py` checks workspaces, screenshots and the recorder.

## Build System

All applications use CMake and link against the main Turbo Vision library:
```bash
# From repo root
cmake . -B ./build -DCMAKE_BUILD_TYPE=Release
cmake --build ./build
```

## Files Structure

**Core Applications:**
- `sources.cmake` - Every file of wwdos, for the terminal and the browser build
- `wwdos_app.cpp` - The desktop: start, event loop, menu commands. `wwdos_app.h` lists the files that hold the rest (`app_*.cpp`, `api_*.cpp`, `pan_mode.cpp`)
- `simple_tui.cpp` - Basic TUI example
- `frame_file_player_main.cpp` - Frame animation player

**Support Files:**
- `test_pattern.h`, `test_pattern.cpp` - Test pattern generation
- `gradient.{h,cpp}` - Gradient rendering views
- `frame_file_player_view.{h,cpp}` - Animation player view
- `art_view.{h,cpp}` - Base for the animated pictures: timer, keys, window and shared arithmetic; `art_windows.h` lists them
- `screen_text.{h,cpp}` - Reads the screen as text or colour text; writes screenshots, casts and `desk_record`
- `hill_view.cpp`, `hills/*.inc` - The Hill: a sentence climbed by taking words out of it
- `animated_score_view.{h,cpp}` - Musical-score style ASCII animation
- `CMakeLists.txt` - Targets: wwdos, the small programs and the unit tests
- `frames_demo.txt` - Sample animation file
- `*.monojson` - Sample drawings for File > Open Monodraw

**Documentation:**
- `README.md` - This file
- `FRAME_PLAYER.md` - Animation player documentation
- `BACKROOMS_TV.md` - The live ASCII art generator window

## Programmatic Control API

The WibWob-DOS app can be controlled remotely via a REST API + MCP server.

- **API server details + endpoint examples**: [../tools/api_server/README.md](../tools/api_server/README.md)
- **Interactive docs** (when server is running): `http://127.0.0.1:8089/docs`

**MCP Integration**: http://127.0.0.1:8089/mcp (for Claude Code / AI agents)
