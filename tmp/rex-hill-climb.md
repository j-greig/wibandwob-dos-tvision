# Rex hill climb: handover

For an agent starting cold. The job is to make the ten Rex features in WibWob-DOS better, one loop
at a time, and to leave this file in a state the next agent can pick up from. Written 12 Dec 2026
from main at `a6c5a00` (tvision) and `343a988` (modules-private).

Rex is Superlogical's terminal and multiplexer: a Rex server owns each PTY and clients (Mac, iOS,
Windows, the `rex` CLI) attach to it. Docs: https://www.superlogical.com/rex/docs. Tested
against Rex 1.0.1. The repo's overview is `docs/rex.md`; read it first, then `docs/program-status.md`.

## The brief

Improve the ten Rex features one loop at a time. For each loop:

1. Pick the weakest feature on the scoreboard below.
2. Write down a concrete check for "better" before changing anything. A check passes when the
   feature works end to end on a real desk, survives a restart or resume, is visible and legible
   in a screenshot (read the PNG), and needs no manual setup. Pick the parts that apply.
3. Make one change.
4. Re-run that check and the regression set (below).
5. Keep the change only if the check improved and nothing else got worse. Otherwise revert it.
6. Add a row to the loop log at the end of this file, and update the scoreboard.

Priorities, in order:

- **(a) Reliability of what exists**, resume and nested sessions first.
- **(b) Make the features feel alive and obviously useful in the desk**: the things James would
  show someone. A feature that works but nobody would notice scores low here.
- **(c) New ideas**, only after (a) and (b), ranked by demo value per effort.

Rules from James and the repo:

- Work on a branch and open a PR. James merges PRs himself; never merge.
- Read `CLAUDE.md` at the repo root before running anything. Points that bite in Rex work: never
  `ls` the repo root (thousands of `*-spawned.txt` files), build into `build-glitch/`, stop test
  desks by tmux session or exact pid (never `pkill -f`), and give every resident suite its own
  `*_TEST_NAME`.
- The private repo is mounted at `modules-private/` (clone or symlink, `modules/README.md`). Never
  commit it into tvision.

## The ten features

The ranked source list is https://claude.ai/artifact/4ciRtFEqDT6UrTuMky3fJ3. Numbers below follow
that list. "Tests" are the automated checks that exist today.

| # | Feature | Code | Tests |
| --- | --- | --- | --- |
| 1 | Program status out: the desk reports its state to its terminal (OSC 7501); Rex shows it on the tab | `app/desk_status.cpp` (`WWDOS_STATUS_OSC`), `desk_status` IPC | `tests/rex/test_program_status.py` |
| 2 | Program status in: desk terminal windows read their programs' OSC 7501 and mark the frame left of `[‖]` | `app/tvterm_view.cpp`, `app/program_status.cpp`, `terminal_status` IPC | same file |
| 3 | Residents hear Rex: every tab's status, exits and bells reach the Feed, wake the residents, get remarks from Scramble | `app/rex_sense.cpp`, `tools/rex/wibwob_relay.lua`, `tools/rex/desk_send.py` | `tests/rex/test_rex_sense.py` (relay test needs Rex) |
| 4 | Switchboard: a Works deck showing every Rex tab live (board, feed, meters, ticker) | `tools/rex/switchboard.sh`, private `works/screens/switchboard/` (PR 3 there), relay `board=` | none |
| 5 | Phone: Rex for iOS on the live desk; pasted compose text types, narrow bars stay readable, touch pan | `app/paste_keys.h`, touch pan in `app/wwdos_app.cpp` (`WWDOS_TOUCH_PAN`) | `tests/rex/test_phone.py` |
| 6 | A Rex block as a desk window, typed into from the desk | `open_rex` in `app/command_registry.cpp`, `tools/rex/rex_mirror.py` | `test_rex_sense.py` (needs Rex) |
| 7 | Resume: Rex starts the desk again after a server restart (OSC 7577) | `app/desk_status.cpp` (`OSC7577_TOKEN`, `WWDOS_RESUME`) | `test_program_status.py::test_resume_report` (the report only) |
| 8 | Tunnels: reach a desk on another Rex server as if it ran here (socket, API, `/events`) | `tools/rex/desk_tunnel.py` | none |
| 9 | Droste: desks in terminals in desks, status climbing every level, the outer desk mirroring its own Rex tab | `tools/rex/rex_droste.py` | none |
| 10 | Desynced cameras: rooms share world cells, each visitor pans their own camera | `tools/room/state_diff.py` | `tests/room/test_state_diff.py` (`TestDesyncedCameras`) |

Agent harness for all of it: `tools/rexdesk.py` (`up|ipc|look|down`, backends `rex`, `tmux`,
`pty`). Screenshots of the first build: `/mnt/project-files/rex/01` to `07` in the project's shared
files (01 nested status, 02 Scramble hears Rex, 03 Switchboard, 04 Rex block in desk, 05 Droste,
06/06b resume, 07 desynced cameras).

### Not on main: the sonifier

On 6 Dec a session on James's MacBook Air wrote `tools/rex/rex_sonify_demo.py` and a sonifier for
the Droste show: Wib (magenta) and Wob (cyan) duet cursors with trails, every note locked to D
minor, pentatonic typing, sound rendered 0.2 s ahead, `--nest 0` for a flat desk, `--wav <file>`
to record. A rendered clip is `sonify_inkey_duet_offline.mp3` in the project files. None of it is
on GitHub (checked every branch on 12 Dec). It lives only in `~/Repos/wibandwob-dos-tvision` on
the Air, uncommitted. Ask James to push it before you climb feature 9's sound.

## Current state and weak spots

Scores are 0 to 3 for each column, set from what was verified on 12 Dec and from the build
thread's notes. "?" means nobody has checked. The first loops should turn the "?"s into numbers.

| # | Works end to end | Survives restart/resume | Legible in a screenshot | No manual setup | Weak spots |
| --- | --- | --- | --- | --- | --- |
| 1 | 3 (pty test passes) | ? | 2 (only visible on Rex's tab, not in a cloud PNG) | 3 | Only checked through the pty backend this time. |
| 2 | 3 (pty test passes) | ? | 2 (one mark left of `[‖]`, small) | 3 | Mark is a single cell; no legend for what states mean. |
| 3 | 2 | ? | 2 | 1 | Relay must be started by hand with `rex do ... --all`; relay test only runs with Rex installed. Remarks rate-limited; check they feel alive and not spammy. |
| 4 | ? | ? | 2 (03 PNG) | 0 | Needs modules-private mounted and `build-works/works` built; `switchboard.sh` exits with a bare message otherwise. No test. |
| 5 | 2 | ? | ? | 2 | Real iOS client never tested (touch reports, Activity Mode, push). Only a 46x30 pty desk. |
| 6 | 2 | ? | 2 (04 PNG) | 2 | Polls `format` (no `rex block stream` in 1.0.1): latency, CPU at 10 fps; slows to 2 fps when idle. Re-check whether a newer Rex has streaming or a documented data socket. |
| 7 | 2 | 2 | ? | 1 | Off when the Rex server runs as root (cloud default). Needs a trust rule in `~/.config/rex/init.lua`. Rex passes no environment, so a resumed desk runs default `WWDOS_*` and shows BOOT. Primers did not come back in the test. |
| 8 | ? | ? | n/a | 1 | Never tested against a second real host, only locally. No test. API port defaults to 8089 (`--api-port`, `--local-port`). |
| 9 | 2 | ? | 3 (05 PNG) | 2 | James found the nested build-up boring; the sonifier cut (Air only) skips it. Costs 2+2n PTYs; check depth 3 frame rate. No test. |
| 10 | 3 (55 state_diff tests pass) | n/a | 2 (07 PNG) | 2 | Only unit-tested; no two-visitor room run since. |

Rows to start on, by the brief's priority (a): 7 (resume), 9 (nested), then 3 and 4 (manual setup).

## Setting up

### Build the desk

```sh
git submodule update --init vendor/tvision vendor/tvterm vendor/MicropolisCore
(cd vendor/tvterm && git submodule update --init --recursive)
cmake -B build-glitch -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build-glitch --target wwdos -j4      # ~3 min on 4 cores in the cloud
export WWDOS_BIN=build-glitch/app/wwdos
```

Without `vendor/MicropolisCore` the configure fails with "No SOURCES given to target:
micropolis_native".

### Install Rex

Install page: https://www.superlogical.com/rex/docs/linux/installation. The script is at
`https://pkgs.superlogical.com/rex/install.sh` (not `/install.sh` at the root). Download it to a
file, read it, then run it; the cloud's permission classifier blocks piping to sh.

```sh
mkdir -p /tmp/rexdl && curl -fsSL -o /tmp/rexdl/install.sh https://pkgs.superlogical.com/rex/install.sh
less /tmp/rexdl/install.sh
sh /tmp/rexdl/install.sh --user          # ~/.local/bin; add it to PATH
# or, as root: sh /tmp/rexdl/install.sh --tarball   (/usr/local/bin)
rex server start
rex version                               # there is no --version
```

**Blocked on 12 Dec:** from the cloud container, `pkgs.superlogical.com` and
`blob.superlogical.com` answered 403 with a "Vercel Security Checkpoint" page, though the same
install worked on 11 Dec. If that happens, run Rex work on James's Mac (Remote Control) or ask
James; the `pty` and `tmux` backends cover features 1, 2, 5 and 7's report without Rex. The cloud
proxy needs pkgs., dl., blob. and www.superlogical.com allowed (it takes no wildcard); James's
default environment has all four.

### Rex gotchas

- `rex run -s NAME` needs the session first: `rex new NAME -- bash --norc`.
- `rex run` focuses the new block: name the block with `-b` when sending or capturing.
- `rex block call` reads stdin. From scripts pass `stdin=DEVNULL` or empty input, or it hangs.
- `rex block stream` is not implemented in 1.0.1 (why `rex_mirror.py` polls).
- tmux drops OSC 7501: test status through Rex or `rexdesk.py --backend pty`.
- Read OSC 7501 records: `rex api call -s S com.superlogical.terminal.program_status '{"block_id":B,"args":{}}'`.
  `blocked` and `working` records drop when the process exits.
- **Resume (OSC 7577) is off when the server runs as root** and refused for a `nologin` shell
  (`shell_unsupported` in `rex server logs`). In the cloud, run the server as the existing uid
  1000: `setpriv --reuid=1000 --regid=1000 --clear-groups env -i HOME=/tmp/rexhome SHELL=/bin/bash XDG_RUNTIME_DIR=/tmp/rexrun rex server start`
  (make both dirs owned by 1000 first). Creating a user with `useradd` was refused by the classifier.
- Trust rule for resume, in `~/.config/rex/init.lua` of the user running the server:
  `rex.set("resume.trust.wwdos", { command = { "<repo>/build-glitch/app/wwdos" }, dir = "<repo>" })`,
  then `rex config check`, and from the desk's tab
  `rex block call -b "$REX_BLOCK" program_resume_records </dev/null` should show `"trusted":true`.

### Run a desk you can see

```sh
python3 tools/rexdesk.py up hc --backend rex --cols 120 --rows 36
python3 tools/rexdesk.py ipc hc open_terminal title=build
python3 tools/rexdesk.py look hc -o /tmp/hc.png     # text, PNG and OSC 7501 records
python3 tools/rexdesk.py down hc
```

On a Mac James watches, use `python3 tools/desk_term.py up|look|down` instead (see `CLAUDE.md`),
and run `look` after every colour or sprite change.

## Verifying

### Rex checks (run these every loop)

```sh
export WWDOS_BIN=build-glitch/app/wwdos
python3 tests/rex/test_program_status.py    # 2 tests, ~3 s
python3 tests/rex/test_phone.py             # 1 test, ~1 s
python3 tests/rex/test_rex_sense.py         # 3 tests; 2 skip without rex on PATH
python3 -m pytest -q tests/room/test_state_diff.py   # 55 tests
```

All passed on 12 Dec in the cloud (pty backend, no Rex; the two Rex-only tests skipped).

### Regression set

```sh
RESIDENT_TEST_NAME=hc_res python3 tests/resident/test_resident_input.py
python3 -m pytest -q tests/room
```

Failures already on main on 12 Dec, none from Rex work. Don't chase them inside a Rex loop; note
if the count changes.

- `test_resident_input.py`: 68 passed, 1 failed, "its text is reported" (the About text changed
  in 5a84fc4).
- `tests/room`: 4 failures in `test_chat_relay.py` (`TestPollLoopChatForwarding` x2,
  `TestIncomingChatRelay` x2) and 1 in `test_menu_cleanup.py` (View menu accelerator collision,
  `Application~s~` vs `~S~nake`).
- `tests/room/test_partykit_bridge.py::TestBridgeReconnect`: skipped without the `websockets`
  package; with websockets installed, 2 fail (`test_run_loop_retries_after_exception`,
  `test_clean_disconnect_triggers_reconnect`). Older notes said 7.
- `cmake --build build-glitch --target command_registry_test` fails to compile:
  `command_registry_test.cpp:39: 'uint8_t' has not been declared` (missing `<cstdint>`).

### Show pieces to screenshot

- `python3 tools/rex/rex_droste.py --depth 3 --png /tmp/droste.png`
- `tools/rex/switchboard.sh` (needs modules-private and `build-works/works`)
- `open_rex block=<label> session=<s>` on any desk
- `python3 tools/rex/desk_tunnel.py NAME -S <server>`

## Loop log

Add one row per loop, newest last. Keep reverted loops too: a failed idea saves the next agent
from trying it again.

| Loop | Date | Feature | Check (what "better" meant) | Before | Change | After | Kept? | Commit/PR |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | 2026-12-12 | all | baseline: Rex tests and regression set on main | see Verifying | none | n/a | n/a | a6c5a00 |
