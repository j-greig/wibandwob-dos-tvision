# WibWob-DOS and Rex

Rex (Superlogical) is a terminal plus multiplexer: a Rex server owns each PTY, and clients (Mac,
iOS, Windows, the `rex` CLI) attach to it. This page lists what the desk does with it. Tested
against Rex 1.0.1. Program status itself is in `docs/program-status.md`.

| Piece | Where | What it does |
| --- | --- | --- |
| Program status out | `app/desk_status.cpp` | The desk reports its state to its terminal over OSC 7501. Rex shows it on the tab. |
| Program status in | `app/tvterm_view.cpp`, `app/program_status.cpp` | Desk terminals read their programs' OSC 7501 reports and mark the frame. |
| Residents hear Rex | `app/rex_sense.cpp`, `tools/rex/wibwob_relay.lua` | Rex events reach the Feed, wake the residents and get remarks from Scramble. |
| Switchboard | `tools/rex/switchboard.sh`, private `works/screens/switchboard` | A Works deck that shows every Rex tab live. |
| Agents drive desks in Rex | `tools/rexdesk.py` | Starts a private desk in Rex, tmux or a bare PTY, then sends keys, captures, PNGs and status. |
| A Rex block as a window | `open_rex`, `tools/rex/rex_mirror.py` | Shows a live Rex terminal inside the desk, and typing in it reaches the block. |
| Resume | `app/desk_status.cpp` (OSC 7577) | Rex starts the desk again after a server restart. |
| Tunnels | `tools/rex/desk_tunnel.py` | Reach a desk on another Rex server as if it ran here. |
| Phone | `app/paste_keys.h`, touch pan in `app/wwdos_app.cpp` | Covers the compose drawer, narrow screens and finger drags. |
| Droste | `tools/rex/rex_droste.py` | Desks in terminals in desks, with status climbing every level. |

## Install Rex in a cloud session

The container is new each session. Download the installer to a file, read it, then run it with
`--user`. That installs to `~/.local/bin` and runs no pipe to sh. Start the server with
`rex server start`.

## Gotchas

- `rex block call` reads stdin. From a script, give it `stdin=DEVNULL` or empty input, or it
  hangs or eats the caller's keys.
- `rex block stream` is not implemented in 1.0.1. That's why `rex_mirror.py` polls the `format`
  method (vt with `extra_cursor`) and slows to 2 fps when nothing changes.
- `rex run` focuses the new block. Name the block you want to send to or capture with `-b`.
- tmux drops OSC 7501. Test status through Rex or the pty backend of `rexdesk.py`.
- **Resume is off when the Rex server runs as root.** Rex also refuses a user whose login shell
  is `nologin` (reason `shell_unsupported` in `rex server logs`).

## Resume (OSC 7577)

When Rex gives the desk an `OSC7577_TOKEN`, the desk reports its own executable and working
directory at its first tick. A clean Exit sends `clear=1`, so Rex starts a shell instead. SIGTERM
and SIGHUP leave the record in place, and resident life saves the self, so the desk comes back.
`WWDOS_RESUME=0` turns the report off. Add a trust rule to `~/.config/rex/init.lua`:

```lua
rex.set("resume.trust.wwdos", {
  command = { "/path/to/wibandwob-dos-tvision/build/app/wwdos" },
  dir = "/path/to/wibandwob-dos-tvision",
})
```

Generate the rule for the current checkout with `python3 tools/rexdesk.py trust`. Review it
before placing it in your config. The harness never edits your trust settings. Run
`rex config check` to list the rule. From inside the desk's tab,
`rex block call -b "$REX_BLOCK" program_resume_records </dev/null` should show `"trusted":true`.

```sh
python3 tools/rexdesk.py up studio --backend rex --resume
python3 tools/rexdesk.py ipc studio open_primer path=modules/example-primers/primers/wibwob-faces.txt title=Twins x=1 y=1 w=34 h=20
python3 tools/rexdesk.py look studio -o /tmp/studio.png
```

Rex 1.0.1 retains settings passed to `rex new --env`. Variables assigned inside a shell
command disappear on restart. The harness persists the desk's instance, home, boot, sleep,
sound, MIDI, theme, touch and status preferences. `--resume` also enables window restore.
Primers reopen from the original file with their frame, shadow and bounds. If the file is
gone, `get_self` lists the reason under `restored`. Rex may choose a new terminal size.

Use `python3 tests/rex/test_server_resume.py` to verify a full restart without disturbing
a live server. It creates a private Unix socket, state directory and disposable trust rule,
then checks the new process ID, OSC status, screen and desk socket.

## Resident relay

For a single-command listening desk, use
`python3 tools/rexdesk.py up studio --backend rex --listen`. This opens a terminal board and,
when there is room, Scramble. It listens to **all sessions** on the connected Rex server.
Press q in the board or close its window to stop listening. The relay is a live terminal
process and must be started again after a restart. For a desk already running, use the
standalone relay below.

`rex do tools/rex/wibwob_relay.lua --all repo="$PWD" sock=/tmp/wibwob_studio.sock`
forwards status from every session. It reads outstanding questions when it attaches, then
follows new events. A root clear removes the question. A child clear leaves the root alone.
Query the current state with `python3 tools/rexdesk.py ipc studio rex_world`.

## Tunnels

```sh
python3 tools/rex/desk_tunnel.py NAME -S buildbox
```

The desk is the one `rexdesk.py up NAME` started in session `wwdos-NAME` on that server. The script:

- forwards its socket to `/tmp/wibwob_NAME.sock` here, so `show.py`, `desk_send.py` and
  `WIBWOB_INSTANCE=NAME` scripts drive it;
- starts the API in a block labelled `wwdos-api` beside the desk when none is there;
- forwards the API to `http://127.0.0.1:8089`, covering `/state`, `/events` SSE, `/tr808` and
  the show endpoints.

Ctrl-C closes the tunnels. For a dev server in any block, `rex forward open <block>` finds its port
by itself.

## The desk on a phone

Rex for iOS attaches to the Mac's Rex server, so the live desk runs on the phone. The desk handles
three things a phone does differently:

- **Compose drawer:** it sends a whole line in one write, which arrives as a paste.
  `ww::normalisePaste` turns pasted characters into keys for the text editor and the chat inputs.
  A pasted newline submits.
- **Narrow screens:** the face is never drawn over the menus. Below 80 columns the status
  indicators give way to the keys.
- **Touch pan:** below 80 columns, or with `WWDOS_TOUCH_PAN=1`, a plain drag on bare desk pans the
  camera, since a phone has no Alt key. A click there still goes through. `WWDOS_TOUCH_PAN=0`
  turns it off.

`tests/rex/test_phone.py` takes about 3 s. It runs a 46x30 desk on the pty backend and on Rex when
Rex is installed. Not tested: the iOS client itself (touch reports, Activity Mode, pushes).

## Rooms with their own cameras

The PartyKit room shares world cells (`world_x`/`world_y`), not screen cells. Each visitor pans
their own camera: a pan alone sends no delta, and a remote window lands at the right world place
through the local camera (`tools/room/state_diff.py`, `TestDesyncedCameras`).

`tests/rex/test_cameras.py` exchanges deltas over two live desk sockets. It checks a
named primer with explicit black ink under two independent camera offsets. This isolates
the room protocol from PartyKit transport and account setup.

## Show pieces

- `python3 tools/rex/rex_droste.py --depth 3`: four desks deep, art primers at every level, a
  counter of the PTYs and emulators the nesting costs, and the outer desk showing its own Rex
  tab. The question asked at the bottom reaches Rex's tab.
- `tools/rex/switchboard.sh`: every Rex tab as a board, feed, meters and ticker.
- `open_rex block=<label> session=<s>`: any Rex terminal as a desk window.

## Switchboard

`tools/rex/switchboard.sh` starts the relay and a live board. Pass a desk socket as the
first argument to send the same events to its residents. The built-in terminal view needs
only Python with curses and Rex. Use ↑/↓ to scroll and q to leave. Pass `--terminal` to
choose this view even when Works is built.

With the [private module mounted](../modules/README.md), build the optional Works view with
`cmake -S modules-private/works -B build-works && cmake --build build-works --target works`.
Its deck becomes the default. Esc closes it. Each launch uses a temporary directory unless
you set `SWITCHBOARD_DIR` to retain the board data and relay log.

### Tunnel checks

Use `--local-name near` to forward the remote socket to `/tmp/wibwob_near.sock` when the
original name is already in use locally. Use `--local-port 18089` for a separate API port.
The script probes the requested socket and API state before printing the endpoints.
`--timeout 20` controls the startup deadline. If the API does not come up, check that
the remote `python3` has the dependencies in `tools/api_server/requirements.txt`.
The loopback test in `tests/rex/test_tunnel.py` opens a primer through the forwarded
socket, reads it back via HTTP and receives a marker through the event stream.
