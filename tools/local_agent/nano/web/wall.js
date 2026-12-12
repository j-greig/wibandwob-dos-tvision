// The cabinet wall: one real cabinet per block for the last hour, day or month, newest top left, in a scrolling grid.
// Each tile starts as the block's shelf lattice from its header alone (NanoCabinet.layout seeded from the block hash,
// one canvas pixel per sheet cell, Auto monitor colours from gas fullness, wire brightness from the base fee change).
// When a tile comes near the view its full block is fetched (block + receipts, NanoLive.byNumber, two at a time) and
// opts.sheet(block) turns it into the still ASCII sheet that replaces the lattice. Walls never animate or speak.
// NanoWall(host, opts) builds the view; wall.open('hour'|'day'|'month') fetches headers and fills the wall.
(function (root) {
  'use strict';
  var VIEWS = {
    hour: { n: 300, step: 1, say: 'every block' },
    day: { n: 288, step: 25, say: 'one block every 5 minutes (every 25th)' },
    month: { n: 288, step: 750, say: 'one block every 2.5 hours (every 750th)' }
  };
  var CHUNK = 16, LANES = 2, TRIES = 6;   // blocks per JSON-RPC batch, batches in flight, attempts per batch
  var calm = 0;                // time before which no batch is sent (set when the node answers 429)
  var mem = {};                // block number -> header facts

  function loadStore() { try { var s = JSON.parse(sessionStorage.getItem('cabinet.wall') || '{}'); Object.keys(s).forEach(function (k) { mem[k] = s[k]; }); } catch (e) {} }
  var saveTimer = null;
  function saveStore() {
    clearTimeout(saveTimer);
    saveTimer = setTimeout(function () {
      try { var ks = Object.keys(mem).sort(function (a, b) { return b - a; }).slice(0, 2000), o = {}; ks.forEach(function (k) { o[k] = mem[k]; }); sessionStorage.setItem('cabinet.wall', JSON.stringify(o)); } catch (e) {}
    }, 500);
  }
  loadStore();

  // the wire cells of one block's lattice: 0 none, 1 back wire, 2 front wire (z-order as in the big sheet's cube())
  var maps = {};
  function cellMap(hash) {
    if (maps[hash]) return maps[hash];
    var C = root.NanoCabinet, G = C.GEO, W = C.W, H = C.H, m = new Uint8Array(W * H), z = new Float32Array(W * H).fill(-1);
    function put(x, y, v, zz) { if (x < 0 || y < 0 || x >= W || y >= H || zz < z[y * W + x]) return; m[y * W + x] = v; z[y * W + x] = zz; }
    C.layout(C.rng(hash)).boxes.forEach(function (bx) {
      var c = bx[0], l = bx[1], w = bx[2], h = bx[3];
      var x0 = G.OX + c * G.PW, x1 = G.OX + (c + w) * G.PW, yb = G.BASE - l * G.PH, yt = G.BASE - (l + h) * G.PH, x, y, k, D = G.DX;
      var zb = 1 + l * 0.01 + c * 0.001, zf = 9 + l * 0.01 + c * 0.001;
      for (x = x0; x <= x1; x++) { put(x + D, yb - D, 1, zb); put(x + D, yt - D, 1, zb); put(x, yb, 2, zf); put(x, yt, 2, zf); }
      for (y = yt; y <= yb; y++) { put(x0 + D, y - D, 1, zb); put(x1 + D, y - D, 1, zb); put(x0, y, 2, zf); put(x1, y, 2, zf); }
      [x0, x1].forEach(function (cx) { [yt, yb].forEach(function (cy) { for (k = 1; k <= D; k++) put(cx + k, cy - k, 1, zb); put(cx, cy, 2, zf); }); });
    });
    return (maps[hash] = m);
  }

  // monitor colours, read from the page's .mon-* classes so the wall and the big sheet share one palette
  var pal = {};
  function palette(mon) {
    if (pal[mon]) return pal[mon];
    var el = document.createElement('i'); el.className = 'mon-' + mon; el.style.display = 'none'; document.body.appendChild(el);
    var cs = getComputedStyle(el), rgb = function (v) { var s = cs.getPropertyValue(v).trim().replace('#', ''); if (s.length === 3) s = s.replace(/./g, '$&$&'); var n = parseInt(s, 16) || 0; return [n >> 16 & 255, n >> 8 & 255, n & 255]; };
    pal[mon] = { desk: rgb('--desk'), l: [rgb('--l0'), rgb('--l1'), rgb('--l2'), rgb('--l3')] };
    el.remove(); return pal[mon];
  }
  function inks(f) {   // [desk, back wire, front wire] for a header's fullness and fee change, as the big sheet's f0-f2 + fee-up/dn
    var p = palette(root.NanoCabinet.autoMonitor({ full: f.full })), s = f.full < 0.5 ? 0 : f.full < 0.85 ? 1 : 2;
    var fee = feeOf(f), d = fee > 0.0005 ? 1 : fee < -0.0005 ? -1 : 0, cl = function (i) { return Math.max(0, Math.min(3, i)); };
    return [p.desk, p.l[cl(s + d)], p.l[cl(s + 1 + d)]];
  }
  var full = {};               // block number -> the block in full (NanoLive.byNumber), kept for the page's life
  var sheets = {};             // block number -> { html, cls } of its still sheet
  var FULL_LANES = 2;          // full blocks in flight at once
  var COLS = ['auto', 1, 2, 3, 4, 6, 8];
  function autoCols(w) { return w >= 2200 ? 6 : w >= 1700 ? 4 : w >= 1100 ? 3 : w >= 640 ? 2 : 1; }

  function Wall(host, opts) {
    this.host = host; this.opts = opts || {};
    host.innerHTML = '<div class="wcap"><button type="button" class="b wcols"></button> <span class="wtxt" aria-live="polite"></span></div>' +
      '<div class="wbox"><div class="wgrid" role="list" aria-label="cabinets, newest first; arrow keys move, Enter opens a block"></div></div>';
    this.cap = host.querySelector('.wtxt'); this.box = host.querySelector('.wbox'); this.grid = host.querySelector('.wgrid');
    this.colBtn = host.querySelector('.wcols');
    this.view = null; this.ns = []; this.tiles = {}; this.tileKey = ''; this.vis = {}; this.queue = []; this.inflight = 0; this.gen = 0; this.fetchMs = 0;
    try { this.colPick = localStorage.getItem('cabinet.wallcols') || 'auto'; } catch (e) { this.colPick = 'auto'; }
    var self = this;
    this.colBtn.onclick = function () {
      var i = COLS.map(String).indexOf(String(self.colPick)); self.colPick = String(COLS[(i + 1) % COLS.length]);
      try { localStorage.setItem('cabinet.wallcols', self.colPick); } catch (e) {}
      self.fit();
    };
    var raf = 0; new ResizeObserver(function () { cancelAnimationFrame(raf); raf = requestAnimationFrame(function () { if (self.view) self.fit(); }); }).observe(this.box);
    this.io = new IntersectionObserver(function (es) {
      es.forEach(function (e) { var n = +e.target.dataset.n; if (e.isIntersecting) { self.vis[n] = 1; self.want(n); } else delete self.vis[n]; });
      self.pump();
    }, { root: this.box, rootMargin: '600px 0px' });
    this.grid.addEventListener('click', function (e) { var t = e.target.closest('.wt'); if (t) self.pick(+t.dataset.n); });
    this.grid.addEventListener('keydown', function (e) {
      var t = e.target.closest('.wt'); if (!t) return;
      var list = self.order(), i = list.indexOf(+t.dataset.n), mv = { ArrowLeft: -1, ArrowRight: 1, ArrowUp: -self.cols, ArrowDown: self.cols }[e.key];
      if (mv) { e.preventDefault(); var j = Math.max(0, Math.min(list.length - 1, i + mv)); self.tiles[list[j]].focus(); }
      else if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); self.pick(+t.dataset.n); }
    });
  }
  Wall.prototype.order = function () { return this.ns.slice().reverse(); };   // newest first
  Wall.prototype.open = function (view) {
    var V = VIEWS[view], self = this, gen = ++this.gen;
    this.view = view; this.done = false; this.ns = [];
    if (!root.NanoLive || !root.NanoLive.batch) return this.fail();
    this.cap.textContent = 'finding the newest block…';
    var t0 = performance.now();
    return root.NanoLive.rpc('eth_blockNumber', []).then(function (h) {
      if (gen !== self.gen) return;
      if (!h) throw new Error('no head');
      var head = parseInt(h, 16), top = Math.floor(head / V.step) * V.step;   // whole steps, so a later visit hits the cache
      for (var i = V.n - 1; i >= 0; i--) self.ns.push(top - i * V.step);
      self.fit();
      var want = self.ns.slice().reverse().filter(function (n) { return !mem[n]; }), q = [];   // newest first
      for (i = 0; i < want.length; i += CHUNK) q.push(want.slice(i, i + CHUNK));
      self.caption(V);
      function lane() {
        if (gen !== self.gen || !q.length) return Promise.resolve();
        return self.fetchChunk(q.shift(), 0).then(function () { if (gen === self.gen) { self.caption(V); self.paint(); } return lane(); });
      }
      var lanes = []; for (i = 0; i < LANES; i++) lanes.push(lane());
      return Promise.all(lanes).then(function () { if (gen !== self.gen) return; self.fetchMs = Math.round(performance.now() - t0); self.done = true; saveStore(); self.caption(V); });
    }).catch(function () { if (gen === self.gen) self.fail(); });
  };
  // headers in one batch; the fee change against the parent comes from one eth_feeHistory per block, except where
  // the parent is on the wall too (Hour) and its header gives the parent's base fee
  Wall.prototype.fetchChunk = function (ns, tries) {
    var self = this, step = VIEWS[this.view] ? VIEWS[this.view].step : 1, calls = [], fh = [];
    ns.forEach(function (n) { calls.push(['eth_getBlockByNumber', ['0x' + n.toString(16), false]]); });
    if (step > 1) ns.forEach(function (n) { fh.push(calls.length); calls.push(['eth_feeHistory', ['0x1', '0x' + (n - 1).toString(16), []]]); });
    var wait = Math.max(0, calm - Date.now());
    return new Promise(function (ok) { setTimeout(ok, wait); }).then(function () { return root.NanoLive.batch(calls); }).then(function (r) {
      ns.forEach(function (n, i) {
        var b = r[i]; if (!b) return;
        var base = parseInt(b.baseFeePerGas || '0x0', 16), f = step > 1 ? r[fh[i]] : null, bf = f && f.baseFeePerGas ? f.baseFeePerGas.map(function (x) { return parseInt(x, 16); }) : null;
        mem[n] = { n: n, hash: b.hash, t: parseInt(b.timestamp, 16), full: Math.round(parseInt(b.gasUsed, 16) / parseInt(b.gasLimit, 16) * 1000) / 1000,
          txs: (b.transactions || []).length, base: base, fee: bf && bf[0] ? (bf[1] - bf[0]) / bf[0] : null, gwei: Math.round(base / 1e6) / 1e3 };
      });
      if (ns.some(function (n) { return !mem[n]; })) throw new Error('missing');
    }).catch(function (e) {
      calm = Date.now() + 1000 * Math.pow(2, tries);   // the node is refusing (429) or dropped answers: every lane waits
      if (tries + 1 >= TRIES) return;
      return self.fetchChunk(ns.filter(function (n) { return !mem[n]; }), tries + 1);
    });
  };
  function feeOf(f) {   // fee change against the parent: from eth_feeHistory, or from the parent's header when it is cached
    if (f.fee !== null && f.fee !== undefined) return f.fee;
    var p = mem[f.n - 1]; return p && p.base ? (f.base - p.base) / p.base : 0;
  }
  Wall.prototype.fail = function () {
    this.ns = []; this.fit();
    this.cap.innerHTML = 'The Hour, Day and Month walls fetch blocks from Ethereum, and this copy cannot reach the network (Claude artifacts may not fetch from other sites). The live copy has them: <a href="https://wibwob-cabinet.pages.dev/">wibwob-cabinet.pages.dev</a>.';
  };
  Wall.prototype.caption = function (V) {
    if (!V || !this.ns.length) return;
    var self = this, have = this.ns.filter(function (n) { return mem[n]; }).length, drawn = this.ns.filter(function (n) { return sheets[n]; }).length;
    var a = mem[this.ns[0]], z = mem[this.ns[this.ns.length - 1]];
    var span = a && z ? ' · ' + new Date(a.t * 1000).toISOString().slice(0, 16).replace('T', ' ') + ' to ' + new Date(z.t * 1000).toISOString().slice(11, 16) + ' UTC' : '';
    this.cap.textContent = this.view[0].toUpperCase() + this.view.slice(1) + ': ' + V.n + ' cabinets, ' + V.say + span + ' · newest top left · ' +
      drawn + ' drawn in full, the rest load as you scroll (until then each shows its shelf lattice from the header) · ' +
      (have < this.ns.length ? (this.done ? have + '/' + this.ns.length + ' headers (the node refused the rest; choose the view again to retry)' : 'headers ' + have + '/' + this.ns.length) :
        'headers in ' + (this.fetchMs / 1000).toFixed(1) + ' s') + (self.fullMs ? ' · a full block takes about ' + Math.round(self.fullMs) + ' ms' : '');
  };
  // Columns: Auto picks by the wall's width (6 at 2200 px and wider, 4 from 1700, 3 from 1100, 2 from 640, else 1);
  // the button pins a count. The font size makes one sheet exactly a tile wide (a cell is 0.6 as wide as it is tall).
  Wall.prototype.fit = function () {
    var C = root.NanoCabinet, w = this.box.clientWidth - 2, g = 8;
    this.cols = this.colPick === 'auto' ? autoCols(w) : +this.colPick;
    var tw = (w - (this.cols - 1) * g) / this.cols, fs = Math.max(1, Math.floor(tw / (C.W * 0.6) * 100) / 100);
    this.grid.style.gridTemplateColumns = 'repeat(' + this.cols + ', minmax(0, 1fr))';
    this.grid.style.setProperty('--fs', fs + 'px'); this.grid.style.setProperty('--th', Math.ceil(fs * C.H) + 'px');
    this.colBtn.textContent = 'Columns: ' + (this.colPick === 'auto' ? 'auto (' + this.cols + ')' : this.cols);
    if (this.tileKey !== this.gen + ':' + this.ns.length) this.build();
    this.paint();
    if (this.view && VIEWS[this.view]) this.caption(VIEWS[this.view]);
  };
  // one tile per block: a label, the header lattice on a small canvas, and the sheet once the full block is here
  Wall.prototype.build = function () {
    var self = this, C = root.NanoCabinet;
    this.io.disconnect(); this.grid.innerHTML = ''; this.tiles = {}; this.vis = {}; this.queue = []; this.tileKey = this.gen + ':' + this.ns.length;
    this.order().forEach(function (n) {
      var t = document.createElement('div'); t.className = 'wt'; t.dataset.n = n; t.tabIndex = 0; t.setAttribute('role', 'listitem');
      t.innerHTML = '<div class="wl"></div><div class="wf"><canvas width="' + C.W + '" height="' + C.H + '"></canvas></div>';
      self.grid.appendChild(t); self.tiles[n] = t; self.io.observe(t);
      if (sheets[n]) self.put(n);
    });
  };
  Wall.prototype.label = function (n) {
    var f = mem[n], t = this.tiles[n]; if (!t) return;
    var s = String(n) + (f ? ' · ' + new Date(f.t * 1000).toISOString().slice(11, 16) + ' · gas ' + Math.round(f.full * 100) + '% · ' + f.txs + ' tx · ' + f.gwei + ' gwei' : '');
    var l = t.firstChild; if (l.textContent !== s) { l.textContent = s; t.setAttribute('aria-label', 'block ' + s + ' (Enter opens it)'); }
  };
  // the header lattice, one canvas pixel per sheet cell, in the block's monitor colours
  Wall.prototype.paint = function () {
    var self = this, C = root.NanoCabinet;
    this.ns.forEach(function (n) {
      var t = self.tiles[n], f = mem[n]; if (!t) return;
      self.label(n);
      var cv = t.querySelector('canvas'); if (!cv || !f || cv.dataset.done) return;
      var m = cellMap(f.hash), c = inks(f), ctx = cv.getContext('2d'), img = ctx.createImageData(C.W, C.H), d = img.data;
      for (var i = 0; i < m.length; i++) { var rgb = c[m[i]]; d[i * 4] = rgb[0]; d[i * 4 + 1] = rgb[1]; d[i * 4 + 2] = rgb[2]; d[i * 4 + 3] = 255; }
      ctx.putImageData(img, 0, 0); cv.dataset.done = '1';
    });
  };
  // lazy full blocks: tiles in or near the view join the queue; FULL_LANES fetch at once, newest first, and a 429 makes every lane wait
  Wall.prototype.want = function (n) { if (!sheets[n] && this.queue.indexOf(n) < 0) this.queue.push(n); };
  Wall.prototype.pump = function () {
    var self = this, gen = this.gen;
    while (this.inflight < FULL_LANES) {
      var vis = this.queue.filter(function (n) { return self.vis[n] && !sheets[n]; }).sort(function (a, b) { return b - a; });
      this.queue = vis; if (!vis.length) return;
      var n = vis.shift(); this.queue = vis; this.inflight++;
      (function (n) {
        var t0 = performance.now(), wait = Math.max(0, calm - Date.now());
        new Promise(function (ok) { setTimeout(ok, wait); }).then(function () { return full[n] || root.NanoLive.byNumber(n); }).then(function (b) {
          full[n] = b; self.tries = 0; var ms = performance.now() - t0; self.fullMs = self.fullMs ? self.fullMs * 0.8 + ms * 0.2 : ms;
          if (self.opts.sheet) { var t1 = performance.now(); sheets[n] = self.opts.sheet(b); Wall.stats.push(Math.round(performance.now() - t1)); }
          if (gen === self.gen) { self.put(n); self.caption(VIEWS[self.view]); }
        }, function () {
          self.tries = (self.tries || 0) + 1; calm = Date.now() + 1000 * Math.pow(2, Math.min(5, self.tries));
          if (gen === self.gen) self.want(n);
        }).then(function () { self.inflight--; self.pump(); });
      })(n);
    }
  };
  Wall.prototype.put = function (n) {
    var t = this.tiles[n], s = sheets[n]; if (!t || !s) return;
    var fr = t.querySelector('.wf'), pre = document.createElement('pre');
    pre.className = s.cls; pre.innerHTML = s.html; pre.setAttribute('aria-hidden', 'true');
    fr.innerHTML = ''; fr.appendChild(pre); t.classList.add('full');
  };
  Wall.prototype.pick = function (n) { if (n && this.opts.onpick) this.opts.onpick(n, mem[n], full[n]); };
  Wall.prototype.close = function () { this.gen++; this.view = null; this.queue = []; };
  Wall.stats = [];   // ms to turn each full block into its sheet (the nano model runs here, on the main thread)
  Wall.VIEWS = VIEWS;
  root.NanoWall = Wall;
})(typeof window !== 'undefined' ? window : globalThis);
