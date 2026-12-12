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
    // play.core background: the block's commonest method family picks the program, fullness sets how many cells it
    // draws (4x4 ordered dither), the hash bytes seed its constants; only on blank cells of boxes 2+ shelf cells big
    var bg = null, PL = root.NanoPlay;
    if (PL && C.kindOf && mode !== 'memory') {
      var kc = {}; (b.txs || []).forEach(function (t) { var k = C.kindOf(t); if (k !== 'fl') kc[k] = (kc[k] || 0) + 1; });
      var fam = Object.keys(kc).sort(function (p, q) { return kc[q] - kc[p]; })[0] || 'ot', prog = PL.P[PL.BY_KIND[fam]];
      var seed = hexBytes(b.hash).slice(0, 4), cells = [];
      r.rows.forEach(function (x) {
        if (!x.box) return;
        var bw = x.box[1] - x.box[0], bh = x.box[3] - x.box[2];
        if (Math.round(bw / 27) * Math.round(bh / 15) < 2) return;
        for (var yy = x.box[2] + 1; yy < x.box[3]; yy++) for (var xx = x.box[0] + 1; xx < x.box[1]; xx++)
          if (blank(xx, yy) && BAYER[(yy & 3) * 4 + (xx & 3)] < (b.full || 0) * 16) cells.push([xx, yy, xx - x.box[0], yy - x.box[2], bw, bh]);
      });
      if (cells.length) {
        bg = { prog: prog, cells: cells, seed: seed, frame: 0, at: -1, map: {} };
        notes.push('background: ' + prog.title + ' from play.core, for the commonest method family (' + (C.KINDS[fam] || fam) + ', ' + kc[fam] + ' txs); ' + Math.round((b.full || 0) * 100) + '% full draws ' + Math.round((b.full || 0) * 100) + '% of the empty cells; hash bytes set its constants');
      }
    }
    this.notes = notes;

    var clockY = H - 2, clockX = 7, t0 = performance.now(), lastSec = -1;
    function render(now) {
      if (run !== self.run) return;
      var el = (now - t0) / 1000;
      if (bg && (bg.at < 0 || (!still && now - bg.at >= 125 && !(typeof document !== "undefined" && document.hidden)))) {   // 8 fps
        bg.at = now; bg.frame++; bg.map = {};
        var k = { time: still ? 0 : now - t0, frame: bg.frame, aspect: 0.5 }, pat = bg.prog.pattern;
        bg.cells.forEach(function (c) {
          k.cols = c[4]; k.rows = c[5];
          var ch = pat[bg.prog.main({ x: c[2], y: c[3] }, k, bg.seed)];
          if (ch && ch !== ' ') bg.map[c[1] * W + c[0]] = [ch, 'bg'];
        });
      }
      var out = Object.assign({}, bg ? bg.map : null, base);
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
      if (bg && !fl.length) self.tick = setTimeout(function () { render(performance.now()); }, 125);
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
