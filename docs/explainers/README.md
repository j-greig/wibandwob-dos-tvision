# Explainer pages

One HTML page per WibWob-DOS subject, for a stranger with five minutes: what it is, how it works, results,
and pictures of the real desk. Pages are built with the heartbeat repo's onepager skill
(`~/Repos/wibandwob-heartbeat/.claude/skills/onepager/`), so they share its look, its file window (a click on
a file name opens the file on the page) and its writing rules.

| folder | what |
|---|---|
| `nano/` | the floppy-sized model that turns a request into a desk program |
| `_template/` | the start of a new page: `page.md` and `shots.json` |
| `blocks/` | sections every page can include: `wibwob-dos.md` (what WibWob-DOS is), `desk-pictures.md` (how the pictures are made), `two-models.md` (the nano models) |

## Make a new one

```
cd ~/Repos/wibandwob-dos-tvision
cp -r docs/explainers/_template docs/explainers/NAME
# write page.md (replace every WRITE: line) and the requests in shots.json
tools/explainer/build.sh NAME --shoot
```

`build.sh` does three things, each also runnable alone:

| step | command | makes |
|---|---|---|
| desk pictures | `node tools/explainer/shoot.js docs/explainers/NAME/shots.json` | `<id>-m<k>.png`, `shots.out.json`, `examples.md` |
| the page | `uv run ~/Repos/wibandwob-heartbeat/.claude/skills/onepager/scripts/build.py . --page docs/explainers/NAME/page.md` | `index.html` (pictures beside it) |
| one file | `python3 tools/explainer/inline.py docs/explainers/NAME/index.html` | `index.single.html`, pictures inside, to send or publish |

Leave out `--shoot` to rebuild the page without new pictures. After editing only the `note` lines in
`shots.json`, `node tools/explainer/shoot.js docs/explainers/NAME/shots.json --fragment` rewrites
`examples.md` without the browser.

## Parts you can reuse

- **A section from `blocks/`:** `{{include ../blocks/FILE.md}}` under your own `## Heading`. The block's own
  first heading is dropped. Add a block when two pages would say the same thing; keep each one true for any
  page.
- **Desk pictures from requests:** each shot in `shots.json` is a request typed into the nano desk page
  (`dist-web/nano-desk.html`, built by `tools/local_agent/nano/web/build_demo.py`). `setup` requests run first
  and are not shown, to start from a desk that already has windows. `models` picks the page's model menu
  entries; when every model writes the same program, the example shows one picture.
- **The examples section:** `{{include examples.md}}` draws each request, its program one statement per line,
  the picture and the note.

## Rules

- The onepager skill's writing rules hold: plain words, how it works rather than how it was made, every
  command runs.
- Pictures come from `shoot.js`, never by hand, so a rebuild refreshes them. Check them by eye after a run:
  the opening desk has four art windows, and animated windows (life, cube, orbit) differ from run to run.
- `shoot.js` needs Playwright: `require('playwright')`, or `NODE_PATH=$(npm root -g)` where it is installed
  globally.
