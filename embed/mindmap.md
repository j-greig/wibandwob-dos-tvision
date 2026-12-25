# A desk as a node

How a film or a desk becomes a node in a mind map or canvas. `mindmap.html` is the whole thing working: thirty nodes, wheel to
zoom, drag to pan, at most four running. The element itself is documented in `docs/embedding.md`.

```js
const node = WibwobEmbed.create({
  stage: 'hello.stage.txt', label: 'Hello, a film', poster: savedText,
  cols: 80, rows: 32, cell: 8,          // 640 x 512 on the map at zoom 1
  'min-cell': 3,                        // a still when a cell is under 3 px wide on the glass
  autoplay: true, loop: true, muted: true
});
node.style.cssText = 'position:absolute; left:800px; top:160px';
world.append(node);
```

**Size.** Store the node as `cols`, `rows` and a place; the map multiplies by 8 x 16. Put nodes on that grid and their
edges meet cells. The picture is crisp at zoom 1, 2 and 3; in between it is smoothed, so snap the zoom when it comes to rest.

**Far and near.** From afar a node is its poster: the `<pre>`, plain text, no frame and no wasm. Near enough for
`min-cell` it runs. The script measures the size on the glass, CSS transforms included, twice a second; call
`WibwobEmbed.settle()` when a zoom ends to have it now. A node that has run keeps its last picture in colour.

**The budget.** `data-max-live` on the script tag, or `WibwobEmbed.maxLive`, is for the whole page, not per node. The node
being used always keeps its place; next the last one asked for with a click or `play()`, then those already running,
then the nearest to the middle. The others hold still. `maxLive = 0` stills the whole map, for a print or a tour.

**Out of view.** It pauses at once and is let go after 4 seconds, with its time kept. A pane that clips its nodes counts.

**The map's own hands.** Nothing in a node takes the wheel or a key until it is entered. A drag that starts on a node must not
end as a click on it: see the capturing `click` listener in the example. Moving a node to another parent with `append`
reloads its frame, as with any iframe; `parent.moveBefore(node, null)` does not, where the browser has it.

**Desks that talk along the edges.** `gap-map.html` is a map whose nodes send each other things, one cell at a time along the lines, asleep or
awake: `docs/embedding.md` § Desks that send each other things. A map of your own is a JSON file (`gap-map.html?map=FILE.json`).

**What a sleeping desk forgets.** A film resumes; a browser desktop starts afresh from its `boot`. Listen for `sleep` and call
`e.detail.waitUntil(node.command(...))` to read what you want to keep, and put it back on `ready`.

**For agents.** The desk is text. Three ways, all the same characters:

- in the page: `node.querySelector('pre').textContent`, about a second old, there even for a node that never ran;
- now: `await node.text()`, and `await node.windows()` for names, places and titles;
- the whole map: `mapText()` in the example gives `## label (state)` and the screen of every node.

An agent that is allowed to can also act on a film: `await node.run('say pair |hello for 3')` answers `''` or why
not. That is a stage command on a drawing of a desk in the visitor's own browser. It reaches no real desktop.

If the map is kept on a server, save `text()` with the node: then the map's file says what the node shows, and an agent reading
the file needs no browser.
