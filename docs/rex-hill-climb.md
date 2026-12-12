# Rex hill climb

See [Rex](rex.md) for setup. Scores run from 0 to 3. A question mark means unverified.
The baseline is a6c5a00 on 12 December 2026.

| Feature | End to end | Restart | Legibility | Setup | Remaining checks |
| --- | --- | --- | --- | --- | --- |
| 1 Status out | 3 | 3 | 2 | 3 | Idle report verified on resumed block |
| 2 Status in | 3 | ? | 2 | 3 | Explain the single-cell mark |
| 3 Residents | 2 | ? | 2 | 1 | Start relay and catch up |
| 4 Switchboard | ? | ? | 2 | 0 | Build and live view |
| 5 Phone | 2 | ? | 3 | 2 | iOS hardware |
| 6 Block mirror | 3 | ? | 2 | 2 | Idle polling and reconnect |
| 7 Resume | 3 | 3 | 3 | 1 | Launch settings still reset |
| 8 Tunnels | ? | ? | n/a | 1 | Two hosts |
| 9 Droste | 3 | ? | 3 | 2 | Check actual depth and cleanup |
| 10 Cameras | 3 | n/a | 2 | 2 | Two live visitors |

## Loop log

| Loop | Date | Feature | Check | Before | Change | After | Kept | Commit |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | 2026-12-12 | All | Baseline | See below | None | — | — | a6c5a00 |
| 1 | 2026-12-12 | 7 | Reopen a named primer with its art and bounds after SIGHUP, skip a deleted source with a reason, inspect a restored screen | Both dropped | Save primer references | Two visible in Rex, missing source explained | Yes | 43f83fe |
| 2 | 2026-12-12 | 9, 6, 2 | At depth 3, Rex reports only the real child. Clearing its question must return the desk to idle with its mirror open. Check OSC queries in bash and zsh. | Mirror became a second blocked child, zsh escaped the test reply | Pin target by ID and suppress self feedback, print a plain query reply | One real child at depth 3, clear returns idle in self-mirror test, Rex suite green | Yes | 8203694 |
| 3 | 2026-12-12 | 5, unkernel | Render the same 8×16 desk on independent hosts. Check joins, shading, ASCII and wide glyphs at phone and desktop sizes. | System font varies, 15 px default | Embed atlas font | Chrome 121×36 and 48×30, Rex PNG, exact cell checks | Yes | b1e3c9f |
| 4 | 2026-12-12 | unkernel | Boot Linux, draw a primer and use a real PTY from one offline HTML file under 16 MB. Check zero network requests and repeatable output. | Server, API prompt and 23.96 MB of kernel plus guest | Package the single-CPU kernel, guest and terminal | 13,101,093 bytes, same SHA-256 twice, offline PTY at both sizes | Yes | 2b11885 |
| 5 | 2026-12-12 | unkernel, 5 | Start on an art layout that fits the viewport without pressing a key. Give an agent a way to bake another composition and inspect it. | BOOT obscures the desktop | | | | |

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
