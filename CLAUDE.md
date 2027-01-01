# wibandwob-dos-tvision

**Making a piece as Wib&Wob (a film, a song, a drawing)? Start in `j-greig/wibwob`:** who we are, the places, lettering and voices are there, and `uv run tools/film.py new NAME` there films with this repo. This repo is the instrument.

**Repo disambiguation** — two similarly-named repos, easy to conflate:
- `wibandwob-dos-tvision` (THIS repo): C++ / Turbo Vision build + vintage demos
- `~/Repos/wibandwob-dos`: TS / bun TUI — WibWob-DOS app, microapps (wibwobworld flightsim), control API :8099

When a session touches both, SAY SO explicitly at each switch: name the repo and branch before running git commands or editing files there.

**Before you change or drive a part of the desk:** `grep -in <its file or name> docs/gotchas.md` (`pan`, `rex`, `tr808`, `resident`, `sound`).
Each line there is one trap, with the file it is about. A new trap goes there too; this file is only for what every session needs.

- This repository is public. `tools/hooks/pre-push` stops a push that carries a file copied from a private one (`git config core.hooksPath tools/hooks` once per clone). Read private drawings from where they live; never copy them in.
- Never `ls` the repo root: it holds thousands of `*-spawned.txt` files (one per plain `send_text`). List directories with `ls -d */`.
- Build vintage demos standalone: `cmake -B build/demos -S app/demos && cmake --build build/demos -j8` (targets: `demo_golem`, `demo_winwin`, `demo_corpus`, +20 more)
- The pan desk in a terminal James watches (Rex on the MacBook Air, Ghostty on the work iMac): `python3 tools/desk_term.py up|play|check|look|down`. Run `look` after every `up` and after any colour or sprite change, and read the PNGs before reporting: the same output shows different colours per terminal and theme. Rules for colour code: `docs/development/terminals.md`.
- To launch/drive any other TUI binary in Ghostty via AppleScript, see `docs/development/ghostty-applescript.md`
- Build a second binary in `build-glitch/` (`cmake -B build-glitch -S . && cmake --build build-glitch --target wwdos`) when another agent runs `build/app/wwdos`; rebuilding `build/` under a running instance is avoidable risk.
- Replace a macOS binary with `rm` then `cp` (new inode). Copying over a binary that has run gets the new process killed at launch (stale code-signature cache) with nothing in the log.
- Stop a test instance by its tmux session (`tmux kill-session -t <name>`) or its exact pid, never `pkill -f <binary path>`: the tmux server keeps the command line of the session that started it, so the pattern matches the server and kills every session on it, other agents' included.
- A fresh git worktree has empty `vendor/` submodules (tvterm has nested ones): `git submodule update --init --reference <main checkout>/vendor/<name> vendor/<name>`, and the same inside `vendor/tvterm` for `deps/tvision` and `deps/vterm/libvterm`, before `cmake -B`.
- The on-chain repo (`wibandwob-dos-onchain`) builds films from a pinned copy (`tools/vendor_sync.py` there; `--check`,
  `--to-core`). Keep `app/film/CMakeLists.txt` flags and source order equal to its `wwdos-min` target: the two wasm
  files are compared byte for byte. Its token build is frozen; `app/film/boot/` is compared there, never copied.
- `tfilm/base/film.html` is the built film page; the on-chain `dist/wwdos-min-webgl.html` is its own copy. After a
  change to the film engine, its views, `kernel/pages/` or `kernel/tools/bundle.py`, run `tfilm/scripts/check-base.sh`
  and commit the new page with the change when the difference is intended.
- After changing `app/stage/stage.cpp`'s lists or adding a command: `python3 tests/stage/test_commands_def.py`.
- The resident suites' default tmux and socket names (`residenttest`, `sensestest`, `worldtest`) are shared by every checkout: when another agent may be running them, set `RESIDENT_TEST_NAME`, `SENSES_TEST_NAME`, `WORLD_TEST_NAME` to names of your own, or two desktops answer on one socket and windows "vanish".
- Menu command numbers are global: before adding one, grep `app/` for the number (9800-9879 the desk features' items, given out by `desk_feature.h`; 9940-9949 the residents' life, 9950s the Residents menu, 9960 the Feed, 9975-9976 the desk mosh, 9977 Pan Home). A clash runs the other command with no error.
- One source list, `app/sources.cmake`, feeds the terminal build and the browser desktop (`app/web/CMakeLists.txt`): add a new file there once. A file that needs tvterm or a PTY also goes in `WWDOS_NATIVE_ONLY`, with a stub from `app/web/` in `WWDOS_WEB_STUBS`, or `kernel/build-web.sh` stops linking. `uv run tests/web/sound.py` checks the page's WebAudio.
- Fresh cloud machine, to have a desk: `tools/cloud_setup.sh --desk me` (about a second: it starts a desk and prints how to look at it and drive it; film packages install behind it, log `/tmp/wwdos-film-packages.log`). For films and tests, wait for all of it: `tools/cloud_setup.sh` (seconds with a ready-made build; GitHub makes one after each `app/` change on main, `.github/workflows/ready-build.yml`). Trying ideas: `tools/tries.py` runs dozens of desks at once and lays them on a sheet (`docs/tries.md`); do that before making one version properly.
- Commands are one table (`app/command_registry.cpp`): name, what it needs (`Params::missing`, `app/command_params.h`), what runs it, description. The socket's own verbs are a second table in `app/api_ipc.cpp`, only for what answers differently there. `tests/command_record.py` (part of `compare_builds.sh`) shows any changed answer.
- Commands with a pass (`may=`): `app/command_scope.cpp` decides what each command reaches. A new command that is not listed there is `out`: no pass, app from elsewhere or night job may use it. A command that reads the person's own papers, runs a program or takes a path stays `out`.
- One dispatcher: `ww::deskRun`/`deskRunAs` take a name and a map; build and split command lines with `ww::commandLine`/`commandWords`, never by hand. In `exec_command`, `name=` is the command, so own parameters are `called=`, `what=`.
- The nets that dream screens (`tools/dream/`): `docs/dream-desk/AGENTS.md`. The map of the nets themselves is `dream-nets/AGENTS.md` in the private modules repo; the good ones are not on its `main`.
- One cat (`docs/house.md`): the twelve drawings are private and never go in this repo; the desk reads them from `WWDOS_HOUSES` or `modules-private/one-cat/houses.txt`, written by `tools/gap/one_cat.mjs` from the page. The page owns the pictures and the rules; do not redraw them here.
- One clock (`app/desk_clock.cpp`, `docs/desk-clock.md`): anything that moves reads `ww::Clock`, `ww::wallTime()` and `ww::dice()`, not `std::chrono` or `std::random_device`, or it goes on while the desk is stopped. `desk_clock`, `desk_step`; `WWDOS_RATE=0 WWDOS_SEED=7` for a desk that is filmed (`tools/deskstep.py`); several desks side by side, each with its own time: `tools/deskwall.py`.
- One grid: every character in a film sits in one cell of 80 x 50, captions, titles and sung words too (James's rule). Write words with `land.put`/`put_big` or through the desk, never as pixels over a picture; `tools/film_check.py FILM` finds any that are not.
- Films of the desk: `tools/film.py new|still|film|check|join` (`docs/film-kit.md`); a painter bug or a slow frame belongs in `tools/cells_paint.py`. `app/ega_theme.cpp` is compiled into the film engine, whose wasm is compared byte for byte: a colour for the desktop only goes in `TWwdosApp::getPalette` or `app/readable.h` (`ww::dimmed` for dim words that can be read on their paper).
- A new source file goes in `WWDOS_BY_NAME` in `app/sources.cmake`, in its place in the alphabet, so two branches do not meet on one line. Commands that take a size read it with `Params::sized/wide/high` (`w`/`h` and `width`/`height`).
- `tests/desk_record.py` runs on a stopped clock with a seed: two runs of one build are the same, so any line that differs is a change. New output that holds a time or a made-up name needs a mask there.
- Moans (`app/moan.cpp`, `tools/moans.py`; a film made elsewhere asks with `--ask`; `docs/moans.md`): the desk counts every `err` it answers and every word a command that opens a window was given and did not read. Read a command's words through `Params`, or name them in its description. When something here got in your way, `moan words=`; before starting work on the desk, look at what is moaned about most and mend one.
- Shake (`tools/shake.py build|run|less`): random commands, keys and clicks on a desk that checks its own memory. Run it after a change to windows, dialogs or input; `less SEED` gives the fewest lines that still end the desk.
