// The living computer: an overlay <pre> on the cabinet sheet's own cell grid. Every cell it draws keeps the sheet's
// glyph or is one grid character, with a desk-coloured background, so nothing leaves the grid.
//   pulses   - boxes whose transactions touch the same wallet are joined by a pulse along the front wires
//              (at most 5 flows per block, a new one every 0.7 s, each 1 s long, so at most 2 move at once)
//   clock    - 12 cells under the base rail, one per second since the block's timestamp (a slot is 12 s)
//   x-ray    - drawings dim, tags and wires bright, every flow pulses in turn, each box shows its sender's byte sigil
//   regulars - a faint creature in each box whose sender was in one of the last 6 blocks, with the count
//   memory   - the biggest box shows the block hash and state root as bits, flipped from the parent's where they differ
(function (root) {
  'use strict';
  var C = root.NanoCabinet, SIG = '·∙•●○◦▪▫■□▲△▼▽◆◇', N_REG = 6;

  var BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
  function hexBytes(h) { var s = String(h || '').replace(/^0x/, ''), out = []; for (var i = 0; i + 1 < s.length; i += 2) out.push(parseInt(s.substr(i, 2), 16)); return out; }
  function txOf(b, row) { return row && row.ti != null && row.ti >= 0 && b.txs ? b.txs[row.ti] : null; }
  function walletsOf(b, row) { var t = txOf(b, row); return t ? [t[0], t[1]].filter(function (e) { return e != null && e >= 0; }) : []; }
  function senderAddr(b, row) { var t = txOf(b, row); return t && b.addrs ? b.addrs[t[0]] : null; }

  // Shortest run of front-wire (and tag) cells from the middle of one box's lower edge to the other's.
  function wirePath(S, A, B) {
    var H = S.ch.length, W = S.ch[0].length, ok = function (x, y) { var c = S.cls[y] && S.cls[y][x]; return c === 'wf' || c === 'no'; };
    var s = [Math.round((A[0] + A[1]) / 2), A[3]], t = [Math.round((B[0] + B[1]) / 2), B[3]];
    if (!ok(s[0], s[1]) || !ok(t[0], t[1])) return null;
    var prev = {}, q = [s], key = function (p) { return p[1] * W + p[0]; };
    prev[key(s)] = -1;
    for (var qi = 0; qi < q.length; qi++) {
      var p = q[qi];
      if (p[0] === t[0] && p[1] === t[1]) {
        var path = [], k = key(p);
        while (k !== -1) { path.push([k % W, Math.floor(k / W)]); k = prev[k]; }
        return path.reverse();
      }
      [[1, 0], [-1, 0], [0, 1], [0, -1]].forEach(function (d) {
        var n = [p[0] + d[0], p[1] + d[1]];
        if (n[0] < 0 || n[1] < 0 || n[0] >= W || n[1] >= H || key(n) in prev || !ok(n[0], n[1])) return;
        prev[key(n)] = key(p); q.push(n);
      });
    }
    return null;
  }

  // Pairs of boxes whose transactions share a wallet; the pulse runs from the box that pays the wallet to the one it pays.
  function flows(r, b, cap) {
    var rows = r.rows.filter(function (x) { return x.box && txOf(b, x); }), out = [], uses = {};
    for (var i = 0; i < rows.length; i++) for (var j = i + 1; j < rows.length; j++) {
      var A = rows[i], B = rows[j], wa = walletsOf(b, A), wb = walletsOf(b, B), shared = wa.filter(function (e) { return wb.indexOf(e) >= 0; })[0], why = 'share a wallet', back = false;
      if (shared != null) back = txOf(b, A)[0] === shared && txOf(b, B)[1] === shared;   // B pays the wallet that sends A's tx
      else {   // a token transfer between a wallet of A and a wallet of B
        var x = (b.xfers || []).filter(function (t) { return (wa.indexOf(t[1]) >= 0 && wb.indexOf(t[2]) >= 0) || (wb.indexOf(t[1]) >= 0 && wa.indexOf(t[2]) >= 0); })[0];
        if (!x) continue;
        shared = x[1]; back = wb.indexOf(x[1]) >= 0; why = 'token transfer';
      }
      if ((uses[A.no] || 0) >= 2 || (uses[B.no] || 0) >= 2) continue;
      var path = wirePath(r.S, back ? B.box : A.box, back ? A.box : B.box);
      if (!path || path.length < 4) continue;
      out.push({ a: back ? B.no : A.no, b: back ? A.no : B.no, why: why, wallet: b.addrs ? b.addrs[shared] : '', path: path });
      uses[A.no] = (uses[A.no] || 0) + 1; uses[B.no] = (uses[B.no] || 0) + 1;
      if (cap && out.length >= cap) return out;
    }
    // Every transaction pays its priority tip to the block's builder: fill up with the biggest tippers' pulses to the builder's box.
    var bld = r.rows.filter(function (x) { return x.role === 'builder' && x.box; })[0];
    if (bld) rows.filter(function (x) { return x !== bld && txOf(b, x)[4] > 0; })
      .sort(function (p, q) { return txOf(b, q)[4] - txOf(b, p)[4]; })
      .forEach(function (x) {
        if (cap && out.length >= cap) return;
        var path = wirePath(r.S, x.box, bld.box);
        if (path && path.length >= 4) out.push({ a: x.no, b: bld.no, why: 'tip ' + txOf(b, x)[4] + ' gwei', path: path });
      });
    return out;
  }

  function bigBox(r) {
    var best = null;
    r.rows.forEach(function (x) {
      if (!x.box) return;
      var iw = x.box[1] - x.box[0] - 3, ih = x.box[3] - x.box[2] - 2;
      if (iw >= 18 && ih >= 10 && (!best || iw * ih > best.iw * best.ih)) best = { row: x, iw: iw, ih: ih };
    });
    return best;
  }
  function bits(bytes) { var o = []; bytes.forEach(function (v) { for (var k = 7; k >= 0; k--) o.push((v >> k) & 1); }); return o; }

  function Life(el) { this.el = el; this.run = 0; }
  Life.prototype.stop = function () { this.run++; clearInterval(this.tick); clearTimeout(this.tick); cancelAnimationFrame(this.raf); this.el.innerHTML = ''; };

  // Start the overlay for build `r` of block `b`; `prev` is the list of earlier blocks on the shelf, `mode` the experiment.
  Life.prototype.start = function (r, b, prev, mode, still) {
    this.stop();
    var self = this, run = this.run, S = r.S, H = S.ch.length, W = S.ch[0].length, base = {}, notes = [];
    function cell(x, y, ch, cls) { if (x >= 0 && y >= 0 && x < W && y < H) base[y * W + x] = [ch, cls]; }
    function blank(x, y) { return S.ch[y] && S.ch[y][x] === ' '; }

    var fl = flows(r, b, mode === 'xray' ? 0 : 5);
    var wl = fl.filter(function (f) { return f.why === 'share a wallet' || f.why === 'token transfer'; }), tp = fl.filter(function (f) { return wl.indexOf(f) < 0; });
    notes.push(wl.length ? 'pulses ' + wl.map(function (f) { return f.a + '→' + f.b; }).join(', ') + ': the two txs share a wallet or a token transfer' : 'no two boxes share a wallet or a token transfer');
    if (tp.length) notes.push('pulses ' + tp.map(function (f) { return f.a + '→' + f.b; }).join(', ') + ': priority tips paid to the builder, biggest first');

    if (mode === 'xray') {
      r.rows.forEach(function (x) {
        var ad = senderAddr(b, x); if (!x.box || !ad) return;
        var by = hexBytes(ad).slice(0, 8);
        by.forEach(function (v, i) { cell(x.box[0] + 2 + i, x.box[2] + 1, SIG[v >> 4], 'xs'); cell(x.box[0] + 2 + i, x.box[2] + 2, SIG[v & 15], 'xs'); });
      });
      notes.push('x-ray: each box shows the first 8 bytes of its sender, one glyph per hex digit');
    }
    if (mode === 'regulars') {
      var back = prev.filter(function (p) { return p.number >= b.number - N_REG; }), hits = 0;
      r.rows.forEach(function (x) {
        var ad = senderAddr(b, x); if (!x.box || !ad) return;
        var k = back.filter(function (p) { return (p.addrs || []).indexOf(ad) >= 0; }).length;
        if (!k) return;
        hits++;
        var L = C.creature(ad), w = 9, x0 = x.box[1] - w - 2, y0 = x.box[2] + 2;
        L.forEach(function (line, dy) { line.split('').forEach(function (ch, dx) { if (ch !== ' ' && blank(x0 + dx, y0 + dy)) cell(x0 + dx, y0 + dy, ch, 'gh'); }); });
        ('×' + k + '/' + back.length).split('').forEach(function (ch, i) { if (blank(x0 + i, y0 + L.length)) cell(x0 + i, y0 + L.length, ch, 'gn'); });
      });
      notes.push(back.length ? 'regulars: ' + hits + ' box' + (hits === 1 ? '' : 'es') + ' sent by a wallet seen in the ' + back.length + ' loaded block' + (back.length > 1 ? 's' : '') + ' of the last ' + N_REG + '; ×k/n counts them' : 'regulars: none of the last ' + N_REG + ' blocks is on the shelf yet');
    }
    var mem = null;
    if (mode === 'memory') {
      var bb = bigBox(r), par = prev.filter(function (p) { return p.number === b.number - 1; })[0];
      if (!bb) notes.push('memory: no box is big enough');
      else {
        var cols = bb.iw >= 35 ? 32 : 16, rowsPer = 256 / cols, gx = cols + cols / 8 - 1, x0 = bb.row.box[0] + 2 + Math.floor((bb.iw - gx) / 2), y0 = bb.row.box[2] + 1;
        var parts = [['hash ⊕ parent', b.hash, b.parent]];
        if (b.stateRoot && 2 + 2 * (rowsPer + 1) <= bb.ih) parts.push(['stateRoot ⊕ parent', b.stateRoot, par && par.stateRoot]);
        for (var yy = bb.row.box[2] + 1; yy < bb.row.box[3]; yy++) for (var xx = bb.row.box[0] + 1; xx < bb.row.box[1]; xx++) cell(xx, yy, ' ', 'mm');
        mem = [];
        parts.forEach(function (pt, pi) {
          var yh = y0 + pi * (rowsPer + 2), now = bits(hexBytes(pt[1])), was = pt[2] ? bits(hexBytes(pt[2])) : null;
          (pt[0] + (was ? '' : ' (parent not loaded)')).split('').forEach(function (ch, i) { cell(x0 + i, yh, ch, 'mh'); });
          now.forEach(function (v, i) {
            var cx = x0 + (i % cols) + Math.floor((i % cols) / 8), cy = yh + 1 + Math.floor(i / cols), diff = was && was[i] !== v;
            mem.push({ x: cx, y: cy, now: v, was: was ? was[i] : v, diff: diff, at: (i * 97) % 256 / 256 });
          });
        });
        var nd = mem.filter(function (m) { return m.diff; }).length;
        notes.push('memory: box ' + bb.row.no + ' holds the hash' + (parts.length > 1 ? ' and state root' : '') + ' as bits; ' + nd + ' of ' + mem.length + ' differ from the parent and flip');
      }
    }
    // play.core background. Boxes with a drawing: the block's commonest method family picks the program, the hash
    // bytes seed it, and half the block's fullness sets how many blank cells it draws (4x4 ordered dither); cells
    // touching the drawing stay clear, so one blank cell rings its outline. Boxes 2+ shelf cells big only.
    // Pattern boxes (cabinet.js: the transaction has no name): every blank cell, the program and seed from that
    // transaction's calldata, any box size.
    var bg = null, PL = root.NanoPlay;
    if (PL && C.kindOf && mode !== 'memory') {
      var kc = {}; (b.txs || []).forEach(function (t) { var k = C.kindOf(t); if (k !== 'fl') kc[k] = (kc[k] || 0) + 1; });
      var fam = Object.keys(kc).sort(function (p, q) { return kc[q] - kc[p]; })[0] || 'ot', prog = PL.P[PL.BY_KIND[fam]];
      var PROGS = Object.keys(PL.P), seed = hexBytes(b.hash).slice(0, 4), cells = [], progs = [prog], seeds = [seed], npat = 0, nthin = 0;
      r.rows.forEach(function (x) {
        if (!x.box) return;
        var bw = x.box[1] - x.box[0], bh = x.box[3] - x.box[2], pi = 0, xx, yy;
        if (x.pat) {
          progs.push(PL.P[PROGS[x.pat.seed[0] % PROGS.length]]); seeds.push(x.pat.seed); pi = progs.length - 1; npat++;
          for (yy = x.box[2] + 1; yy < x.box[3]; yy++) for (xx = x.box[0] + 1; xx < x.box[1]; xx++)
            if (blank(xx, yy)) cells.push([xx, yy, xx - x.box[0], yy - x.box[2], bw, bh, pi]);
          return;
        }
        if (Math.round(bw / 27) * Math.round(bh / 15) < 2) return;
        var inside = function (u, v) { return u > x.box[0] && u < x.box[1] && v > x.box[2] && v < x.box[3]; };
        var clear = function (u, v) { for (var j = -1; j <= 1; j++) for (var i = -1; i <= 1; i++) if (inside(u + i, v + j) && !blank(u + i, v + j)) return false; return true; };
        for (yy = x.box[2] + 1; yy < x.box[3]; yy++) for (xx = x.box[0] + 1; xx < x.box[1]; xx++)
          if (blank(xx, yy) && BAYER[(yy & 3) * 4 + (xx & 3)] < (b.full || 0) * 5 && clear(xx, yy)) { cells.push([xx, yy, xx - x.box[0], yy - x.box[2], bw, bh, 0]); nthin++; }
      });
      if (cells.length) {
        bg = { progs: progs, seeds: seeds, cells: cells, frame: 0, at: -1, map: {} };
        if (nthin) notes.push('background: ' + prog.title + ' from play.core, for the commonest method family (' + (C.KINDS[fam] || fam) + ', ' + kc[fam] + ' txs); ' + Math.round((b.full || 0) * 31) + '% of the blank cells behind drawings (5/16 of the block\'s fullness), never touching a drawing');
        if (npat) notes.push('pattern boxes: ' + npat + ' transaction' + (npat > 1 ? 's' : '') + ' without a name (unknown selector, raw calldata or contract creation) fill' + (npat > 1 ? '' : 's') + ' a whole box; its calldata bytes pick the program and seed it');
      }
    }
    // Frames. Each line the overlay draws on a box's front frame has a cause in that box's transaction:
    //   the three boxes whose txs used the most gas run a 3-cell light round the frame, faster for more gas;
    //   a failed tx's frame is broken (every third cell blank) and flickers once when the block opens;
    //   the builder's box brightens for a quarter second on each second of the slot clock;
    //   the box whose tx the voice is reading is lit (life.speak(ti)).
    // Under reduced motion nothing moves: the broken frames and the lit box stay, the light and the beat do not run.
    var frames = [];
    r.rows.forEach(function (x) {
      if (!x.box || !x.no) return;
      var bx = x.box, P = [], i, t = (b.txs || [])[x.ti];
      for (i = bx[0]; i <= bx[1]; i++) P.push([i, bx[2]]);
      for (i = bx[2] + 1; i <= bx[3]; i++) P.push([bx[1], i]);
      for (i = bx[1] - 1; i >= bx[0]; i--) P.push([i, bx[3]]);
      for (i = bx[3] - 1; i > bx[2]; i--) P.push([bx[0], i]);
      P = P.filter(function (p) { var c = S.cls[p[1]] && S.cls[p[1]][p[0]]; return c === 'wf'; });
      frames.push({ row: x, P: P, gas: Array.isArray(t) ? t[3] || 0 : 0, failed: Array.isArray(t) && t[6] === 0, builder: x.role === 'builder' });
    });
    var march = frames.filter(function (f) { return f.gas > 0 && !f.failed; }).sort(function (p, q) { return q.gas - p.gas; }).slice(0, 3);
    march.forEach(function (f) { f.speed = Math.min(6, 1 + Math.log10(1 + f.gas) * 1.4); });   // cells per second: 21k gas ≈ 2, 1M ≈ 5
    var broken = frames.filter(function (f) { return f.failed; }), builder = frames.filter(function (f) { return f.builder; })[0];
    if (march.length) notes.push('running lights: boxes ' + march.map(function (f) { return f.row.no + ' (' + f.gas + 'k gas)'; }).join(', ') + ', the most gas used; speed follows gas');
    if (broken.length) notes.push('broken frames: box ' + broken.map(function (f) { return f.row.no; }).join(', ') + ', failed transactions');
    if (builder) notes.push('box ' + builder.row.no + ' beats once a second: the builder, on the slot clock');
    self.lit = null;
    self.speak = function (ti) { self.lit = ti == null ? null : ti; };

    // Names experiment: every address gets three syllables from its first three bytes (16 consonants x 4 vowels).
    var nameOf = C.nameOf, names = mode === 'names' && nameOf;
    if (names) {
      r.rows.forEach(function (x) {
        var t = (b.txs || [])[x.ti]; if (!x.lab || !Array.isArray(t)) return;
        var tag = ' ' + (x.tag ? x.tag.no : '') + ' ' + nameOf(b.addrs[t[0]]) + (x.tag && x.tag.method ? ' · ' + x.tag.method : '') + ' ';
        tag = tag.slice(0, Math.max(0, x.lab[2] - 1));
        tag.split('').forEach(function (ch, i) { cell(x.lab[0] + i, x.lab[1], ch, 'nm'); });
      });
      notes.push('names: each tag shows the sender as three syllables from its address bytes; the voices say the names instead of hex');
    }
    // Whispers experiment: the event names a tx emitted (openchain's event lookup) along the top of its box.
    if (mode === 'whispers' && b.whisp) {
      var nw = 0;
      r.rows.forEach(function (x) {
        var w = b.whisp[x.ti]; if (!x.box || !w) return;
        var room = x.box[1] - x.box[0] - 4; if (room < 6) return;
        var s2 = ' ' + w + ' '; if (s2.length > room) s2 = s2.slice(0, room - 2) + '… ';
        s2.split('').forEach(function (ch, i) { cell(x.box[0] + 2 + i, x.box[2], ch, 'ws'); }); nw++;
      });
      notes.push('whispers: ' + nw + ' boxes show the events their tx emitted, named by openchain' + (b.frags ? '; quoted text is printable ASCII found in the calldata' : ''));
    }
    this.notes = notes;

    var clockY = H - 2, clockX = 7, t0 = performance.now(), lastSec = -1;
    function render(now) {
      if (run !== self.run) return;
      var el = (now - t0) / 1000;
      if (bg && (bg.at < 0 || (!still && now - bg.at >= 125 && !(typeof document !== "undefined" && document.hidden)))) {   // 8 fps
        bg.at = now; bg.frame++; bg.map = {};
        var k = { time: still ? 0 : now - t0, frame: bg.frame, aspect: 0.5 };
        bg.cells.forEach(function (c) {
          k.cols = c[4]; k.rows = c[5];
          var pr = bg.progs[c[6]], ch = pr.pattern[pr.main({ x: c[2], y: c[3] }, k, bg.seeds[c[6]])];
          if (ch && ch !== ' ') bg.map[c[1] * W + c[0]] = [ch, c[6] ? 'bp' : 'bg'];
        });
      }
      var out = Object.assign({}, bg ? bg.map : null, base);
      // frames
      broken.forEach(function (f) {
        var off = !still && el < 0.6 && Math.floor(el / 0.1) % 2 === 1;   // the one flicker: three blinks in 0.6 s
        f.P.forEach(function (p, i) { out[p[1] * W + p[0]] = [i % 3 === 2 || off ? ' ' : S.ch[p[1]][p[0]], 'fx']; });
      });
      if (!still) march.forEach(function (f) {
        var n = f.P.length; if (!n) return;
        var hd = Math.floor(el * f.speed) % n;
        for (var j = 0; j < 3; j++) { var p = f.P[(hd - j + n) % n]; out[p[1] * W + p[0]] = [S.ch[p[1]][p[0]], j ? 'fm' : 'fh']; }
      });
      if (builder && !still && (Date.now() % 1000) < 250) builder.P.forEach(function (p) { out[p[1] * W + p[0]] = [S.ch[p[1]][p[0]], 'fb']; });
      if (self.lit != null) frames.forEach(function (f) { if (f.row.ti === self.lit) f.P.forEach(function (p) { out[p[1] * W + p[0]] = [S.ch[p[1]][p[0]], 'fs']; }); });
      // the slot clock
      var sec = Math.max(0, Math.floor(Date.now() / 1000 - b.time)), n = Math.min(12, sec);
      ('slot ' + '▮'.repeat(n) + '▯'.repeat(12 - n) + ' ' + (sec > 99 ? '99+' : sec) + ' s').split('').forEach(function (ch, i) { out[clockY * W + clockX + i] = [ch, i >= 5 && i < 5 + n ? 'cf' : 'ce']; });
      // memory bits flip from the parent's value to the block's over 1.5 s
      if (mem) mem.forEach(function (m) { var v = still || !m.diff || el > 0.3 + m.at * 1.2 ? m.now : m.was; out[m.y * W + m.x] = [v ? '█' : '░', m.diff ? 'md' : 'ms']; });
      // pulses: flow k starts at 0.7 s * k in a cycle; each runs its path in 1 s with a 4-cell tail
      if (fl.length) {
        var cyc = fl.length * 0.7 + 2.5, tc = el % cyc;
        fl.forEach(function (f, k) {
          var u = still ? 1 : (tc - k * 0.7) / 1.0, P = f.path;
          if (!still && (u < 0 || u > 1)) return;
          var hd = Math.round(u * (P.length - 1));
          for (var j = still ? 0 : Math.max(0, hd - 4); j <= hd; j++) {
            var p = P[j]; out[p[1] * W + p[0]] = [S.ch[p[1]][p[0]], still ? 'pt' : j === hd ? 'ph' : 'pt'];
          }
        });
      }
      paint(out);
      if (still) return;
      if (typeof document !== 'undefined' && document.hidden) { self.tick = setTimeout(function () { render(performance.now()); }, 500); return; }
      if ((bg || march.length || builder || broken.length) && !fl.length) self.tick = setTimeout(function () { render(performance.now()); }, 125);
      else if (fl.length || (mem && el < 2)) self.raf = requestAnimationFrame(function (t) { setTimeout(function () { render(performance.now()); }, 33); });
      else self.tick = setTimeout(function () { render(performance.now()); }, 1000);
    }
    function paint(out) {
      var lines = [];
      for (var y = 0; y < H; y++) {
        var line = '', cur = null, buf = '';
        for (var x = 0; x < W; x++) {
          var c = out[y * W + x], cls = c ? c[1] : null, ch = c ? c[0] : ' ';
          if (cls !== cur) { if (buf) line += cur ? '<span class="' + cur + '">' + esc(buf) + '</span>' : buf; buf = ''; cur = cls; }
          buf += ch;
        }
        if (buf) line += cur ? '<span class="' + cur + '">' + esc(buf) + '</span>' : buf.replace(/ +$/, '');
        lines.push(line);
      }
      self.el.innerHTML = lines.join('\n');
    }
    if (still) { render(performance.now()); this.tick = setInterval(function () { render(performance.now()); }, 1000); }
    else this.raf = requestAnimationFrame(render);
  };
  function esc(s) { return s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;'); }

  root.NanoLife = { Life: Life, flows: flows, wirePath: wirePath };
})(typeof window !== 'undefined' ? window : globalThis);
