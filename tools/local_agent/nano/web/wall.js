// The cabinet wall: many blocks as tiny cabinets on one canvas, oldest top left to newest bottom right.
// Each tiny cabinet is the block's real shelf lattice (NanoCabinet.layout seeded from the block hash, the same code
// as the big sheet) drawn on the sheet's own cell grid, then sized so the wall fills the stage (a tile pixel
// shows the strongest wire among the cells it covers). Only what a block header gives is drawn: the lattice, the Auto monitor
// colours from gas fullness, and the wire brightness from the base fee change against the parent block.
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

  function Wall(host, opts) {
    this.host = host; this.opts = opts || {};
    host.innerHTML = '<div class="wcap" aria-live="polite"></div><div class="wbox"><canvas class="wcv" tabindex="0" role="grid" aria-label="tiny cabinets, oldest top left, newest bottom right; arrow keys move, Enter opens a block"></canvas><div class="wsel" hidden></div><div class="wtip" hidden></div></div>';
    this.cap = host.querySelector('.wcap'); this.box = host.querySelector('.wbox'); this.cv = host.querySelector('.wcv');
    this.sel = host.querySelector('.wsel'); this.tip = host.querySelector('.wtip');
    this.view = null; this.ns = []; this.focus = -1; this.drawMs = 0; this.fetchMs = 0; this.gen = 0;
    var self = this;
    var raf = 0; new ResizeObserver(function () { cancelAnimationFrame(raf); raf = requestAnimationFrame(function () { if (self.view) self.fit(); }); }).observe(this.box);
    this.cv.addEventListener('mousemove', function (e) { self.hover(self.at(e)); });
    this.cv.addEventListener('mouseleave', function () { self.hover(-1); });
    this.cv.addEventListener('click', function (e) { var i = self.at(e); if (i >= 0) self.pick(i); });
    this.cv.addEventListener('focus', function () { if (self.focus < 0) self.focus = self.ns.length - 1; self.hover(self.focus); });
    this.cv.addEventListener('blur', function () { self.hover(-1); });
    this.cv.addEventListener('keydown', function (e) {
      var i = self.focus < 0 ? self.ns.length - 1 : self.focus, mv = { ArrowLeft: -1, ArrowRight: 1, ArrowUp: -self.cols, ArrowDown: self.cols }[e.key];
      if (mv) { e.preventDefault(); self.focus = Math.max(0, Math.min(self.ns.length - 1, i + mv)); self.hover(self.focus); }
      else if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); self.pick(i); }
    });
  }
  // slot i (0 = oldest, top left) holds block ns[i]
  Wall.prototype.open = function (view) {
    var V = VIEWS[view], self = this, gen = ++this.gen;
    this.view = view; this.done = false; this.ns = []; this.focus = -1; this.hover(-1);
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
    this.ns = []; this.paint();
    this.cap.innerHTML = 'The Hour, Day and Month walls fetch block headers from Ethereum, and this copy cannot reach the network (Claude artifacts may not fetch from other sites). The live copy has them: <a href="https://wibwob-cabinet.pages.dev/">wibwob-cabinet.pages.dev</a>';
  };
  Wall.prototype.caption = function (V) {
    var have = this.ns.filter(function (n) { return mem[n]; }), a = mem[this.ns[0]], z = mem[this.ns[this.ns.length - 1]];
    var span = a && z ? ' · ' + new Date(a.t * 1000).toISOString().slice(0, 16).replace('T', ' ') + ' to ' + new Date(z.t * 1000).toISOString().slice(11, 16) + ' UTC' : '';
    this.cap.textContent = this.view[0].toUpperCase() + this.view.slice(1) + ': ' + V.n + ' cabinets, ' + V.say + ', blocks ' + this.ns[0] + ' to ' + this.ns[this.ns.length - 1] + span +
      ' · oldest top left, newest bottom right · ' + (have.length < this.ns.length ? (this.done ? have.length + '/' + this.ns.length + ' headers (the node refused the rest; choose the view again to retry)' : 'loading ' + have.length + '/' + this.ns.length) : 'headers in ' + (this.fetchMs / 1000).toFixed(1) + ' s') +
      ' · drawn in ' + this.drawMs.toFixed(1) + ' ms · each tile is ' + this.tw + ' x ' + this.th + ' screen pixels for the sheet\'s ' + root.NanoCabinet.W + ' x ' + root.NanoCabinet.H + ' cells; lattice, monitor and wire brightness only';
  };
  // The largest tile that fills the stage: try every column count, size the tile from the width and the sheet's own
  // shape (a cell is 0.6 as wide as it is tall), shrink it when its rows would pass the bottom, keep the biggest.
  // Each tile pixel shows the strongest wire among the sheet cells it covers, so lines stay crisp at any size.
  Wall.prototype.fit = function () {
    var C = root.NanoCabinet, dpr = root.devicePixelRatio || 1, n = this.ns.length || 1, g = Math.max(2, Math.round(2 * dpr));
    var aw = Math.floor(this.box.clientWidth * dpr), ah = Math.floor(this.box.clientHeight * dpr), asp = C.H / (C.W * 0.6), best = null;
    for (var cols = 1; cols <= n; cols++) {
      var rows = Math.ceil(n / cols), tw = Math.floor((aw - (cols - 1) * g) / cols), th = Math.floor(tw * asp), hmax = Math.floor((ah - (rows - 1) * g) / rows);
      if (th > hmax) { th = hmax; tw = Math.floor(th / asp); }
      if (tw >= 6 && th >= 6 && (!best || tw * th > best.tw * best.th)) best = { cols: cols, rows: rows, tw: tw, th: th };
    }
    if (!best) { cols = Math.max(1, Math.floor((aw + g) / (6 + g))); best = { cols: cols, rows: Math.ceil(n / cols), tw: 6, th: Math.round(6 * asp) }; }   // too small to fit: scroll
    this.cols = best.cols; this.rows = best.rows; this.tw = best.tw; this.th = best.th; this.g = g; this.dpr = dpr;
    this.xs = spans(C.W, this.tw); this.ys = spans(C.H, this.th);
    this.cv.width = this.cols * (this.tw + g) - g; this.cv.height = this.rows * (this.th + g) - g;
    this.cv.style.width = this.cv.width / dpr + 'px'; this.cv.style.height = this.cv.height / dpr + 'px';
    this.paint();
    if (this.view && VIEWS[this.view] && this.ns.length) this.caption(VIEWS[this.view]);
  };
  function spans(cells, px) { var r = new Int32Array(px + 1); for (var i = 0; i <= px; i++) r[i] = Math.floor(i * cells / px); return r; }
  Wall.prototype.paint = function () {
    var t0 = performance.now(), C = root.NanoCabinet, W = C.W, cv = this.cv, ctx = cv.getContext('2d');
    if (!cv.width || !cv.height || !this.xs) return;
    var img = ctx.createImageData(cv.width, cv.height), d = img.data, self = this, xs = this.xs, ys = this.ys;
    for (var p = 3; p < d.length; p += 4) d[p] = 255;   // black between tiles
    this.ns.forEach(function (n, i) {
      var f = mem[n], ox = (i % self.cols) * (self.tw + self.g), oy = Math.floor(i / self.cols) * (self.th + self.g), x, y, v, cx, cy, x1, y1;
      if (!f) {   // not here yet: a dim placeholder outline
        for (x = 0; x < self.tw; x++) { set(ox + x, oy, [34, 34, 34]); set(ox + x, oy + self.th - 1, [34, 34, 34]); }
        for (y = 0; y < self.th; y++) { set(ox, oy + y, [34, 34, 34]); set(ox + self.tw - 1, oy + y, [34, 34, 34]); }
        return;
      }
      var m = cellMap(f.hash), c = inks(f);
      for (y = 0; y < self.th; y++) {
        y1 = Math.max(ys[y + 1], ys[y] + 1);
        for (x = 0; x < self.tw; x++) {
          v = 0; x1 = Math.max(xs[x + 1], xs[x] + 1);
          for (cy = ys[y]; cy < y1 && v < 2; cy++) for (cx = xs[x]; cx < x1; cx++) if (m[cy * W + cx] > v) v = m[cy * W + cx];
          set(ox + x, oy + y, c[v]);
        }
      }
    });
    function set(x, y, rgb) { var o = (y * cv.width + x) * 4; d[o] = rgb[0]; d[o + 1] = rgb[1]; d[o + 2] = rgb[2]; }
    ctx.putImageData(img, 0, 0);
    this.drawMs = performance.now() - t0;
  };
  Wall.prototype.at = function (e) {
    var r = this.cv.getBoundingClientRect(), x = (e.clientX - r.left) * this.dpr, y = (e.clientY - r.top) * this.dpr;
    var c = Math.floor(x / (this.tw + this.g)), w = Math.floor(y / (this.th + this.g)), i = w * this.cols + c;
    return c >= 0 && c < this.cols && i >= 0 && i < this.ns.length ? i : -1;
  };
  Wall.prototype.hover = function (i) {
    if (i < 0 || !this.ns.length) { this.sel.hidden = this.tip.hidden = true; return; }
    var n = this.ns[i], f = mem[n], dpr = this.dpr, x = (i % this.cols) * (this.tw + this.g) / dpr, y = Math.floor(i / this.cols) * (this.th + this.g) / dpr;
    var s = this.sel.style; s.left = this.cv.offsetLeft + x - 2 + 'px'; s.top = this.cv.offsetTop + y - 2 + 'px'; s.width = this.tw / dpr + 4 + 'px'; s.height = this.th / dpr + 4 + 'px'; this.sel.hidden = false;
    this.tip.textContent = 'block ' + n + (f ? ' · ' + new Date(f.t * 1000).toISOString().slice(0, 16).replace('T', ' ') + ' UTC · gas ' + Math.round(f.full * 100) + '% · ' + f.txs + ' txs · base fee ' + f.gwei + ' gwei' + (feeOf(f) > 0.0005 ? ' ▲' : feeOf(f) < -0.0005 ? ' ▼' : '') : ' · loading');
    var t = this.tip.style; t.left = Math.min(this.cv.offsetLeft + x, this.box.clientWidth - 330) + 'px'; t.top = this.cv.offsetTop + y + this.th / dpr + 6 + 'px'; this.tip.hidden = false;
    this.cv.setAttribute('aria-label', this.tip.textContent + ' (Enter opens it)');
  };
  Wall.prototype.pick = function (i) { var n = this.ns[i]; this.focus = i; if (n && this.opts.onpick) this.opts.onpick(n, mem[n]); };
  Wall.prototype.close = function () { this.gen++; this.view = null; this.hover(-1); };
  Wall.VIEWS = VIEWS;
  root.NanoWall = Wall;
})(typeof window !== 'undefined' ? window : globalThis);
