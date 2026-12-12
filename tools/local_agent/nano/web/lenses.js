// Ten lenses: ten ways to read one Ethereum block as a WibWob-DOS desk.
// A lens is a short script. `say` steps are English sentences the nano model turns into commands (open, write big
// letters); `bind` gives a window opened by the lens a drawing function fed by the block; `rects` places windows.
// The model opens and names the windows; the block decides what lives inside them.
(function (root) {
  'use strict';
  // ---------- helpers ----------
  function blank(w, h) { var g = []; for (var y = 0; y < h; y++) { var r = new Array(w); for (var x = 0; x < w; x++) r[x] = ' '; g.push(r); } return g; }
  function plot(g, x, y, c) { x = Math.round(x); y = Math.round(y); if (y >= 0 && y < g.length && x >= 0 && x < g[0].length) g[y][x] = c; }
  function text(g, x, y, s) { for (var i = 0; i < s.length; i++) plot(g, x + i, y, s[i]); }
  function line(g, x0, y0, x1, y1, c) {
    var n = Math.max(Math.abs(x1 - x0), Math.abs(y1 - y0), 1);
    for (var i = 0; i <= n; i++) { var x = Math.round(x0 + (x1 - x0) * i / n), y = Math.round(y0 + (y1 - y0) * i / n); if (g[y] && g[y][x] === ' ') g[y][x] = c; }
  }
  function show(g) { return g.map(function (r) { return r.join(''); }).join('\n'); }
  function pos(i, mod, salt) { return ((Math.imul(i + 1, 2654435761) ^ Math.imul((salt || 0) + 7, 40503)) >>> 0) % Math.max(1, mod); }
  function pad(s, n) { s = String(s); while (s.length < n) s += ' '; return s.slice(0, n); }
  function lpad(s, n) { s = String(s); while (s.length < n) s = ' ' + s; return s; }
  function top(counts, n) { return Object.keys(counts).map(function (k) { return [k, counts[k]]; }).sort(function (a, b) { return b[1] - a[1]; }).slice(0, n); }
  function words(m) { return String(m).replace(/^0x.*/, '').replace(/_.*/, '').split(/(?=[A-Z])/).map(function (s) { return s.toLowerCase(); }).filter(function (s) { return s.length > 1; }); }
  function clock() { var t0 = Date.now(); return function () { return (Date.now() - t0) / 1000; }; }

  // ---------- the block, digested ----------
  function prep(b) {
    if (b._p) return b._p;
    var P = { b: b, n: b.txs.length }, calls = {}, gas = {}, meth = {}, sent = {}, methOf = {};
    P.tx = b.txs.map(function (t, i) { return { i: i, f: t[0], to: t[1], eth: t[2], gas: t[3], tip: t[4], m: t[5] || '', ok: t[6] }; });
    P.label = function (i) { return b.ents[i] ? b.ents[i][0] : '?'; };
    P.named = function (i) { return b.ents[i] && b.ents[i][2]; };
    P.tx.forEach(function (t) {
      var k = t.m || 'send';
      meth[k] = (meth[k] || 0) + 1;
      gas[t.to] = (gas[t.to] || 0) + t.gas;
      if (t.m) { calls[t.to] = (calls[t.to] || 0) + 1; (methOf[t.to] = methOf[t.to] || {})[t.m] = (methOf[t.to][t.m] || 0) + 1; }
      sent[t.f] = (sent[t.f] || 0) + 1;
    });
    P.meth = top(meth, 40); P.calls = top(calls, 40).map(function (x) { return [+x[0], x[1]]; });
    P.gas = top(gas, 40).map(function (x) { return [+x[0], x[1]]; }); P.gasTotal = P.tx.reduce(function (s, t) { return s + t.gas; }, 0) || 1;
    P.methOf = methOf;
    P.eth = P.tx.reduce(function (s, t) { return s + t.eth; }, 0);
    P.failed = P.tx.filter(function (t) { return !t.ok; }).length;
    P.big = P.tx.slice().sort(function (a, c) { return c.eth - a.eth; })[0] || { eth: 0, f: 0, to: 0 };
    P.bytes = []; for (var i = 2; i < 66; i += 2) P.bytes.push(parseInt(b.hash.substr(i, 2), 16));
    P.date = new Date(b.time * 1000);
    b._p = P; return P;
  }

  function facts(P) {
    return { draw: function (w) {
      var b = P.b, L = ['block ' + b.number, P.date.toISOString().replace('T', ' ').slice(0, 19) + ' UTC', '',
        lpad(P.n, 6) + ' transactions', lpad(P.failed, 6) + ' failed', lpad(Math.round(b.full * 100) + '%', 6) + ' full',
        lpad(b.baseFeeGwei, 6) + ' gwei base fee', lpad(P.eth.toFixed(2), 6) + ' ETH moved', '', 'most called'];
      P.meth.slice(0, 6).forEach(function (m) { L.push(lpad(m[1], 6) + ' ' + m[0]); });
      L.push('', 'busiest contracts');
      P.calls.slice(0, 5).forEach(function (c) { L.push(lpad(c[1], 6) + ' ' + P.label(c[0])); });
      return L.map(function (l) { return ' ' + l.slice(0, w - 1); }).join('\n');
    } };
  }
  // main window on the left, facts strip on the right
  function withFacts(d) { var fw = Math.min(32, Math.floor(d.W / 4)); return [{ x: 0, y: 0, w: d.W - fw, h: d.H }, { x: d.W - fw, y: 0, w: fw, h: d.H }]; }
  var FACTS = 'open a text editor called Block';

  // ---------- 1. Conway: transactions land in a Game of Life ----------
  function lifeGen(P) {
    var S = null;
    return { anim: true, ink: '#55ff55', draw: function (w, h) {
      if (!S || S.w !== w || S.h !== h) S = { w: w, h: h, c: new Uint8Array(w * h), tomb: {}, k: 0, rest: 0, fresh: {} };
      var c = S.c, per = Math.max(1, Math.ceil(P.n / 70)), high = P.b.full > 0.5;
      function set(x, y) { x = (x + w) % w; y = (y + h) % h; c[y * w + x] = 1; S.fresh[y * w + x] = 1; }
      S.fresh = {};
      if (S.k < P.n) {
        for (var q = 0; q < per && S.k < P.n; q++, S.k++) {
          var t = P.tx[S.k], x = pos(t.f, w, 1), y = pos(t.to, h, 2);
          if (!t.ok) { S.tomb[((y + h) % h) * w + x] = 1; continue; }
          if (t.eth >= 1) [[1, 0], [2, 0], [0, 1], [1, 1], [1, 2]].forEach(function (p) { set(x + p[0], y + p[1]); });       // R-pentomino: it blooms
          else if (t.m) [[1, 0], [2, 1], [0, 2], [1, 2], [2, 2]].forEach(function (p) { set(x + (t.tip > 0.1 ? p[0] : 2 - p[0]), y + p[1]); }); // glider
          else [[0, 0], [1, 0], [2, 0]].forEach(function (p) { set(x + p[0], y + p[1]); });                                 // blinker
        }
      } else if (++S.rest > 90) { S = null; return this.draw(w, h); }
      var n = new Uint8Array(w * h);
      for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        var k = 0;
        for (var dy = -1; dy <= 1; dy++) for (var dx = -1; dx <= 1; dx++) if (dx || dy) k += c[((y + dy + h) % h) * w + (x + dx + w) % w];
        var a = c[y * w + x];
        n[y * w + x] = (a && (k === 2 || k === 3)) || (!a && (k === 3 || (high && k === 6))) ? 1 : 0;
      }
      var out = [];
      for (y = 0; y < h; y++) { var s = ''; for (x = 0; x < w; x++) { var i = y * w + x; s += S.fresh[i] ? '▓' : c[i] ? '█' : S.tomb[i] ? '×' : ' '; } out.push(s); }
      S.c = n;
      var cap = ' tx ' + Math.min(S.k, P.n) + '/' + P.n + (high ? '  rule B36/S23 (block over half full)' : '  rule B3/S23') + ' ';
      out[h - 1] = cap + out[h - 1].slice(cap.length);
      return out.join('\n');
    } };
  }

  // ---------- 2. Kepler: contracts are suns, their callers orbit ----------
  function orreryGen(P) {
    var T = clock(), suns = P.calls.slice(0, 3).map(function (c) {
      var seen = {}, pl = [];
      P.tx.forEach(function (t) { if (t.to === c[0] && !seen[t.f] && pl.length < 16) { seen[t.f] = 1; pl.push(t); } });
      return { id: c[0], n: c[1], pl: pl };
    });
    return { anim: true, ink: '#ffff55', draw: function (w, h) {
      var g = blank(w, h), t = T(), k = Math.max(1, suns.length);
      suns.forEach(function (s, si) {
        var cx = Math.floor(w * (si + 0.5) / k), cy = Math.floor(h / 2), R = Math.min(w / k / 2 - 2, h - 3);
        s.pl.forEach(function (p, pi) {
          var r = (0.25 + 0.75 * (pi + 1) / s.pl.length) * R, sp = 0.25 + Math.min(2, p.tip) * 0.9 + (pi % 3) * 0.1;
          for (var q = 0; q < 28; q++) { var a0 = q / 28 * 6.283; plot(g, cx + r * Math.cos(a0), cy + r / 2 * Math.sin(a0), '·'); }
          var a = t * sp + pi * 1.7;
          plot(g, cx + r * Math.cos(a), cy + r / 2 * Math.sin(a), !p.ok ? '×' : p.eth >= 1 ? 'O' : p.eth > 0 ? 'o' : '•');
        });
        var lab = '(' + P.label(s.id) + ')';
        text(g, cx - Math.floor(lab.length / 2), cy, lab);
        var sub = s.n + ' calls'; text(g, cx - Math.floor(sub.length / 2), Math.min(h - 1, cy + Math.floor(R / 2) + 1), sub);
      });
      text(g, 1, 0, 'faster orbit = higher tip   O carries ETH   × failed');
      return show(g);
    } };
  }

  // ---------- 3. Moreno: who sent tokens to whom ----------
  function socioGen(P) {
    var T = clock(), deg = {}, pair = {};
    P.b.xfers.forEach(function (x) { deg[x[1]] = (deg[x[1]] || 0) + 1; deg[x[2]] = (deg[x[2]] || 0) + 1; });
    P.b.xfers.forEach(function (x) { if (x[1] !== x[2]) { var k = x[1] + '>' + x[2]; (pair[k] = pair[k] || { a: x[1], b: x[2], n: 0, tok: x[0] }).n++; } });
    // the busiest address and everything it touches, then the next busiest pairs, up to twelve addresses
    var all = Object.keys(pair).map(function (k) { return pair[k]; }).sort(function (p, q) { return (deg[q.a] + deg[q.b]) - (deg[p.a] + deg[p.b]) || q.n - p.n; });
    var nodes = [], edges = [];
    all.forEach(function (e) {
      var need = (nodes.indexOf(e.a) < 0) + (nodes.indexOf(e.b) < 0);
      if (nodes.length + need > 12) return;
      if (nodes.indexOf(e.a) < 0) nodes.push(e.a); if (nodes.indexOf(e.b) < 0) nodes.push(e.b);
      edges.push(e);
    });
    return { anim: true, ink: '#55ffff', draw: function (w, h) {
      var g = blank(w, h), t = T(), cx = w / 2, cy = h / 2, rx = w / 2 - 12, ry = h / 2 - 2, xy = {};
      nodes.forEach(function (n, i) { var a = i / nodes.length * 6.283 - 1.57; xy[n] = [cx + rx * Math.cos(a), cy + ry * Math.sin(a)]; });
      edges.forEach(function (e) { line(g, xy[e.a][0], xy[e.a][1], xy[e.b][0], xy[e.b][1], '·'); });
      edges.forEach(function (e, i) {
        for (var q = 0; q < Math.min(3, e.n); q++) {
          var ph = (t * 0.5 + i * 0.37 + q / 3) % 1;
          plot(g, xy[e.a][0] + (xy[e.b][0] - xy[e.a][0]) * ph, xy[e.a][1] + (xy[e.b][1] - xy[e.a][1]) * ph, '●');
        }
      });
      nodes.forEach(function (n) { var lab = '[' + P.label(n) + ' ' + deg[n] + ']'; text(g, Math.round(xy[n][0] - lab.length / 2), Math.round(xy[n][1]), lab); });
      text(g, 1, 0, P.b.xfers.length + ' token transfers; ● is a token on its way');
      return show(g);
    } };
  }

  // ---------- 4. On Kawara / Hanne Darboven: the date, and a tally ----------
  function tallyGen(P) {
    return { ink: '#ffffff', draw: function (w) {
      var d = P.date, L = [' ' + d.getUTCDate() + ' ' + ['JAN', 'FEB', 'MAR', 'APR', 'MAY', 'JUN', 'JUL', 'AUG', 'SEP', 'OCT', 'NOV', 'DEC'][d.getUTCMonth()] + ' ' + d.getUTCFullYear() +
        '   ' + d.toISOString().slice(11, 19) + ' UTC   block ' + P.b.number, ''];
      P.meth.slice(0, 14).forEach(function (m) {
        var s = '', n = m[1], room = Math.max(10, w - 22);
        for (var i = 0; i < Math.floor(n / 5); i++) s += '┼┼┼┼ ';
        for (i = 0; i < n % 5; i++) s += '│';
        L.push(' ' + pad(m[0], 14) + ' ' + s.slice(0, room) + (s.length > room ? '…' : '') + ' ' + n);
      });
      L.push('', ' ' + P.n + ' transactions happened. I AM STILL ALIVE.');
      return L.join('\n');
    } };
  }

  // ---------- 5. Sol LeWitt: instructions, and the drawing they make ----------
  function lewittText(P) {
    return { draw: function () {
      return [' WALL DRAWING #' + P.b.number, '', ' On a black wall, a point on the', ' top edge for each sender and a', ' point on the bottom edge for each',
        ' receiver.', '', ' For each of the ' + (P.n - P.failed) + ' transactions', ' that succeeded, in the order they', ' were mined, a straight line from', ' its sender to its receiver.',
        '', ' The ' + P.failed + ' that failed are not drawn.', '', ' The drawing may be executed by', ' anyone, on any wall.'].join('\n');
    } };
  }
  function lewittGen(P) {
    var T = clock(), ok = P.tx.filter(function (t) { return t.ok; });
    return { anim: true, draw: function (w, h) {
      var g = blank(w, h), k = Math.min(ok.length, Math.floor((T() % 30) * ok.length / 14));
      for (var i = 0; i < k; i++) {
        var a = pos(ok[i].f, w, 3), b = pos(ok[i].to, w, 4);
        line(g, a, 0, b, h - 1, a === b ? '│' : a < b ? '╲' : '╱');
        plot(g, a, 0, '┬'); g[h - 1][b] = '┴';
      }
      return show(g);
    } };
  }

  // ---------- 6. John Cage: the block as a score with a playhead ----------
  function scoreGen(P, L) {
    var T = clock(), lastCol = -1;
    return { anim: true, ink: '#ffffff', draw: function (w, h) {
      var g = blank(w, h), rows = h - 2, mx = Math.log(1 + Math.max.apply(null, P.tx.map(function (t) { return t.gas; }).concat([1])));
      for (var y = 1; y < rows; y += Math.max(2, Math.floor(rows / 5))) for (var x = 0; x < w; x++) g[y][x] = '─';
      var cols = {};
      P.tx.forEach(function (t) {
        var x = Math.floor(t.i / P.n * w), y = rows - 1 - Math.round(Math.log(1 + t.gas) / mx * (rows - 1));
        plot(g, x, y, !t.ok ? '×' : t.eth >= 1 ? '◉' : t.m ? '●' : '○');
        (cols[x] = cols[x] || []).push(t);
      });
      var col = Math.floor((T() % 12) / 12 * w);
      for (y = 0; y < rows; y++) if (g[y][col] === ' ' || g[y][col] === '─') g[y][col] = '│';
      if (col !== lastCol && cols[col] && L.audio) cols[col].slice(0, 3).forEach(function (t, i) {
        try {
          var ac = L.audio, o = ac.createOscillator(), v = ac.createGain(), at = ac.currentTime + i * 0.03;
          o.type = t.ok ? (t.m ? 'triangle' : 'sine') : 'sawtooth';
          o.frequency.value = 110 * Math.pow(2, Math.log(1 + t.gas) / mx * 4);
          v.gain.setValueAtTime(0.0001, at); v.gain.exponentialRampToValueAtTime(0.08, at + 0.01); v.gain.exponentialRampToValueAtTime(0.0001, at + 0.25);
          o.connect(v); v.connect(ac.destination); o.start(at); o.stop(at + 0.3);
        } catch (e) {}
      });
      lastCol = col;
      text(g, 1, h - 1, 'left to right: the 12 seconds of the block   height: gas used   ○ send  ● contract call  ◉ carries ETH  × failed');
      return show(g);
    } };
  }

  // ---------- 7. Claude Shannon: the hash as 256 bits, and the block's surprise ----------
  function bitsGen(P) {
    var T = clock();
    return { anim: true, ink: '#ffffff', draw: function (w, h) {
      var cw = Math.max(1, Math.floor(w / 16)), chh = Math.max(1, Math.floor(h / 16)), out = [], rowsShown = Math.min(16, Math.floor(T() * 4));
      for (var r = 0; r < 16 && r < rowsShown; r++) {
        var s = '';
        for (var c = 0; c < 16; c++) { var bit = (P.bytes[r * 2 + (c >> 3)] >> (7 - (c & 7))) & 1; for (var q = 0; q < cw; q++) s += bit ? '█' : ' '; }
        for (q = 0; q < chh; q++) out.push(s);
      }
      return out.join('\n');
    } };
  }
  function entropyGen(P) {
    return { draw: function (w) {
      var H = 0, L = [' ' + P.b.hash.slice(0, 34), ' ' + P.b.hash.slice(34), '', ' surprise of each call, in bits', ''];
      P.meth.forEach(function (m) { var p = m[1] / P.n; H -= p * Math.log2(p); });
      P.meth.slice(0, 10).forEach(function (m) {
        var bits = -Math.log2(m[1] / P.n), bar = ''; for (var i = 0; i < Math.round(bits * 2); i++) bar += '▒';
        L.push(' ' + pad(m[0], 13) + ' ' + pad(bar, 16) + ' ' + bits.toFixed(1));
      });
      L.push('', ' the block carries ' + H.toFixed(2) + ' bits per', ' transaction. All transfers would be 0;', ' ' + P.n + ' different calls would be ' + Math.log2(P.n).toFixed(2) + '.');
      return L.join('\n');
    } };
  }

  // ---------- 8. Mondrian: the windows are the chart ----------
  function mondrian(P) {
    var items = P.gas.slice(0, 6).map(function (x) { return { id: x[0], v: x[1] }; }), used = items.reduce(function (s, i) { return s + i.v; }, 0);
    items.push({ id: -1, v: Math.max(1, P.gasTotal - used) });
    return items;
  }
  function slice(items, r, out, depth) {   // slice-and-dice treemap, biggest first
    if (items.length === 1) { out.push(r); return; }
    var total = items.reduce(function (s, i) { return s + i.v; }, 0), f = Math.max(0.18, Math.min(0.82, items[0].v / total));
    if ((depth % 2 === 0) === (r.w >= r.h * 2)) { var w1 = Math.max(16, Math.round(r.w * f)); out.push({ x: r.x, y: r.y, w: w1, h: r.h }); slice(items.slice(1), { x: r.x + w1, y: r.y, w: r.w - w1, h: r.h }, out, depth + 1); }
    else { var h1 = Math.max(5, Math.round(r.h * f)); out.push({ x: r.x, y: r.y, w: r.w, h: h1 }); slice(items.slice(1), { x: r.x, y: r.y + h1, w: r.w, h: r.h - h1 }, out, depth + 1); }
  }
  function fieldGen(P, it, k) {
    var ch = '█▓▒░█▓▒'[k];
    return { title: it.id < 0 ? 'Others' : P.label(it.id), ink: ['#ff5555', '#ffff55', '#5599ff', '#ffffff', '#ff5555', '#5599ff', '#aaaaaa'][k], draw: function (w, h) {
      var g = [], share = Math.round(it.v / P.gasTotal * 100), m = it.id >= 0 && P.methOf[it.id] ? top(P.methOf[it.id], 1)[0][0] : 'everything else';
      for (var y = 0; y < h; y++) g.push(new Array(w + 1).join(ch).split(''));
      var a = ' ' + share + '% of the gas ', b2 = ' ' + m + ' ';
      if (h > 2) { text(g, Math.max(0, Math.floor((w - a.length) / 2)), Math.floor(h / 2) - (h > 3 ? 1 : 0), a); if (h > 3) text(g, Math.max(0, Math.floor((w - b2.length) / 2)), Math.floor(h / 2), b2); }
      return show(g);
    } };
  }

  // ---------- 9. Richter: value as ground motion ----------
  function seismoGen(P) {
    var T = clock();
    return { anim: true, ink: '#ff5555', draw: function (w, h) {
      var g = blank(w, h), mid = Math.floor(h / 2), off = Math.floor(T() * 10), mx = Math.log10(1 + P.big.eth * 1000) || 1;
      for (var x = 0; x < w; x++) {
        var t = P.tx[(off + x) % P.n], amp = Math.round(Math.log10(1 + t.eth * 1000) / mx * (mid - 2)), up = (t.i % 2) ? 1 : -1;
        g[mid][x] = '─';
        for (var y = 1; y <= amp; y++) plot(g, x, mid + up * y, '│');
        if (amp > 0) plot(g, x, mid + up * (amp + 1), up < 0 ? '╷' : '╵');
        if (!t.ok) g[mid][x] = '×';
      }
      text(g, 1, 0, 'each tick is a transaction; height is the ETH it moved (log scale)');
      text(g, 1, h - 1, 'largest shock: ' + P.big.eth + ' ETH, ' + P.label(P.big.f) + ' to ' + P.label(P.big.to) + '   magnitude ' + Math.log10(1 + P.big.eth * 1000).toFixed(1));
      return show(g);
    } };
  }

  // ---------- 10. Burroughs / concrete poetry: a cut-up of the block's own words ----------
  var cutSeq = 0;
  function cutupGen(P) {
    var T = clock(), pool = [], syms = P.b.ents.filter(function (e) { return e[2]; }).map(function (e) { return e[0]; });
    P.meth.forEach(function (m) { words(m[0]).forEach(function (x) { pool.push(x); }); });
    P.b.texts.forEach(function (s) { s.split(/[^A-Za-z]+/).forEach(function (x) { if (x.length > 2) pool.push(x.toLowerCase()); }); });
    if (!pool.length) pool = ['send'];
    if (!syms.length) syms = ['ETH'];
    var k = 0, pk = function (a) { return a[P.bytes[k++ % 32] % a.length]; }, m1 = P.meth[0][0], L = [];
    L.push(pk(pool) + ' ' + pk(pool) + ' ' + pk(pool));
    L.push(pk(syms) + ' to no one');
    L.push(P.meth[0][1] + ' times ' + m1.toLowerCase());
    L.push('the ' + pk(syms) + ' ' + pk(pool) + 's the ' + pk(syms));
    L.push('');
    L.push(pk(pool) + ' / ' + pk(pool) + ' / ' + pk(pool));
    L.push(P.failed ? P.failed + ' did not arrive' : 'everything arrived');
    L.push(Math.round(P.b.full * 100) + '% full of ' + pk(pool));
    L.push('');
    L.push(pk(pool) + ' ' + pk(syms) + ' ' + pk(pool) + ' ' + pk(syms));
    L.push('and ' + P.eth.toFixed(1) + ' ether, moved');
    // Wib and Wob take alternate lines, each led by its speaker's face. The voice (index.html) reads them in turn from
    // root.NanoCut and sets `now`, and the line being spoken is marked with ►.
    var cut = { id: ++cutSeq, lines: [], now: -1, seen: 0, typed: function () { return Math.floor(T() * 22); } }, n = 0, at = 0;
    var rows = L.map(function (l) {
      if (!l) { at += 1; return null; }
      var who = n++ % 2 ? 'wob' : 'wib', row = { who: who, text: l, face: who === 'wob' ? WOB : WIB };
      row.end = at + 3 + row.face.length + l.length; at = row.end + 1;
      cut.lines.push(row); return row;
    });
    root.NanoCut = cut;
    return { anim: true, ink: '#ffff55', draw: function () {
      cut.seen = Date.now();
      var all = rows.map(function (r) { return r ? (cut.lines[cut.now] === r ? ' ► ' : '   ') + r.face + r.text : ''; }).join('\n');
      return '\n' + all.slice(0, cut.typed()) + (Math.floor(T() * 2) % 2 ? '█' : '');
    } };
  }

  // ---------- 11. Wib&Wob (and sometimes Scramble) talk the block through, every line written by the tiny model ----------
  // The model knows thirty everyday topics (rain, rivers, fog...) and writes clean template poems about them; words it
  // has never seen (method names, tokens) make it babble in the same voice; a transaction number makes it count or
  // write window commands. Wob (precision) asks for a poem about the image his table picks for the transaction. Wib
  // (chaos) hands over the raw words and babbles, or takes Wob's line and puts the transaction's own word where the
  // topic was. Scramble, on turns the block hash picks, reads out what the model writes for "tx N method", scrambled.
  // Only the grey header line is not the model's.
  var IMAGE = { transfer: 'rivers', send: 'birds', approve: 'silence', swap: 'the wind', mint: 'spring', burn: 'fire', deposit: 'home',
    withdraw: 'winter', execute: 'time', bridge: 'the sea', claim: 'dawn', stake: 'trees', multicall: 'the city', cancel: 'fog', handle: 'clouds',
    receive: 'the moon', commit: 'stars', fill: 'rain', exit: 'night', unwrap: 'flowers', wrap: 'snow', buy: 'coffee', sell: 'autumn', settle: 'mountains' };
  var KIND = ['a two line poem', 'a haiku', 'a short poem', 'a verse', 'a few lines', 'a three line poem'];
  var WOB = '༼つ⚆‿◕‿◕༽つ ', WIB = '༼つ◕‿◕‿⚆༽つ ', CAT = '/ᐠ｡ﻌ｡ᐟ\\   ';
  var SPARE = ['stars', 'clouds', 'dreams', 'time', 'cats', 'the sun', 'summer', 'love', 'the forest'];
  function said(prog) { var m = /"\s(.*?)\s"/.exec(prog || ''); return m ? m[1].split(' / ').map(function (s) { return s.trim(); }).filter(Boolean) : []; }
  function scramble(s, seed) {
    return s.split(' ').map(function (w, i) { var a = w.split(''); for (var k = a.length - 1; k > 0; k--) { var j = pos(seed + i * 7 + k, k + 1, 9); var t = a[k]; a[k] = a[j]; a[j] = t; } return a.join(''); }).join(' ');
  }
  function clip(s, n) { var w = s.split(' '); return w.length > n ? w.slice(0, n).join(' ') + ' …' : s; }
  function talkGen(P, L) {
    var T = clock(), lines = [], seenM = {}, picks = [], memo = {};
    function ask(q) { if (!(q in memo)) memo[q] = L.model ? L.model.program(q) : ''; return memo[q]; }
    P.tx.forEach(function (t) { var k = t.m || 'send'; if (!seenM[k] && picks.length < 16) { seenM[k] = 1; picks.push(t); } });
    var turn = 0;
    function next() {
      var t = picks[turn % picks.length], m = t.m || 'send', ws = words(m), key = ws[0] || 'send', b = P.bytes[(turn * 3) % 32];
      var img = !t.ok ? 'fog' : t.eth >= 1 ? 'the sea' : IMAGE[key] || SPARE[pos(t.i, SPARE.length, 11)];
      var raw = ws.join(' ') || (/^0x/.test(m) ? m : 'ether'), topicWord = img.replace(/^the /, '');
      lines.push({ c: 'h', s: 'tx ' + t.i + '  ' + P.label(t.f) + (t.m ? ' → ' + m + ' @ ' + P.label(t.to) : ' → ' + t.eth + ' ETH → ' + P.label(t.to)) + (t.ok ? '' : '  ✗ failed') });
      var wob = said(ask('write ' + KIND[b % KIND.length] + ' about ' + img + ' in a text editor'));
      var wl = wob[turn % Math.max(1, wob.length)] || '...';
      lines.push({ c: 'o', s: WOB + (b % 7 === 1 ? scramble(wl, turn) : wl) });
      var bl;
      if (b % 3 !== 0 && wl.indexOf(topicWord) >= 0) bl = wl.split(topicWord).join(raw);   // echo: the raw word in Wob's line
      else bl = clip(said(ask('write ' + KIND[(b >> 3) % 3] + ' about ' + raw + ' in a text editor')).join(' '), 10);
      if (!bl) bl = wl.indexOf(topicWord) >= 0 ? wl.split(topicWord).join(raw) : raw + ' ' + wl;
      lines.push({ c: 'i', s: WIB + (b % 5 === 2 ? scramble(bl, turn + 1) : bl) });
      if (b % 4 === 3) {
        var p = ask('write tx ' + t.i + ' ' + raw + ' in a text editor'), cat = said(p).join(' ') || p.replace(/^open \$a text_editor ; /, '');
        lines.push({ c: 'c', s: CAT + scramble(clip(cat, 9), turn + 2) });
      }
      lines.push({ c: '', s: '' });
      if (!seenI[img]) { seenI[img] = 1; spoken.push(img); }
      turn++;
    }
    // A long line wraps under its own text, so the feed can be a narrow column beside the pictures.
    function wrap(l, w) {
      if (l.length <= w) return [l];
      var out = [], cur = '', pad = '            ';
      l.split(' ').forEach(function (word) {
        if (cur && (cur + ' ' + word).length > w) { out.push(cur); cur = pad + word; }
        else cur = cur ? cur + ' ' + word : word;
      });
      if (cur) out.push(cur);
      return out;
    }
    var seenI = {}, spoken = [];
    return { anim: true, spoken: spoken, over: function () { return turn >= picks.length; }, draw: function (w, h) {
      while (turn < Math.min(picks.length, 1 + Math.floor(T() / 3))) next();
      var shown = Math.floor(T() * 40), vis = [], used = 0;
      for (var i = 0; i < lines.length && used < shown; i++) {
        wrap(lines[i].s.slice(0, shown - used), w - 2).forEach(function (x) { vis.push(x); });
        used += lines[i].s.length + 1;
      }
      return vis.slice(-Math.max(1, h)).map(function (l) { return ' ' + l; }).join('\n');
    } };
  }
  // Each picture word the talk reaches gets a window of its own, opened by the model, in a loose cluster to the right
  // of the feed. A word with an artwork (pictures.js: a primer, or a jgs piece with its signature and "(jgs)" title)
  // shows the drawing; any other word is written in big letters.
  var INKS = ['#55ffff', '#ffff55', '#ff55ff', '#55ff55', '#ffffff', '#ff5555', '#5555ff'];
  function talkSteps(P, d, combo) {
    var gen = talkGen(P, L), T = clock(), cw = Math.max(34, Math.min(62, Math.floor(d.W * 0.27)));
    if (d.W < 70) cw = Math.floor(d.W / 2);
    var x0 = cw, RW = d.W - cw, ncol = Math.max(1, Math.floor(RW / 46)), cellW = Math.floor(RW / ncol), nrow = Math.max(1, Math.min(Math.floor(d.H / 9), Math.ceil((combo ? 16 : 10) / ncol))), rowH = Math.floor(d.H / nrow);
    var pk = root.NanoArt && root.NanoArt.picker(false), extra = [], seenX = {};
    // The combination also draws from the block's own words (the cut-up's material): each one with an artwork gets a window.
    if (combo && pk) {
      P.meth.forEach(function (m) { words(m[0]).forEach(function (w) { w = w.toLowerCase(); if (w.length > 2 && !seenX[w] && pk.has(w)) { seenX[w] = 1; extra.push(w); } }); });
      P.b.ents.forEach(function (e) { var w = String(e[0]).toLowerCase(); if (e[2] && /^[a-z]{3,}$/.test(w) && !seenX[w] && pk.has(w)) { seenX[w] = 1; extra.push(w); } });
      extra = extra.slice(0, 9);
    }
    var ch = combo ? Math.max(8, Math.floor(d.H * 0.62)) : d.H;
    var open = combo ? [{ say: 'open a text editor called Chat' }, { say: 'open a text editor called Cutup' }, { bind: [gen, cutupGen(P)], rects: [{ x: 0, y: 0, w: cw, h: ch }, { x: 0, y: ch, w: cw, h: d.H - ch }] }]
      : [{ say: 'open a text editor called Chat' }, { bind: [gen], rects: [{ x: 0, y: 0, w: cw, h: d.H }] }];
    return open.concat([
      { live: async function (c) {
        var done = 0, nmiss = 0, usedArt = new Set(), queue = [], ns = 0, nx = 0;
        while (c.alive()) {
          while (ns < gen.spoken.length) queue.push(gen.spoken[ns++]);
          while (nx < extra.length && T() > 2 + nx * 4) queue.push(extra[nx++]);
          if (done >= queue.length) { if (gen.over() && nx >= extra.length) break; await c.sleep(250); continue; }
          var word = queue[done].split(' ').pop(), cap = word[0].toUpperCase() + word.slice(1), piece = pk && pk.has(word) ? pk.pick(word, usedArt) : null, art = piece && piece.art;
          if (piece) usedArt.add(piece.id);
          var hw = word.split('').reduce(function (n, ch2) { return n * 31 + ch2.charCodeAt(0) | 0; }, 7) >>> 0;
          // a word with an artwork goes to the model as "show me a <word>": its picture statement opens the window with the art
          // a word without one: two times in three a random Wib&Wob primer or jgs piece, else the word in big letters
          var miss = nmiss++ % 3, ask = art ? 'show me a ' + word : miss === 1 ? 'show a random primer' : miss === 2 ? 'show a random picture' : '';
          var ids = ask ? await c.say(ask) : [], byModel = ids.length > 0;
          if (!byModel) ids = await c.say(art ? 'open a text editor called ' + cap : 'write ' + word.toUpperCase() + ' in big letters in a text editor titled ' + cap);
          if (byModel && ids[0] && c.alive()) {
            var ms = c.size(ids[0]), mw = Math.min(ms.w, RW), mh = Math.min(ms.h, d.H), mc = done % ncol, mr = Math.floor(done / ncol) % nrow, ml = Math.floor(done / (ncol * nrow));
            c.place(ids[0], { x: Math.max(x0, Math.min(d.W - mw, x0 + mc * cellW + pos(hw, Math.max(1, cellW - mw + 6), 3) + ml * 5)),
              y: Math.max(0, Math.min(d.H - mh, mr * rowH + pos(hw, Math.max(1, rowH - mh), 5) + ml * 4)), w: mw, h: mh }, null, INKS[done % INKS.length]);
          } else if (ids[0] && c.alive()) {
            var size = { w: Math.min(c.size(ids[0]).w, word.length * 9 + 6), h: Math.min(c.size(ids[0]).h, 9) }, lap = Math.floor(done / (ncol * nrow));
            if (art) { var al = art.split('\n'); size = { w: Math.min(RW, 2 + Math.max.apply(null, al.map(function (s) { return s.length; }))), h: Math.min(d.H, 2 + al.length) }; }
            var ww = Math.min(size.w, RW), hh = Math.min(size.h, d.H), col = done % ncol, row = Math.floor(done / ncol) % nrow;
            var x = x0 + col * cellW + pos(hw, Math.max(1, cellW - ww + 6), 3) + lap * 5, y = row * rowH + pos(hw, Math.max(1, rowH - hh), 5) + lap * 4;
            c.place(ids[0], { x: Math.max(x0, Math.min(d.W - ww, x)), y: Math.max(0, Math.min(d.H - hh, y)), w: ww, h: hh },
              art ? { ink: INKS[done % INKS.length], title: cap + (piece.kind === 'jgs' ? ': ' + piece.title + ' (jgs)' : ''), draw: (function (a) { return function () { return a; }; })(art) } : null, INKS[done % INKS.length]);
          }
          done++;
        }
      } }]);
  }

  // ---------- the lenses ----------
  var L = { audio: null, model: null, prep: prep };
  L.list = [
    { id: 'conway', name: 'Cells', by: 'John Conway', blurb: 'Every transaction lands in a Game of Life. Plain sends are blinkers, contract calls are gliders, big ETH transfers bloom, failures leave a ×.',
      steps: function (P, d) { return [{ say: 'open a life window' }, { say: FACTS }, { bind: [lifeGen(P), facts(P)], rects: withFacts(d) }]; } },
    { id: 'kepler', name: 'Orrery', by: 'Johannes Kepler', blurb: 'The three busiest contracts are suns. Each caller is a planet; a higher tip is a faster orbit.',
      steps: function (P, d) { return [{ say: 'open an orbit window' }, { say: FACTS }, { bind: [orreryGen(P), facts(P)], rects: withFacts(d) }]; } },
    { id: 'moreno', name: 'Sociogram', by: 'Jacob Moreno', blurb: 'Who sent tokens to whom: the ten most connected addresses, with tokens travelling the lines between them.',
      steps: function (P, d) { return [{ say: 'open a paint window' }, { say: FACTS }, { bind: [socioGen(P), facts(P)], rects: withFacts(d) }]; } },
    { id: 'kawara', name: 'Today', by: 'On Kawara and Hanne Darboven', blurb: 'The month in big letters and a hand tally of everything that happened in twelve seconds.',
      steps: function (P, d) {
        var mon = ['JANUARY', 'FEBRUARY', 'MARCH', 'APRIL', 'MAY', 'JUNE', 'JULY', 'AUGUST', 'SEPTEMBER', 'OCTOBER', 'NOVEMBER', 'DECEMBER'][P.date.getUTCMonth()], h1 = Math.min(10, Math.floor(d.H / 3));
        return [{ say: 'write ' + mon + ' in big letters in a text editor titled Today' }, { say: 'open a text editor called Tally' },
          { bind: [null, tallyGen(P)], rects: [{ x: 0, y: 0, w: d.W, h: h1 }, { x: 0, y: h1, w: d.W, h: d.H - h1 }] }];
      } },
    { id: 'lewitt', name: 'Wall drawing', by: 'Sol LeWitt', blurb: 'The block as a set of instructions, and the drawing those instructions make: one line per transaction, sender to receiver.',
      steps: function (P, d) { var fw = Math.min(40, Math.floor(d.W / 3)); return [{ say: 'open a paint window' }, { say: 'open a text editor called Instructions' },
        { bind: [lewittGen(P), lewittText(P)], rects: [{ x: fw, y: 0, w: d.W - fw, h: d.H }, { x: 0, y: 0, w: fw, h: d.H }] }]; } },
    { id: 'cage', name: 'Score', by: 'John Cage', blurb: 'The block as a graphic score. A playhead crosses its twelve seconds and each transaction sounds: pitch is gas, failures rasp.',
      steps: function (P, d) { var h2 = Math.min(9, Math.floor(d.H / 3)); return [{ say: 'open a paint window' }, { say: 'write ' + (words(P.meth[0][0])[0] || 'send').toUpperCase() + ' in big letters in a text editor titled Loudest' },
        { bind: [scoreGen(P, L), null], rects: [{ x: 0, y: 0, w: d.W, h: d.H - h2 }, { x: 0, y: d.H - h2, w: d.W, h: h2 }] }]; } },
    { id: 'shannon', name: 'Signal', by: 'Claude Shannon', blurb: 'The block hash is exactly 256 bits: a 16 by 16 picture nobody chose. Beside it, how surprising each call was.',
      steps: function (P, d) { var bw = Math.min(d.W - 44, 2 + 16 * Math.max(2, Math.floor((d.H - 2) / 16) * 2)); return [{ say: 'open a test pattern window' }, { say: 'open a text editor called Entropy' },
        { bind: [bitsGen(P), entropyGen(P)], rects: [{ x: 0, y: 0, w: bw, h: d.H }, { x: bw, y: 0, w: d.W - bw, h: d.H }] }]; } },
    { id: 'mondrian', name: 'Composition', by: 'Piet Mondrian', blurb: 'No chart inside a window: the windows are the chart. Each contract gets a window as large as its share of the gas.',
      steps: function (P, d) {
        var items = mondrian(P), rects = [], st = items.map(function (it) {
          var nm = it.id < 0 ? 'Others' : P.named(it.id) ? P.label(it.id).replace(/[^A-Za-z0-9]/g, '') : '';
          return { say: nm ? 'open a text editor called ' + nm : 'open a text editor' };
        });
        slice(items, { x: 0, y: 0, w: d.W, h: d.H }, rects, 0);
        return st.concat([{ bind: items.map(function (it, k) { return fieldGen(P, it, k); }), rects: rects }]);
      } },
    { id: 'richter', name: 'Seismograph', by: 'Charles Richter', blurb: 'Value as ground motion. The trace scrolls through the block; most transactions are tremors and a few are earthquakes.',
      steps: function (P, d) { return [{ say: 'open a paint window' }, { say: FACTS }, { bind: [seismoGen(P), facts(P)], rects: withFacts(d) }]; } },
    { id: 'burroughs', name: 'Cut-up', by: 'William Burroughs', blurb: 'A poem typed out from the block\'s own words: method names, token symbols, and anything people wrote into their transactions.',
      steps: function (P, d) { var w1 = Math.min(d.W, 64), h1 = Math.min(d.H, 16); return [{ say: 'open a text editor called Cutup' }, { say: 'open a gradient window' },
        { bind: [cutupGen(P), null], rects: [{ x: Math.floor((d.W - w1) / 2), y: Math.floor((d.H - h1) / 2), w: w1, h: h1 }, { x: 0, y: 0, w: d.W, h: d.H }], front: 0 }]; } }
    , { id: 'talk', name: 'Conversation', by: 'Wib&Wob', blurb: 'Every line is the tiny model\'s. Wob asks it for a poem about the image each transaction suggests; Wib hands it the raw method names and it babbles, or puts them into Wob\'s line. Scramble cuts in on some turns, scrambled. Each image they reach opens a window of its own.',
      steps: function (P, d) { return talkSteps(P, d, false); } }
    , { id: 'seance', name: 'All together', by: 'Burroughs, Wib&Wob', blurb: 'The cut-up poem, the conversation, and a window for every picture their words call up: the talk\'s images and the block\'s own method and token names.',
      steps: function (P, d) { return talkSteps(P, d, true); } }
  ];
  root.NanoLenses = L;
})(typeof window !== 'undefined' ? window : this);
