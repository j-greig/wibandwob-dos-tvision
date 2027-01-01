# Embedding a desk or a film

`embed/wibwob-embed.js` (one file, no build step, 9 KB gzipped) gives a page the element `<wibwob-desk>`: a terminal
film or the browser desktop, in a sandboxed frame, that loads when it is seen or asked for and never takes the page's
keys or wheel until the visitor clicks. Examples: `embed/demo.html`, `embed/mindmap.html`. Serve them over http
(`python3 -m http.server` in the repository, then `/embed/demo.html`). For maps and canvases read `embed/mindmap.md`.

## Copy and paste

Put `wibwob-embed.js` and a built film page (`tfilm/base/film.html`) on your site.

```html
<script src="wibwob-embed.js" data-engine="film.html" data-max-live="3"></script>

<!-- A film from a stage text: starts in view, loops, silent -->
<wibwob-desk stage="hello.stage.txt" label="Hello, a film" cols="80" rows="32" cell="8" autoplay loop muted></wibwob-desk>

<!-- A finished film page, waiting for a click behind its first frame -->
<wibwob-desk src="films/polka.html" label="Polka" cols="80" rows="32" cell="8"><pre>
  ...the first frame, as text...
</pre></wibwob-desk>

<!-- A stage written in the page -->
<wibwob-desk label="One window" cols="80" rows="27">
  <script type="text/x-wibwob-stage">
    size 80 25
    @0 open a 10 5 0 0 cyan /boot/note.txt|a note
    @5 end
  </script>
  <script type="text/x-wibwob-file" name="note.txt">hello from the page</script>
</wibwob-desk>
```

Get a poster by running the film once and saving `await desk.text()`. The stage grammar is the comment in
`app/stage/stage.h`; five drawings are built in as `/boot/*.txt` (`app/film/boot/`).

## Attributes

| attribute | what | default |
|---|---|---|
| `src` | a built page: a film page, or the browser desktop (`dist-web/wwdos-webgl.html`) | the script's `data-engine`, else `../tfilm/base/film.html` beside the script |
| `stage` | address of a stage text to play on that page | none: the page as it is |
| `label` | its name: spoken, and shown on the start button | `WibWob-DOS` |
| `cols`, `rows` | the screen in cells, menu bar and status line included | the film's `size` plus 2 rows, else 120 x 44 |
| `cell` | width of a cell in CSS pixels; sets the element's width. 8 or 16 is crisp | the width your CSS gives |
| `fit` | `crisp`: whole device pixels, the rest is letterbox; `contain`: fill the box | `crisp` |
| `letterbox` | colour round the screen | black |
| `bars` | `off` hides the menu bar and status line | on |
| `press` | present: the click that enters a running desk also presses what is under it; without it that click only enters | off |
| `keep` | present: the desk runs while it is out of sight, for a page that sends it commands | off |
| `autoplay` | start when in view | wait for a click, Enter or Space |
| `loop` | from the end, start over | hold the last frame |
| `muted` | no sound | sound from the first click |
| `min-cell` | do not run while a cell is narrower than this on the glass, in CSS pixels, zoom included | 0 |

A `<pre>` child is the poster. A child `script` of type `text/x-wibwob-stage` is the stage;
`text/x-wibwob-file` with a `name` is a drawing at `/boot/NAME`. For clips and synthesised effects set the property
`scene` to a whole `window.wwdosScene` object before the desk starts.

## Methods and events

`play()`, `pause()`, `stop()` (back to the poster), `seek(seconds)`, `enter()`, `release()`, and, as promises,
`command(name, args)` (one desktop command, the browser desktop only: its answer; refused when the desk is not live, and at once when it goes),
`text()` (the screen, one line a row), `windows()` (the stage's windows), `run(line)` (one stage command now; `''` or why
not). Read `state` (`poster`, `loading`, `playing`, `paused`, `ended`, `error`; also in `data-state` for CSS) and
`entered`. Style `::part(box)`, `::part(enter)`, `::part(hint)`.

Before it starts, the browser desktop takes a property `boot`: `{empty, files: {path: text}, commands: [[name, {key: value}], ...]}`.

`WibwobEmbed` has `create({stage, label, poster, scene, boot, ...attributes})`, `all()`, `live()`, `maxLive` (set it at any
time), `engine` and `settle()` (look again now rather than at the next half second).

| event | when | `detail` |
|---|---|---|
| `ready` | the screen has drawn, at every start | `bridge`: it answers messages; `hooked`: Esc, mute and stills work |
| `state` | twice a second while it plays | `t`, `length`, `bar`, `bars`, `paused`, `sections`, `error` |
| `ended` | the clock reached the end and `loop` is off | as `state` |
| `sleep` | the frame is about to go, to make room or unseen | `waitUntil(promise)`: holds it for a last `command()`, 600 ms at most |
| `enter`, `release` | the desk took or gave back the keys | |
| `error` | it could not start | `message` |

They do not bubble. The page exposes no event per frame, so there is none here; ask `text()` when you need the screen.

## Size

- A cell is 8 x 16 font pixels. 80 x 32 cells are 640 x 512 at `cell="8"`. The height follows the width.
- Give `cols` and `rows`. Without them the size is known only once the film loads, and the page shifts.
- `max-width: 100%` keeps it inside a phone. Below one device pixel per font pixel no scale is whole, so it is smoothed.
- `crisp` in a wide fluid column leaves a wide letterbox (80 columns in 1000 px: 640 px used). Set `cell`, or `fit="contain"`.
- A film laid out for fewer than 60 x 20 cells starts about a second later: the page waits for a bigger window first.

## Keys, sight and sound

- Until it is entered the frame is `inert`: the page keeps its Tab order, its keys and its wheel. A click (or Enter or
  Space on the button) enters; Esc, or a click beside it, leaves. Esc also reaches the desk, so it closes a menu on the way.
- The page keeps its scroll, also after a click: the wheel and a finger over a desk move the page, and so do the arrow, page,
  space, Home and End keys over a film. A browser desktop keeps its keys, for typing. Full screen is the exception.
- The screen lives in the page as the `<pre>`, refreshed about once a second. It has `role="img"` and a label, so a screen
  reader says its name instead of a thousand box characters; anything that reads text gets the text.
- Write a `label` that says what happens in the film.
- With reduced motion set, `autoplay` waits for a click.
- No sound before the visitor clicks into the desk; the click that starts it is enough. `muted` also silences that.

## Cost

`film.html` is 1.08 MB, 309 KB gzipped, fetched once per page however many desks use it, and not before the first
one starts. One desk is a frame, a wasm instance and a WebGL context. In headless Chromium with software drawing, on a
busy 4-core container, each live 80 x 32 film added 15 to 40 MB, and the host page drew 61 frames a second with 3 live, 59
with 6 and 43 with 12. Keep `data-max-live` at 3 or 4, 1 or 2 for phones. When there are more, the entered desk stays, then the last
one asked for, then those already running, then the nearest to the middle of the window. Out of view a desk pauses, and
after 4 seconds it goes: its picture, text and time stay and it resumes there. A desk with no stage starts afresh.

The browser desktop, each 80 x 25 cells, all in view at `cell="4"`, `maxLive` raised to match; headless Chromium, software drawing
(swiftshader, no GPU), a 4-core container with nothing else running, 25 December 2026. Memory is the whole browser's (Pss); 178 MB with no desk.
Busy: a drum machine playing, and rain, on every desk. Not measured on a phone or with a GPU.

| desks | all up after | still: frames a second, memory | busy: frames a second, longest frame, memory | a command's answer, still and busy |
|---|---|---|---|---|
| 4 | 1.9 s | 61, 397 MB | 60, 28 ms, 410 MB | 21, 28 ms |
| 8 | 3.3 s | 61, 520 MB | 44, 81 ms, 548 MB | 20, 81 ms |
| 12 | 4.5 s | 61, 645 MB | 16, 100 ms, 688 MB | 18, 133 ms |

So a page can hold 12 quiet desks, or 4 to 6 busy ones. An unseen desk that is only paused still runs: a stage pauses, the desktop does not.

`kernel/pages/film-host.js` is the other way to put many films on a page: it shares one compiled engine between
players from a split build, and needs that build and its `.film.json` files. This script needs one built page.

## Desks that send each other things: `embed/gap-map.html`

Six browser desks, a film and a note on a map; three run at a time (`?live=N`). What crosses, and the ledger, are in
`docs/crossings.md`; `embed/gap/map.js` adds the map. `?map=FILE.json` shows another one, in the form of `embed/gap/example/map.json`: nodes
with a place in cells of 8 x 16, and `lines: [one, other, side]`.

- **Only along lines.** Each desk is told only of the desks its lines reach, those that leave by its left side first. So it cannot send to any
  other, and "left" and "right" on the desk are the sides the lines leave by. A dotted line leads to a node with no door and carries nothing.
  A thing takes 9 s along a line, long or short, one cell at a time.
- **Asleep.** A desk that made room keeps its last picture; under it stands what lies there and what waits outside. When something sets out
  for it, it is woken, and is up in 2 to 4 s. If it cannot run (out of view, too small, another desk has the turn) the thing waits at the
  end of the line, and its patience starts only when the desk is up. Then the ledger gives the desk its things back, and its door is as you left it.
- **The turn.** Wib's and Wob's desks stay; the third place goes to whoever has something coming, for 10 to 40 s, or to the desk you clicked.
- **Old things.** A desk keeps six; the oldest goes on along the lines to Niff's garden and is dug in there, so the map never fills up.
- **Hands.** Drag or one finger moves, wheel or two fingers zoom, arrows, `+`, `-`, `0`, Tab and Enter do the same. Below the map: from
  which desk, to which, and what. With reduced motion things do not walk, and nobody sends by rule (`?lives=1` lets them).
- `mapText()` is the whole map as text. Tests: `node tests/gap/map.mjs`, `node tests/gap/page.mjs`.

## Two desks in portrait: `embed/portrait.html`

Two desks of 80 x 25 above each other, for a phone; beside a list on a wide screen. A sentence goes to the desk's own model (`docs/ask.md`) and the page
shows the program it wrote. Eight buttons show ask, apps, sending, find, tapes, the night shift, the house and the voices. The page speaks the lines itself (`docs/voices.md`). A sentence the model is less than
60% sure of is done only when it is sent a second time. To add a button, add an entry to `SCENES`.
The ninth button, Auto, lets the desks go on by themselves, and they begin after 20 seconds with nobody touching the page. `embed/attract.js` makes the next
sentence from what is on that desk, what the other desk has and did, and how full the newest Ethereum block is (the clock when no node answers); nothing is
random. The model is asked for its program first, and a sentence it is unsure of, or gets wrong, is passed over. A new kind of sentence is one `add(...)` there,
with the program it must give.
`node embed/one-file.mjs OUT.html` makes it one file of 4 MB that opens without a server; `--voice FILE` puts the small voice in, and such a file is never committed.

## Limits by origin

The frame has `sandbox="allow-scripts"`: no origin, no cookies, no storage, and neither side can reach into the other.
Everything goes by `postMessage`.

- **The page can be fetched** (same site, or CORS allows it): its text is loaded as `srcdoc` with a small script in
  front. All of the above works. `srcdoc` inherits your Content-Security-Policy, which must allow inline scripts and
  `'wasm-unsafe-eval'`, plus `data:` images for the stills.
- **It cannot**: it is framed by its address. `run`, `text`, `windows`, `seek`, `pause` and the events still work. There is no Esc
  (a click beside it leaves), no `muted`, no picture kept, and `stage` is refused. The keyboard cannot enter it, or it would be caught.
- A page that never answers (no stage and no fetch) is `ready` after 30 seconds with `bridge: false`: it plays, no more.

## Proposal: what the film page could say itself

The film page already has a `message` listener: `state`, `run`, `seek`, `jump`, `quantise`, `pause`, `time`, `windows` and
`screen`, from any origin, each answered once. What the script now adds by `srcdoc` could be these 12 lines
in `kernel/pages/shell-film.html`, next to that listener. Then a film on another site is a full citizen. Not done
here: it changes the built page, which is compared byte for byte with the on-chain copy.

```js
if (window.parent !== window) {
  var tell = function (kind, more) { window.parent.postMessage(Object.assign({ wwdos: kind }, more), '*'); }, over = false;
  window.addEventListener('keydown', function (e) { if (e.key === 'Escape') tell('release'); }, true);
  window.addEventListener('message', function (e) {
    if (e.source !== window.parent || !e.data) return;
    if (e.data.wwdos === 'mute') pageCommand(e.data.on ? 'mute' : 'unmute');
    if (e.data.wwdos === 'still') tell('still', { url: canvas.toDataURL() });
  });
  var up = setInterval(function () { if (last) { clearInterval(up); tell('ready', { cols: cols, rows: rows }); } }, 50);
  setInterval(function () { var S = window.wwdosStage, end = S.length() > 0 && S.time() >= S.length();
    if (end && !over) tell('ended'); over = end; }, 125);
}
```

The page calls `canvas.focus()` at load; a guard there (`if (window.parent === window)`) would let a plain iframe
leave the host's focus alone.

## Sketch: a live desk in a page

A real desktop, with its residents, is a program with a control socket. That socket can type, open terminals and read
files, so no page may reach it, not even through a proxy that filters commands. A page would get a picture of the desk:

1. A small relay beside the desk, the only thing that opens the socket. It sends out frames (cells and colours) and takes
   nothing in, over `wss`, on a separate origin that serves nothing else. Frames are redrawn from the screen by rule:
   terminals, editors and chats are blank unless the owner marks a window public.
2. A viewer page on that origin draws the frames and answers `state` and `screen`. `<wibwob-desk src>` frames it as it
   frames any other page, so the host sees text and pixels, never an address, a token or a command.
3. Input, if ever, is a second and separate door: a short list of acts (point, wave, leave a note), typed by the relay as a
   visitor with that standing, limited by rate, off by default, with a switch on the desk. No `run`, no keys, no free text to
   a resident without the owner's rules for visitors. A ticket is short-lived, for one desk, and is given by the relay's origin
   to the viewer, not to the host page.
