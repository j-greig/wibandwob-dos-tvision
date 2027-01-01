/* wibwob-embed.js: <wibwob-desk>, a WibWob-DOS film or browser desktop as an element of any page.
 * How to use it: docs/embedding.md. In a mind map or canvas: embed/mindmap.md. Example: embed/demo.html.
 *
 *   <script src="embed/wibwob-embed.js" data-engine="film.html" data-max-live="3"></script>
 *   <wibwob-desk stage="polka.stage.txt" label="Polka" autoplay loop muted><pre>the first frame, as text</pre></wibwob-desk>
 *
 * The desk is a built page in an iframe with sandbox="allow-scripts": it has no origin of its own, so it cannot read the
 * host page, its cookies or its storage, and the host cannot reach into it. The two talk only by postMessage. The film page
 * already listens for {wwdos: 'state' | 'run' | 'seek' | 'pause' | 'screen' | 'windows' | 'time'} and answers each once.
 * What it lacks (Esc, mute, a still, the options) is in hook() below, a small script put in front of the page's own when
 * the page's text can be fetched. A page that cannot be fetched is framed by its address and works without those.
 *
 * The <pre> is the poster before the desk starts and its screen as text afterwards, so whatever reads the page's text
 * reads the desk. One manager for the whole page decides which desks run: never more than maxLive at once.
 */
(function () {
  'use strict';
  if (window.WibwobEmbed) return;
  const me = document.currentScript, data = (me && me.dataset) || {};
  const at = (me && me.src) || location.href;
  const TICK = 500, KEEP = 4000, BOOT = 30000;   // ms: the manager's beat, how long an unseen desk is kept, the longest boot
  const GW = 8, GH = 16;                         // a cell is 8 x 16 font pixels in both shells
  const calm = matchMedia('(prefers-reduced-motion: reduce)');
  const desks = new Set(), pages = new Map();
  const wait = ms => new Promise(r => setTimeout(r, ms));

  const Embed = window.WibwobEmbed = {
    engine: data.engine ? new URL(data.engine, document.baseURI).href : new URL('../tfilm/base/film.html', at).href,
    get maxLive() { return maxLive; },
    set maxLive(n) { maxLive = Math.max(0, n | 0); settle(); },
    all: () => [...desks],
    live: () => [...desks].filter(d => d._frame),
    settle,
    // create({stage: 'a.txt', loop: true, scene: {...}, boot: {...}, poster: 'text'}): attributes by name, plus these three
    create(o) {
      const el = document.createElement('wibwob-desk');
      for (const k in o || {}) {
        if (k === 'scene' || k === 'boot') el[k] = o[k];
        else if (k === 'poster') { const p = document.createElement('pre'); p.textContent = o[k]; el.append(p); }
        else if (o[k] !== false && o[k] != null) el.setAttribute(k, o[k] === true ? '' : o[k]);
      }
      return el;
    }
  };
  let maxLive = Math.max(0, parseInt(data.maxLive || '3', 10) || 0);

  function getText(url) {
    if (!pages.has(url)) {
      const p = fetch(url).then(r => { if (!r.ok) throw new Error(url + ': HTTP ' + r.status); return r.text(); });
      p.catch(() => pages.delete(url));          // a failure is not kept: the next start asks again
      pages.set(url, p);
    }
    return pages.get(url);
  }

  // Runs inside the frame, before the page's own scripts. It must not use anything from out here: it travels as text.
  function hook(o) {
    window.wwdosOpts = Object.assign(window.wwdosOpts || {}, o.opts);
    if (o.scene) window.wwdosScene = o.scene;
    const asked = ((o.boot || {}).commands || []).map(() => 0);        // who asked for each command in the queue; 0: the start
    if (!o.scene) Object.assign(window.wwdosOpts, { empty: false, files: {}, commands: [] }, o.boot, { answer: (name, text) => { const n = asked.shift(); if (n) say({ wwdos: 'answer', n, text }); } });
    const say = m => parent.postMessage(m, '*'), focus = HTMLElement.prototype.focus;
    HTMLElement.prototype.focus = function (f) { focus.call(this, f || { preventScroll: true }); };
    addEventListener('keydown', e => { if (e.key === 'Escape') say({ wwdos: 'release' }); }, true);
    // The wheel always belongs to the page around the desk, clicked or not, and so do a film's scroll keys. A desk keeps its keys,
    // which are for typing. Full screen there is no page to scroll, and the desk has them all.
    addEventListener('wheel', e => {
      if (document.fullscreenElement) return;
      e.stopImmediatePropagation(); e.preventDefault();
      const k = e.deltaMode === 1 ? 16 : e.deltaMode === 2 ? innerHeight : 1;
      say({ wwdos: 'scroll', x: e.deltaX * k, y: e.deltaY * k });
    }, { capture: true, passive: false });
    if (o.scene) addEventListener('keydown', e => {
      const by = { ArrowUp: -40, ArrowDown: 40, PageUp: 'up', PageDown: 'down', ' ': e.shiftKey ? 'up' : 'down', Home: 'top', End: 'end' }[e.key];
      if (!by || document.fullscreenElement || e.ctrlKey || e.metaKey || e.altKey) return;
      e.stopImmediatePropagation(); e.preventDefault(); say({ wwdos: 'scroll', by });
    }, true);
    addEventListener('message', e => {
      const d = e.data, M = window.wwdosModule, c = document.getElementById('term');
      if (e.source !== parent || !d) return;
      if (d.wwdos === 'still') { let url = ''; try { url = c.toDataURL(); } catch (x) {} say({ wwdos: 'still', url }); }
      else if (d.wwdos === 'command') { if (M && M.wwdosCommands) { asked.push(d.n); M.wwdosCommands.push([d.name, d.args || {}]); if (M.wwdosWake) M.wwdosWake(); } }
      else if (d.wwdos === 'mute') { if (M && M.wwdosSound) M.wwdosSound(d.on ? '!mute' : '!unmute'); }
      else if (d.wwdos === 'soft') { if (c) c.style.setProperty('image-rendering', d.on ? 'auto' : 'pixelated', 'important'); }
      else if (d.wwdos === 'unlock') ['pointerdown', 'pointerup'].forEach(t => dispatchEvent(new PointerEvent(t)));
      else if (d.wwdos === 'press') {           // the click that entered the desk, where it fell
        const b = c && c.getBoundingClientRect();
        if (b) ['mousedown', 'mouseup'].forEach((t, i) => setTimeout(() => c.dispatchEvent(new MouseEvent(t, { bubbles: true, cancelable: true, clientX: b.x + d.x * b.width, clientY: b.y + d.y * b.height })), i * 40));
      }
      else if (d.wwdos === 'bye') { try { c.getContext('webgl2').getExtension('WEBGL_lose_context').loseContext(); } catch (x) {} }
      else if (!window.wwdosStage) {             // the browser desktop has a screen but no stage
        const T = window.wwdosTerm, rows = [];
        if (d.wwdos === 'time') say({ wwdos: 'time', t: 0, length: 0 });
        else if (d.wwdos === 'screen') {
          for (let y = 0; T && y < T.rows; y++) { const l = T.buffer.active.getLine(y); rows.push(l ? l.translateToString(true) : ''); }
          say({ wwdos: 'screen', rows });
        } else if (d.wwdos === 'windows') say({ wwdos: 'windows', windows: [] });
        else if (/^(state|run|pause)$/.test(d.wwdos))
          say({ wwdos: 'state', t: 0, length: 0, paused: false, sections: [], error: d.wwdos === 'state' ? '' : 'this page has no stage' });
      }
    });
  }

  const CSS = `
    :host { display: block; position: relative; overflow: hidden; background: #000; color: #aaa; contain: content; }
    :host([hidden]) { display: none; }
    div, iframe, button { position: absolute; border: 0; margin: 0; padding: 0; }
    div { inset: 0; overflow: hidden; }
    ::slotted(pre) { position: absolute !important; margin: 0 !important; padding: 0 !important; border: 0 !important; overflow: hidden !important;
      white-space: pre !important; background: none; color: inherit; font-family: Menlo, Consolas, "DejaVu Sans Mono", monospace !important; }
    :host([data-still]) ::slotted(pre) { color: transparent; background-size: 100% 100%; }
    iframe { transform-origin: 0 0; background: #000; }
    button { inset: 0; width: 100%; background: none; color: inherit; cursor: pointer; font: 13px/1 Menlo, Consolas, monospace; }
    button:focus-visible { outline: 2px solid #5ff; outline-offset: -2px; }
    span { position: absolute; right: 0; bottom: 0; padding: 4px 8px; background: #000; color: #fff; }
    :host([data-state=playing]) button:not(:hover):not(:focus-visible) span, button[hidden] { display: none; }`;

  class WibwobDesk extends HTMLElement {
    static get observedAttributes() { return ['src', 'stage', 'cols', 'rows', 'cell', 'fit', 'letterbox', 'label', 'muted']; }

    constructor() {
      super();
      const root = this.attachShadow({ mode: 'open' });
      root.innerHTML = '<style></style><div part="box" role="group"><slot></slot><button part="enter" type="button"><span part="hint"></span></button></div>';
      this._style = root.querySelector('style'); this._box = root.querySelector('div');
      this._btn = root.querySelector('button'); this._hint = root.querySelector('span');
      // Enter or Space (detail 0) does not enter a page without the hook: its Esc never comes out, and Tab would be caught.
      this._btn.addEventListener('click', e => { this._byKey = !e.detail; this.play(); this.enter();
        if (this.hasAttribute('press') && this.entered && e.detail) {
          const b = this._frame.getBoundingClientRect();
          this._send({ wwdos: 'press', x: (e.clientX - b.x) / b.width, y: (e.clientY - b.y) / b.height });
        }
      });
      root.querySelector('slot').addEventListener('slotchange', () => { this._poster(); this._layout(); this._show(); });
      this.boot = null;        // the browser desktop only: {empty, files: {path: text}, commands: [[name, {key: value}], ...]} at its start
      this.scene = null;       // a whole window.wwdosScene ({files, scene, sounds, ...}) in place of a stage text
      this._state = 'poster'; this._frame = null; this._asks = {}; this._calls = new Map(); this._n = 0;
      this._want = false;      // it should run when there is room
      this._asked = 0;         // when a person or a script last asked for it (autoplay alone leaves 0)
      this._hold = false;      // paused by play()/pause(), not by the manager
      this._seen = false; this._seenAt = 0; this._t = 0; this._size = null;
    }

    connectedCallback() {
      this._poster();
      this._want = this._want || this.hasAttribute('autoplay') && !calm.matches;
      desks.add(this); sight.observe(this); sizes.observe(this);
      this._layout(); this._show(); wake();
    }
    // The page's own <pre>, or one made here; a page still being parsed may bring its own a moment later (slotchange).
    _poster() {
      const own = this.querySelector(':scope > pre:not([data-made])');
      if (this._pre && (this._pre === own || !own)) return;
      if (this._pre) this._pre.remove();
      if (own) this._pre = own;
      else { this._pre = document.createElement('pre'); this._pre.dataset.made = ''; this._pre.textContent = this.label; this.append(this._pre); }
      this._pre.setAttribute('role', 'img');     // spoken as its label; the text itself stays in the page for readers of text
    }
    connectedMoveCallback() {}                   // Element.moveBefore keeps a running desk running
    disconnectedCallback() { desks.delete(this); sight.unobserve(this); sizes.unobserve(this); this._unmount(); settle(); }
    attributeChangedCallback(name, was, now) {
      if (was === now || !this._pre) return;
      if (name === 'muted') this._send({ wwdos: 'mute', on: now !== null });
      else if (this._frame && /^(src|stage|cols|rows)$/.test(name)) { this._size = null; this._t = 0; this._unmount(); }
      this._layout(); this._show(); settle();
    }

    get label() { return this.getAttribute('label') || 'WibWob-DOS'; }
    get state() { return this._state; }
    get entered() { return this._btn.hidden; }

    // ---- what a page may ask of a desk ----
    play() {
      this._want = true; this._hold = false; this._asked = performance.now();
      if (this._state === 'ended') this.seek(0);
      if (!this._frame) this._set('poster');
      settle();
    }
    pause() { this._hold = true; settle(); }
    stop() { this._want = false; this._t = 0; this.release(); return this._leave(); }
    seek(t) { this._t = +t || 0; if (this._up) { this._send({ wwdos: 'seek', t: this._t }); this._set(this._paused ? 'paused' : 'playing'); } }
    // One stage command now, as wwdosStage.run: resolves to '' or the reason it cannot run.
    run(line) { return this._up ? this._ask({ wwdos: 'run', line }, 'state').then(s => s ? s.error : 'no answer') : Promise.resolve('the desk is not live'); }
    // One desktop command now (docs/architecture/MAP.md says where they are listed): resolves to its answer. The browser desktop only.
    command(name, args) {
      if (!this._up || !this._hooked) return Promise.reject(new Error('the desk is not live'));
      return new Promise((done, fail) => {
        const n = ++this._n, late = setTimeout(() => { this._calls.delete(n); fail(new Error('no answer')); }, 4000);
        this._calls.set(n, (text, gone) => { clearTimeout(late); if (gone) fail(new Error('the desk went to sleep')); else done(text); });
        this._send({ wwdos: 'command', n, name, args });
      });
    }
    windows() { return this._up ? this._ask({ wwdos: 'windows' }).then(d => d ? d.windows : []) : Promise.resolve([]); }
    // The screen as text: of this moment when live, else the last one seen (or the poster).
    text() { return this._up ? this._read() : Promise.resolve(this._pre.textContent); }

    // ---- the keyboard: a desk has the page's keys only between enter() and Esc ----
    enter() {
      this._entering = !this._up;                // a click on a poster: enter as soon as the desk is up
      if (!this._up || this.entered || this._byKey && !this._hooked) return;
      this._btn.hidden = true;
      this._frame.inert = false;
      this._frame.focus({ preventScroll: true });
      if (!this.hasAttribute('muted')) this._send({ wwdos: 'unlock' });
      this._emit('enter');
    }
    release(keepFocus) {
      this._entering = false;
      if (!this.entered) return;
      if (this._frame) this._frame.inert = true;
      this._btn.hidden = false;
      if (!keepFocus) this._btn.focus({ preventScroll: true });
      this._emit('release');
    }

    // ---- size: whole device pixels per font pixel when fit is crisp ----
    _cells() {
      const n = k => parseInt(this.getAttribute(k), 10) || 0, s = this._size || [120, 44];   // the boot scene's own size
      return [n('cols') || s[0], n('rows') || s[1]];
    }
    _layout() {
      const [c, r] = this._cells(), cell = parseFloat(this.getAttribute('cell'));
      const bg = this.getAttribute('letterbox');
      this._style.textContent = CSS + `:host { aspect-ratio: ${c * GW} / ${r * GH}; ${cell > 0 ? `width: ${c * cell}px;` : ''} }`;
      this._box.style.background = bg || '';
      const W = this.clientWidth, H = this.clientHeight, dpr = devicePixelRatio || 1;
      if (!W || !H) return;
      const full = Math.min(W / (c * GW), H / (r * GH)) * dpr;      // device pixels per font pixel that would fill the box
      const f = this.getAttribute('fit') === 'contain' || full < 1 ? full : Math.floor(full);
      const w = c * GW * f / dpr, h = r * GH * f / dpr;
      const snap = v => Math.round(v * dpr) / dpr, x = snap((W - w) / 2), y = snap((H - h) / 2);
      this._f = f;
      this._fit = Math.max(1, Math.ceil(f - 1e-6));                 // the scale a desk mounted now draws at
      if (this._frame) {
        const s = this._frame.style, d = this._drawn / dpr;
        s.left = x + 'px'; s.top = y + 'px';
        s.width = Math.ceil(c * GW * d - 1e-6) + 'px'; s.height = Math.ceil(r * GH * d - 1e-6) + 'px';
        s.transform = f === this._drawn ? '' : `scale(${f / this._drawn})`;
      }
      const p = this._pre.style, set = (k, v) => p.setProperty(k, v, 'important');
      set('left', x + 'px'); set('top', y + 'px'); set('width', w + 'px'); set('height', h + 'px');
      set('image-rendering', f % 1 ? 'auto' : 'pixelated');
      set('font-size', w / c / chWidth() + 'px'); set('line-height', h / r + 'px');
    }

    // Pixels are smoothed only when they cannot be whole on the glass, a map's zoom included.
    _soften() {
      if (!this._up || !this.clientWidth) return;
      const s = this._f / this._drawn * this.getBoundingClientRect().width / this.clientWidth, near = v => Math.abs(v - Math.round(v)) < 1e-3;
      const on = !near(s) && !near(1 / s);
      if (on !== this._soft) { this._soft = on; this._send({ wwdos: 'soft', on }); }
    }

    // ---- start and stop ----
    async _mount() {
      const frame = this._frame = document.createElement('iframe');
      const src = this.getAttribute('src') ? new URL(this.getAttribute('src'), document.baseURI).href : Embed.engine;
      const mine = () => this._frame === frame;
      this._asks = {}; this._up = false; this._paused = this._soft = null; this._set('loading');
      frame.setAttribute('sandbox', 'allow-scripts');
      frame.setAttribute('allow', 'autoplay; fullscreen');
      frame.title = this.label; frame.inert = true; frame.tabIndex = -1;
      try {
        const scene = await this._scene();
        let page = null;
        try { page = await getText(src); } catch (e) { if (scene || new URL(src).origin === location.origin && location.protocol !== 'file:') throw e; }
        if (!mine()) return;
        const bars = this.getAttribute('bars') !== 'off', baked = page && /wwdosScene\s*=[^\n]*?"scene":\s*"size (\d+) (\d+)/.exec(page.slice(0, page.indexOf('<canvas')));
        const size = scene ? /^\s*size (\d+) (\d+)/m.exec(scene.scene) : baked;
        this._size = size ? [+size[1], +size[2] + (bars ? 2 : 0)] : null;
        const opts = { autostart: 1 };
        if (!bars) opts.bars = 0;
        if (this._t > 0) opts.t = this._t;
        this._drawn = Math.round(devicePixelRatio || 1);            // a page framed by address draws one css pixel a font pixel
        this._layout();
        if (page !== null) {
          this._drawn = this._fit;
          opts.scale = this._drawn / (devicePixelRatio || 1);
          this._layout();
          const js = `<base href="${src.replace(/"/g, '%22')}"><script>(${hook})(${JSON.stringify({ opts, scene, boot: this.boot }).replace(/</g, '\\u003c')})</` + 'script>\n';
          const i = Math.max(0, page.indexOf('<canvas id="term"'));   // after a baked scene, before the page's first script that reads it
          frame.srcdoc = i ? page.slice(0, i) + js + page.slice(i) : page.replace(/(<head>|<meta charset[^>]*>|^)/i, m => m + js);
        } else frame.src = src + (src.includes('?') ? '&' : '?') + new URLSearchParams(opts);
        this._hooked = page !== null;
        this._box.insertBefore(frame, this._btn);
        const end = performance.now() + BOOT;
        // The page answers 'time' as soon as it listens; its screen fills once the app has drawn.
        while (mine() && !this._hears) { this._send({ wwdos: 'time' }); await wait(100); if (performance.now() > end) break; }
        while (mine() && this._hears && !(await this._read()).trim()) { await wait(100); if (performance.now() > end) throw new Error('the desk drew nothing in ' + BOOT / 1000 + ' s'); }
        if (!mine()) return;
        if (!this._hears && this._hooked) throw new Error('the desk did not answer in ' + BOOT / 1000 + ' s');
        this._up = true;
        if (this.hasAttribute('muted')) this._send({ wwdos: 'mute', on: true });
        this._soften();
        this._set('playing');
        this._emit('ready', { bridge: !!this._hears, hooked: this._hooked });
        settle();
        if (this._entering) this.enter();
      } catch (e) {
        if (!mine()) return;
        this._unmount(); this._want = false; this._set('error');
        this._hint.textContent = e.message;
        this._emit('error', { message: e.message });
        settle();
      }
    }
    async _scene() {
      if (this.scene) return this.scene;
      const inline = this.querySelector(':scope > script[type="text/x-wibwob-stage"]'), url = this.getAttribute('stage');
      if (!inline && !url) return null;
      const text = (inline ? inline.textContent : await getText(new URL(url, document.baseURI).href)).replace(/^[ \t]+/gm, '');
      const size = /^size \d+ \d+/m.exec(text), files = { 'stage.txt': text };
      this.querySelectorAll(':scope > script[type="text/x-wibwob-file"]').forEach(s => { files[s.getAttribute('name')] = s.textContent.replace(/^\n/, ''); });
      return { files, scene: (size ? size[0] : 'size 80 25') + '\n' };
    }
    // Leaving on purpose keeps the last picture and the second it stopped at; the slot is free when the frame has gone.
    async _leave() {
      const frame = this._frame;
      if (!frame || this._leaving) return;
      this._leaving = true;
      // The page may ask the desk something first: sleep's detail.waitUntil(promise) holds the frame, 600 ms at most.
      const held = [];
      if (this._up) this._emit('sleep', { waitUntil: p => held.push(p) });
      if (held.length) await Promise.race([Promise.allSettled(held), wait(600)]);
      if (this._up && this._hears) {
        const last = await Promise.race([Promise.all([this._read(), this._hooked ? this._ask({ wwdos: 'still' }) : null]), wait(600)]);
        const url = last && last[1] && last[1].url;
        this.toggleAttribute('data-still', !!url);
        this._pre.style.backgroundImage = url ? `url(${url})` : '';
      }
      this._leaving = false;
      if (this._frame === frame) this._unmount();
      settle();
    }
    _unmount() {
      this.release(true);
      if (this._frame) { this._send({ wwdos: 'bye' }); this._frame.remove(); }
      this._frame = null; this._up = this._hears = this._leaving = false; this._asks = {};
      const calls = [...this._calls.values()];
      this._calls.clear();
      calls.forEach(done => done('', true));                        // nobody will answer now: whoever asked hears it at once
      if (this._state !== 'ended') this._set('poster');
    }

    // ---- messages ----
    _send(m) { if (this._frame && this._frame.contentWindow) this._frame.contentWindow.postMessage(m, '*'); }
    // The page answers every question once and in order, so the first question of a kind owns the first answer of it.
    _ask(m, kind) {
      const q = this._asks[kind || m.wwdos] = this._asks[kind || m.wwdos] || [];
      return new Promise(done => { q.push(done); this._send(m); setTimeout(done, 3000, null); });
    }
    _read() {
      return this._ask({ wwdos: 'screen' }).then(d => {
        const s = d ? d.rows.map(r => r.trimEnd()).join('\n') : '';
        if (s.trim()) this._pre.textContent = s;
        return s;
      });
    }
    _hear(d) {
      if (d.wwdos === 'time') this._hears = true;
      else if (d.wwdos === 'answer') { const done = this._calls.get(d.n); this._calls.delete(d.n); if (done) done(d.text); return; }
      else if (d.wwdos === 'release') this.release();
      else if (d.wwdos === 'scroll') {                              // what the desk was given and the page wants
        const page = innerHeight * .88, far = document.documentElement.scrollHeight;
        if (d.by) scrollBy({ top: { up: -page, down: page, top: -far, end: far }[d.by] || +d.by || 0, behavior: 'instant' });
        else scrollBy({ left: +d.x || 0, top: +d.y || 0, behavior: 'instant' });
        return;
      }
      else if (d.wwdos === 'exit') this.stop();                     // File > Exit hands back to the page
      const q = this._asks[d.wwdos];
      if (q && q.length) q.shift()(d);
    }
    async _poll() {
      if (!this._up || !this._hears || this._leaving || this._paused || (this._asks.state || []).length > 1) return;
      const s = await this._ask({ wwdos: 'state' });
      if (!s || !this._up) return;
      this._emit('state', s);
      if (s.length > 0 && this._state === 'playing') {
        this._t = s.t;
        if (s.t >= s.length - 0.01) {
          if (this.hasAttribute('loop')) this.seek(0); else { this._set('ended'); this._emit('ended', s); }
        }
      }
      this._beat = !this._beat;
      if (this._beat) this._read();                                 // the text alternative follows at half the beat
    }
    _rest(on) {
      if (!this._up || this._paused === on) return;
      this._paused = on;
      this._ask({ wwdos: 'pause', on }, 'state');
      if (this._state !== 'ended') this._set(on ? 'paused' : 'playing');
    }

    _set(s) { this._state = s; this.dataset.state = s; this._show(); }
    _show() {
      const live = this._state === 'playing' || this._state === 'paused';
      this._box.setAttribute('aria-label', this.label);
      if (this._pre) { this._pre.setAttribute('aria-label', 'Screen of ' + this.label + ', as text'); this._pre.style.visibility = this._up ? 'hidden' : ''; }
      this._btn.setAttribute('aria-label', live ? this._hooked ? `Use ${this.label}. Escape leaves it.` : `${this.label}, for the mouse only` : `Play ${this.label}`);
      if (this._state !== 'error') this._hint.textContent = live ? 'click to use, ' + (this._hooked ? 'Esc' : 'click outside') + ' to leave' : this._state === 'loading' ? 'loading' : '\u25b6 ' + this.label;
    }
    _emit(name, detail) { this.dispatchEvent(new CustomEvent(name, { detail })); }
  }

  let ch = 0;
  function chWidth() {   // a character's width in the poster's font, as a part of its size
    if (!ch) { const g = document.createElement('canvas').getContext('2d'); g.font = '100px Menlo, Consolas, "DejaVu Sans Mono", monospace'; ch = g.measureText('M').width / 100 || 0.6; }
    return ch;
  }

  // ---- the manager: which desks run ----
  const sight = new IntersectionObserver(es => { es.forEach(e => { e.target._seen = e.isIntersecting; e.target._seenAt = performance.now(); }); settle(); });
  const sizes = new ResizeObserver(es => { es.forEach(e => e.target._layout()); settle(); });
  // The size a cell has on the glass, a map's zoom included: getBoundingClientRect counts CSS transforms.
  const glassCell = d => d.getBoundingClientRect().width / d._cells()[0];
  function place(d) {
    const b = d.getBoundingClientRect();
    return [+d.entered, +(d._state !== 'ended'), d._asked, +!!d._frame, -Math.hypot(b.x + b.width / 2 - innerWidth / 2, b.y + b.height / 2 - innerHeight / 2)];
  }
  function settle() {
    if (document.readyState === 'loading') return;                  // a desk's children may not be parsed yet
    const now = performance.now(), rank = new Map([...desks].map(d => [d, place(d)]));
    const first = (a, b) => { const x = rank.get(a), y = rank.get(b), i = x.findIndex((v, k) => v !== y[k]); return i < 0 ? 0 : y[i] - x[i]; };
    const run = [...desks].filter(d => d._want && !document.hidden && (d.entered || d.hasAttribute('keep') || d._seen && glassCell(d) >= (parseFloat(d.getAttribute('min-cell')) || 0)))
      .filter(d => d._frame || d._state !== 'ended').sort(first).slice(0, maxLive);
    const live = Embed.live(), idle = live.filter(d => !run.includes(d)).sort(first).reverse();
    run.forEach(d => d._rest(d._hold));
    idle.forEach(d => d._rest(true));
    // An idle desk goes when its place is needed, or when nobody has seen it for a while; a hidden tab only pauses.
    let over = live.length + run.filter(d => !d._frame).length - maxLive;
    idle.forEach(d => { if (over-- > 0 || !d._want || !document.hidden && now - d._seenAt > KEEP && !d._seen && !d.hasAttribute('keep')) d._leave(); });
    let room = maxLive - live.length;
    run.forEach(d => { if (!d._frame && room-- > 0) d._mount(); });
  }

  let timer = 0;
  function wake() { if (!timer) timer = setInterval(tick, TICK); }
  function tick() {
    if (!desks.size) { clearInterval(timer); timer = 0; return; }
    settle();
    desks.forEach(d => { d._soften(); d._poll(); });
  }
  document.addEventListener('visibilitychange', settle);
  addEventListener('message', e => { if (e.data && typeof e.data === 'object' && e.data.wwdos && e.source) desks.forEach(d => { if (d._frame && d._frame.contentWindow === e.source) d._hear(e.data); }); });
  // The host page has the focus again (a click beside the desk): the desk gives up the keys without taking them back.
  addEventListener('focus', () => setTimeout(() => desks.forEach(d => { if (d.entered && d.shadowRoot.activeElement !== d._frame) d.release(true); })));

  customElements.define('wibwob-desk', WibwobDesk);
})();
