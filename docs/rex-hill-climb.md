# Rex hill climb

See [Rex](rex.md) for setup. Scores run from 0 to 3. A question mark means unverified.
The baseline is a6c5a00 on 12 December 2026.

| Feature | End to end | Restart | Legibility | Setup | Remaining checks |
| --- | --- | --- | --- | --- | --- |
| 1 Status out | 3 | 3 | 2 | 3 | Idle report verified on resumed block |
| 2 Status in | 3 | ? | 2 | 3 | Explain the single-cell mark |
| 3 Residents | 3 | 2 | 3 | 3 | Relaunch relay after restart |
| 4 Switchboard | 3 | 2 | 3 | 3 | Watch updates across a server restart |
| 5 Phone | 2 | ? | 3 | 2 | iOS hardware |
| 6 Block mirror | 3 | ? | 2 | 2 | Idle polling and reconnect |
| 7 Resume | 3 | 3 | 3 | 2 | One-time trust decision |
| 8 Tunnels | 2 | 2 | n/a | 2 | Separate physical hosts |
| 9 Droste | 3 | ? | 3 | 2 | Check actual depth and cleanup |
| 10 Cameras | 3 | n/a | 3 | 2 | Two live desks verified, networked room pending |

## Loop log

| Loop | Date | Feature | Check | Before | Change | After | Kept | Commit |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | 2026-12-12 | All | Baseline | See below | None | — | — | a6c5a00 |
| 1 | 2026-12-12 | 7 | Reopen a named primer with its art and bounds after SIGHUP, skip a deleted source with a reason, inspect a restored screen | Both dropped | Save primer references | Two visible in Rex, missing source explained | Yes | 43f83fe |
| 2 | 2026-12-12 | 9, 6, 2 | At depth 3, Rex reports only the real child. Clearing its question must return the desk to idle with its mirror open. Check OSC queries in bash and zsh. | Mirror became a second blocked child, zsh escaped the test reply | Pin target by ID and suppress self feedback, print a plain query reply | One real child at depth 3, clear returns idle in self-mirror test, Rex suite green | Yes | 8203694 |
| 3 | 2026-12-12 | 5, unkernel | Render the same 8×16 desk on independent hosts. Check joins, shading, ASCII and wide glyphs at phone and desktop sizes. | System font varies, 15 px default | Embed atlas font | Chrome 121×36 and 48×30, Rex PNG, exact cell checks | Yes | b1e3c9f |
| 4 | 2026-12-12 | unkernel | Boot Linux, draw a primer and use a real PTY from one offline HTML file under 16 MB. Check zero network requests and repeatable output. | Server, API prompt and 23.96 MB of kernel plus guest | Package the single-CPU kernel, guest and terminal | 13,101,093 bytes, same SHA-256 twice, offline PTY at both sizes | Yes | 2b11885 |
| 5 | 2026-12-12 | unkernel, 5 | Start on an art layout that fits the viewport without pressing a key. Give an agent a way to bake another composition and inspect it. | BOOT obscures the desktop | Choose a centered .ctl layout at launch | Chorus and Duet visible at 120 and 46 columns, custom fallback tested | Yes | 02a2355 |
| 6 | 2026-12-12 | 3, 4 | Start a relay after a question. Board and residents should recover the root status, preserve it on child clear, then forget it on root clear and close. | Empty board on late attach, stale resident status | Read roots after attaching, honor removed IDs, publish closes safely | Fresh and late attach pass on an isolated server | Yes | 0907ea3 |
| 7 | 2026-12-12 | 7, 1 | Restart an isolated trusted Rex server with different server defaults. Verify a new PID, same socket, home, theme and visible primer without BOOT. | Shell-only assignments lost | Persist desk preferences via Rex --env and generate the rule | Full isolated restart passes, including idle OSC | Yes | 138a1fa |
| 8 | 2026-12-12 | 4 | Launch without a private build, see a pre-existing question and its clear, quit cleanly. Read both terminal and Works PNGs. | Missing executable on a clean build | Built-in terminal board and initial snapshot handshake | Both views pass on live Rex | Yes | c4228ff |
| 9 | 2026-12-12 | 8 | Forward a desk to a second local name, check API state and SSE, stop and reconnect, reject a dead endpoint without leaving a forward. | Path collides, startup timeout still announces success | Local alias and bounded readiness probes | Live IPC, API and SSE round trip, reconnect and failure cleanup pass | Yes | e7ffd66 |
| 10 | 2026-12-12 | 10 | Two Rex desks share a named primer, keep its title and world position under independent pans, then move it offscreen and back. | Right coordinates, missing title on second desk | Carry title, colour and ink with new windows | Same world state including ink 0 on both desks | Yes | 0ac3efc |
| 11 | 2026-12-12 | 5 | At 85 columns and away from home, keep the full key labels. At 120 columns still show pan and API. | PAN and LLM split two shortcuts | Measure keys on every screen | 80, 85, 120 columns pass, 85-column capture legible | Yes | 69de6c5 |
| 12 | 2026-12-12 | 3, 4 | One command starts a desk with live Switchboard, a waiting question reaches the residents, and closing the board stops its relay. | Separate relay command | Add --listen to rexdesk | Live question reached Scramble, closing the window stopped forwarding | Yes | 9e1dc1b |

## Resume evidence

An isolated Rex 1.0.1 server with its own HOME, state directory and trust rule resumed a fresh
wwdos PID. The first waking saved a named primer, the second reported the restored window
and the block returned to idle. The server provided the same home and instance on both boots.
Keep per-launch overrides separate from server defaults when testing.

## Regression baseline

On macOS with Rex 1.0.1 and Python 3.12, run the Rex tests, resident input with a unique
`RESIDENT_TEST_NAME`, room and state diff each loop. At a6c5a00 the status query check failed
under zsh. Resident input passed 68 with the About text failure. Room passed 168 with two
skips and seven failures (four chat relay, two reconnect and one menu accelerator).
All 55 state diff checks passed.


## Handover after loop 12

[PR 59](https://github.com/j-greig/wibandwob-dos-tvision/pull/59) is for manual review.
The final run passed 19 Rex tests and 7 subtests, with the same resident, room and state
diff results as the baseline. Both Switchboard renderers ran. Use Python 3.12 with
pytest, Pillow, PyYAML, websockets and the API requirements. From the repository root run

```sh
export WWDOS_BIN="$PWD/build-glitch/app/wwdos"
python3 -m pytest -q tests/rex
RESIDENT_TEST_NAME="hill$$" python3 tests/resident/test_resident_input.py
python3 -m pytest -q tests/room/test_state_diff.py
python3 -m pytest -q tests/room
```

The [offline guest](../unkernel/README.md) packed twice to identical bytes from the same
inputs. The final HTML was 13,105,895 bytes. Chrome offline showed Chorus and Duet, each
with an interactive aarch64 shell. The storage and delivery model for a token remains open.

Next checks in order of risk include a live iOS client, a physically remote tunnel,
and two networked PartyKit visitors. The two-desk test uses the real room delta functions
directly. The listening window and nested terminal processes are not restored by resume.
