// Cabinet: a shelf of wire cubes (after heartbeat output/cabinet-2026-12-11/cabinet.py) built from an Ethereum block.
// The block hash seeds the lattice (column heights, which boxes join). The block's own words (method names, token
// symbols, calldata text) go to the nano WibWob-DOS model one per box as "show me a <word>" or "a primer about <word>";
// the model's program (picture/primer $a " word ") chooses the kind and the word, and the art catalogue (art.js:
// Wib&Wob primers and Joan G. Stark's pieces) supplies the drawing that fits the box. Four panels report the block.
// NanoCabinet.build(block, model) returns {grid: [[ch, cls]...], boxes: [...], W, H}.
(function (root) {
  var NC = 4, NS = 6, PW = 27, PH = 15, DX = 3, OX = 7, SKY = 4;
  var W = OX * 2 + NC * PW + DX, BASE = SKY + NS * PH + DX, H = BASE + 4;
  var SHAPES = { hall: [2, 3], block: [2, 2], wide: [2, 1], tall: [1, 2], single: [1, 1] };
  var BIG = ['isometric1', 'isometric2', 'isometric3', 'isometric4', 'larry3d', '3d_diagonal', 'univers', 'colossal',
    'impossible', 'poison', '3-d', 'henry_3d', 'epic', 'georgia11'];
  var NUMERAL = ['larry3d', 'colossal', 'epic', 'poison', 'georgia11', '3-d', 'henry_3d', 'nancyj', 'starwars', 'univers'];
  var WORDS = ['WIB', 'WOB', 'KEPT', 'FED', 'ONCE', 'SOON', 'FOUND', 'LENT', 'AIR', 'NOW', 'HERE', 'ALL', 'W&W', 'YES'];

  function rng(hex) {   // mulberry32 seeded from the block hash
    var a = parseInt(String(hex || '0x1').slice(2, 10), 16) >>> 0 || 1;
    function r() { a = (a + 0x6D2B79F5) >>> 0; var t = a; t = Math.imul(t ^ (t >>> 15), t | 1); t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; }
    r.int = function (lo, hi) { return lo + Math.floor(r() * (hi - lo + 1)); };
    r.pick = function (xs) { return xs[Math.floor(r() * xs.length)]; };
    r.sample = function (xs, k) { var c = xs.slice(), o = []; while (o.length < k && c.length) o.push(c.splice(Math.floor(r() * c.length), 1)[0]); return o; };
    return r;
  }

  // ---------- figlet (as desk.js) ----------
  function figlet(text, fontName) {
    var F = root.FIGFONTS && root.FIGFONTS[fontName];
    if (!F) return null;
    var out = [], r;
    for (r = 0; r < F.h; r++) out.push('');
    String(text).split('').forEach(function (ch) {
      var g = F.c[ch] || F.c['?'] || F.c[' '];
      var gw = Math.max.apply(null, g.map(function (s) { return s.length; })), shift = gw;
      for (r = 0; r < F.h; r++) {
        var line = out[r], trail = line.length - line.replace(/ +$/, '').length;
        var lead = (g[r] || '').length - (g[r] || '').replace(/^ +/, '').length;
        if ((g[r] || '').trim() === '') lead = gw;
        shift = Math.min(shift, trail + lead);
      }
      if (out[0].length === 0) shift = 0;
      for (r = 0; r < F.h; r++) {
        var base = out[r], gl = (g[r] || '');
        while (gl.length < gw) gl += ' ';
        var start = base.length - shift, res = base.slice(0, Math.max(0, start)).split('');
        for (var k = 0; k < gw; k++) { var pos = start + k, prev = pos < base.length ? base[pos] : ' ', c = gl[k]; res[pos] = c !== ' ' ? c : prev; }
        for (var q = 0; q < res.length; q++) if (res[q] === undefined) res[q] = ' ';
        out[r] = res.join('');
      }
    });
    return clean(out);
  }
  function clean(L) {
    L = L.map(function (l) { return l.replace(/\s+$/, ''); });
    while (L.length && !L[0].trim()) L.shift();
    while (L.length && !L[L.length - 1].trim()) L.pop();
    var ind = Math.min.apply(null, L.filter(function (l) { return l.trim(); }).map(function (l) { return l.length - l.replace(/^ +/, '').length; }).concat([99]));
    return L.map(function (l) { return l.slice(ind); });
  }
  function dims(L) { return [Math.max.apply(null, L.map(function (l) { return l.length; }).concat([0])), L.length]; }
  function stacked(word, font) {
    var rows = word.replace(/ /g, '').split('').map(function (ch) { return figlet(ch, font); });
    if (rows.some(function (x) { return !x || !x.length; })) return null;
    var w = Math.max.apply(null, rows.map(function (x) { return dims(x)[0]; }));
    var out = [];
    rows.forEach(function (x) { var p = Math.floor((w - dims(x)[0]) / 2); x.forEach(function (l) { out.push((' '.repeat(p) + l).replace(/\s+$/, '')); }); });
    return out;
  }
  function fitFiglet(rnd, words, fonts, w, h, stack) {
    var best = [];
    words.forEach(function (word) {
      fonts.forEach(function (font) {
        [figlet(word, font)].concat(stack && word.length > 1 ? [stacked(word, font)] : []).forEach(function (L) {
          if (!L || !L.length) return;
          var d = dims(L);
          if (d[0] <= w && d[1] <= h) best.push({ area: d[0] * d[1], word: word, font: font, L: L });
        });
      });
    });
    if (!best.length) return null;
    best.sort(function (a, b) { return b.area - a.area; });
    return rnd.pick(best.slice(0, 5));
  }

  // ---------- art catalogue ----------
  var cat = null, index = null;
  function catalogue() {
    if (cat || !root.NANO_ART) return cat;
    cat = root.NANO_ART.pieces.map(function (e) {
      var L = clean(String(e.art).split('\n')), d = dims(L);
      return { id: e.id, kind: e.kind, name: e.name, title: e.title, words: e.words, L: L, w: d[0], h: d[1] };
    });
    index = {};
    cat.forEach(function (e, i) { e.words.forEach(function (w) { (index[w] = index[w] || []).push(i); }); });
    return cat;
  }
  // The drawing for a box: matched to the model's word where the catalogue has one that fits, in the model's kind
  // where possible (primer -> a Wib&Wob primer); otherwise any piece of that kind that fills the box well.
  function choose(rnd, word, kind, iw, ih, used, lo) {
    catalogue();
    function fits(e) { return !used.has(e.id) && e.w <= iw && e.h <= ih; }
    function fill(e) { return Math.min(e.w / iw, 1) * Math.min(e.h / ih, 1); }
    var ws = [word]; if (word.length > 3 && /s$/.test(word)) ws.push(word.slice(0, -1));
    var hits = [];
    ws.forEach(function (w) { (index[w] || []).forEach(function (i) { if (fits(cat[i])) hits.push(cat[i]); }); });
    var tries = [
      hits.filter(function (e) { return e.kind === kind && fill(e) >= lo * 0.5; }),
      hits.filter(function (e) { return fill(e) >= lo * 0.5; }),
      cat.filter(function (e) { return e.kind === kind && fits(e) && fill(e) >= lo; }),
      cat.filter(function (e) { return fits(e) && fill(e) >= lo; }),
      cat.filter(fits)
    ];
    for (var t = 0; t < tries.length; t++) {
      if (!tries[t].length) continue;
      var good = tries[t].sort(function (a, b) { return fill(b) - fill(a); }).slice(0, t < 2 ? 4 : 12);
      return { e: rnd.pick(good), matched: t < 2 };
    }
    return null;
  }

  // ---------- block words ----------
  function split(s) { return String(s || '').replace(/([a-z])([A-Z])/g, '$1 $2').split(/[^A-Za-z]+/).map(function (w) { return w.toLowerCase(); }); }
  var STOP = new Set(['the', 'and', 'for', 'with', 'from', 'out', 'set', 'get', 'all', 'via', 'tokens', 'token', 'exact', 'input', 'eth', 'uniswap', 'hum', 'proof', 'root', 'ops']);
  function blockWords(b) {
    var count = {}, order = [];
    function add(w, n) { if (w.length < 3 || STOP.has(w)) return; if (!(w in count)) { count[w] = 0; order.push(w); } count[w] += n || 1; }
    (b.txs || []).forEach(function (t) { split(Array.isArray(t) ? t[5] : t.method).forEach(function (w) { add(w); }); });
    (b.ents || []).forEach(function (e) { if (e[2] && /^[A-Za-z]{3,}$/.test(e[0])) add(e[0].toLowerCase(), 2); });
    (b.texts || []).forEach(function (s) { split(s).forEach(function (w) { add(w); }); });
    catalogue();
    var known = order.filter(function (w) { return index[w] || index[w.replace(/s$/, '')]; });
    var rest = order.filter(function (w) { return known.indexOf(w) < 0; });
    known.sort(function (a, b) { return count[b] - count[a]; });
    return { words: known.concat(rest), count: count };
  }
  function methodCounts(b) {
    var m = {};
    (b.txs || []).forEach(function (t) { var k = (Array.isArray(t) ? t[5] : t.method) || 'transfer(eth)'; m[k] = (m[k] || 0) + 1; });
    return Object.keys(m).map(function (k) { return [k, m[k]]; }).sort(function (a, b) { return b[1] - a[1]; });
  }


  // ---------- monitors: what each box's transaction did, and which monitor a block picks ----------
  var KINDS = { xf: 'transfer', sw: 'swap', ap: 'approve', mi: 'mint/deposit', bu: 'burn/withdraw', sd: 'ETH send', fl: 'failed', ot: 'other' };
  function txm(t) { return (Array.isArray(t) ? t[5] : t.method) || ''; }
  function kindOf(t) {
    if (!t) return 'ot';
    if (Array.isArray(t) && t[6] === 0) return 'fl';
    var m = txm(t).toLowerCase();
    if (!m) return (Array.isArray(t) ? t[2] : t.value) > 0 ? 'sd' : 'ot';
    if (/swap|trade|exactinput|exactoutput/.test(m)) return 'sw';
    if (/approve|permit/.test(m)) return 'ap';
    if (/transfer/.test(m)) return 'xf';
    if (/mint|deposit|stake|supply|claim/.test(m)) return 'mi';
    if (/burn|withdraw|redeem|unstake/.test(m)) return 'bu';
    return 'ot';
  }
  // Auto: how full the block is picks the monitor
  var MONITORS = ['dos', 'mono', 'amber', 'green', 'ega'];
  var AUTO = [[0.35, 'mono'], [0.55, 'green'], [0.75, 'dos'], [0.88, 'amber'], [9, 'ega']];
  function autoMonitor(b) { var f = b.full || 0; for (var i = 0; i < AUTO.length; i++) if (f < AUTO[i][0]) return AUTO[i][1]; return 'ega'; }
  function autoRule() { return 'Auto: gas <35% Mono · <55% Green · <75% DOS · <88% Amber · else EGA'; }
  // one transaction per box: the first unused tx whose method (or token, or text) gave the box its word
  function fitsWord(b, t, w) {   // the tx's method, or the token it called, is the word
    if (split(txm(t)).indexOf(w) >= 0) return true;
    if (!Array.isArray(t)) return false;
    var ents = b.ents || [];
    return [t[0], t[1]].some(function (i) { return ents[i] && ents[i][2] && String(ents[i][0]).toLowerCase() === w; });
  }
  function countWord(b, w) { return (b.txs || []).filter(function (t) { return fitsWord(b, t, w); }).length; }
  function assignTxs(b, rows) {
    var txs = b.txs || [], used = new Set(), tips = txs.map(function (t) { return Array.isArray(t) ? t[4] : (t.tip || 0); }).sort(function (a, c) { return a - c; });
    var med = tips.length ? tips[Math.floor(tips.length / 2)] : 0;
    function fits(t, w) { return fitsWord(b, t, w); }
    rows.forEach(function (row) { if (row.ti >= 0) used.add(row.ti); });
    var next = 0;
    rows.forEach(function (row) {
      var ti = -1, i;
      if ('ti' in row) ti = row.ti;
      else if (row.word) for (i = 0; i < txs.length; i++) if (!used.has(i) && fits(txs[i], row.word)) { ti = i; break; }
      if (ti < 0 && !('ti' in row)) { while (next < txs.length && used.has(next)) next++; if (next < txs.length) ti = next; }
      if (ti >= 0) used.add(ti);
      var t = txs[ti];
      row.ti = ti; row.kind = row.holds && /^panel/.test(row.holds) ? 'pn' : kindOf(t);
      row.hi = !!t && (Array.isArray(t) ? t[4] : (t.tip || 0)) > med;
    });
  }
  function tones(r) { var o = {}; r.rows.forEach(function (row) { o[row.no] = row.kind + (row.hi ? ' hi' : ''); }); o[r.steps] = 'rf'; return o; }

  // ---------- lattice ----------
  function layout(rnd) {
    var hs;
    do { hs = []; for (var c = 0; c < NC; c++) hs.push(rnd.int(3, 6)); } while (new Set(hs).size < 2 || Math.max.apply(null, hs) !== 6);
    var free = new Set(), boxes = [];
    for (c = 0; c < NC; c++) for (var l = 0; l < hs[c]; l++) free.add(c + ',' + l);
    function fitsAt(c, l, w, h) { for (var i = 0; i < w; i++) for (var j = 0; j < h; j++) if (!free.has((c + i) + ',' + (l + j))) return false; return true; }
    function take(shape) {
      var w = SHAPES[shape][0], h = SHAPES[shape][1];
      for (var t = 0; t < 60; t++) {
        var c = rnd.int(0, NC - w), l = rnd.int(0, NS - h);
        if (fitsAt(c, l, w, h)) {
          for (var i = 0; i < w; i++) for (var j = 0; j < h; j++) free.delete((c + i) + ',' + (l + j));
          boxes.push([c, l, w, h, shape]); return;
        }
      }
    }
    var plan = (rnd() < 0.45 ? ['hall'] : []).concat(rnd() < 0.4 ? ['block'] : []);
    for (var k = rnd.int(1, 2); k; k--) plan.push('wide');
    for (k = rnd.int(1, 2); k; k--) plan.push('tall');
    plan.forEach(take);
    Array.from(free).map(function (s) { return s.split(',').map(Number); }).sort(function (a, b) { return a[0] - b[0] || a[1] - b[1]; })
      .forEach(function (p) { boxes.push([p[0], p[1], 1, 1, 'single']); });
    boxes.sort(function (a, b) { return (b[1] + b[3]) - (a[1] + a[3]) || a[0] - b[0]; });
    return { hs: hs, boxes: boxes };
  }

  // ---------- canvas with depth ----------
  function Sheet() {
    this.ch = []; this.z = []; this.cls = []; this.g = []; this.cur = 0;   // g: the step (box number) that drew each cell
    for (var y = 0; y < H; y++) { this.ch.push(new Array(W).fill(' ')); this.z.push(new Array(W).fill(-1)); this.cls.push(new Array(W).fill('')); this.g.push(new Array(W).fill(0)); }
  }
  Sheet.prototype.put = function (x, y, c, z, cls) {
    if (x < 0 || y < 0 || x >= W || y >= H || z < this.z[y][x]) return;
    this.ch[y][x] = c; this.z[y][x] = z; this.cls[y][x] = cls; this.g[y][x] = this.cur;
  };
  // Lines drawn solid across each row (spaces between the first and last mark hide the wire behind).
  Sheet.prototype.place = function (L, x, y, z, cls) {
    var self = this;
    L.forEach(function (l, j) {
      var a = l.length - l.replace(/^ +/, '').length, b = l.replace(/ +$/, '').length;
      for (var i = a; i < b; i++) self.put(x + i, y + j, l[i], z, cls);
    });
  };
  Sheet.prototype.box = function (L, x, y, z, cls) {   // solid rectangle (panels)
    var d = dims(L), self = this;
    for (var j = 0; j < d[1]; j++) for (var i = 0; i < d[0]; i++) self.put(x + i, y + j, L[j][i] || ' ', z, cls);
  };

  function cube(S, c, l, w, h, n) {
    var x0 = OX + c * PW, x1 = OX + (c + w) * PW, yb = BASE - l * PH, yt = BASE - (l + h) * PH, x, y, zb = 1 + l * 0.01 + c * 0.001, zf = 9 + l * 0.01 + c * 0.001;
    for (x = x0; x <= x1; x++) { S.put(x + DX, yb - DX, '┈', zb, 'wb'); S.put(x + DX, yt - DX, '┈', zb, 'wb'); S.put(x, yb, '┈', zf, 'wf'); S.put(x, yt, '┈', zf, 'wf'); }
    for (y = yt; y <= yb; y++) { S.put(x0 + DX, y - DX, '┊', zb, 'wb'); S.put(x1 + DX, y - DX, '┊', zb, 'wb'); S.put(x0, y, '┊', zf, 'wf'); S.put(x1, y, '┊', zf, 'wf'); }
    [x0, x1].forEach(function (cx) {
      [yt, yb].forEach(function (cy) {
        for (var k = 1; k < DX; k++) S.put(cx + k, cy - k, '╱', zb, 'wb');
        S.put(cx + DX, cy - DX, '+', zb, 'wb'); S.put(cx, cy, '+', zf, 'wf');
      });
    });
    (' ' + (n < 10 ? '0' : '') + n + ' ').split('').forEach(function (ch, i) { S.put(x0 + 2 + i, yb, ch, zf, 'no'); });
    return [x0, x1, yt, yb, [x0 + 2, yb, x1 - x0 - 3, zf]];
  }

  function frame(title, body, w, style) {
    var s = style === 'double' ? '═║╔╗╚╝' : '─│┌┐└┘';
    var top = (s[2] + s[0] + (title || '') + s[0].repeat(w)).slice(0, w - 1) + s[3];
    return [top].concat(body.map(function (l) { return s[1] + (l + ' '.repeat(w)).slice(0, w - 2) + s[1]; }), [s[4] + s[0].repeat(w - 2) + s[5]]);
  }
  function pad(s, n) { s = String(s); return s.length >= n ? s.slice(0, n) : ' '.repeat(n - s.length) + s; }
  function rpad(s, n) { s = String(s); return (s + ' '.repeat(n)).slice(0, n); }
  function utc(t) { var d = new Date(t * 1000); return d.toISOString().slice(11, 16); }

  // ---------- chain facts: specimen tags, wallet creatures, screens on house drawings ----------
  function shortHash(h) { h = String(h || ''); return h.length > 10 ? h.slice(0, 6) + '…' + h.slice(-2) : h; }
  function shortAddr(a) { a = String(a || ''); return a.length > 12 ? a.slice(0, 6) + '…' + a.slice(-4) : a; }
  function ethStr(v) { v = v || 0; return v >= 100 ? v.toFixed(0) : v >= 1 ? v.toFixed(2) : v.toFixed(4); }
  function methodName(t) { if (!t) return ''; var m = txm(t); return m || ((Array.isArray(t) ? t[2] : 0) > 0 ? 'send ETH' : 'call'); }
  // the tag on a box's lower edge and in the box list: number, tx hash, method, value
  function tagParts(b, row) {
    var t = (b.txs || [])[row.ti], o = { no: row.no ? (row.no < 10 ? '0' : '') + row.no : 'roof' };
    if (t) {
      o.hash = b.txh ? b.txh[row.ti] : '';
      o.eth = Array.isArray(t) && t[2] ? ethStr(t[2]) + ' ETH' : '';
      o.method = txm(t) || (o.eth ? '' : 'call');
      if (row.pat) { o.method = row.pat.why; o.eth = 'pattern from ' + row.pat.from; }
    }
    return o;
  }
  function tagText(o, room) {
    var parts = [o.no].concat(o.hash ? [shortHash(o.hash)] : [], o.method ? [o.method] : [], o.eth ? [o.eth] : []), out = '';
    for (var i = 0; i < parts.length; i++) {
      var sep = out ? (i > 1 ? ' · ' : ' ') : '', left = room - 2 - out.length - sep.length, w = parts[i];
      if (w.length > left) { if (i >= 2 && left >= 5) out += sep + w.slice(0, left - 1) + '…'; break; }
      out += sep + w;
    }
    return ' ' + out + ' ';
  }
  // A wallet drawn from its own address: twenty bytes pick head, eyes, mouth, a mirrored body and feet.
  var TOPS = ['  /\\ /\\  ', '  .---.  ', '   \\|/   ', '  _n_n_  ', '  .-^-.  ', '  o   o  ', '  _____  ', '  ~~~~~  '];
  var SIDES = ['()', '[]', '{}', '<>', '||', '()', '[]', '{}'];
  var EYES = 'oO@*^-.0x+';
  var MOUTH = '_vwo-~=u';
  var FILL = ' .:+*#%=';
  var FEET = [' _/   \\_ ', '  /   \\  ', '  || ||  ', '  ^^ ^^  ', '  d   b  ', ' (_) (_) ', '  /\\ /\\  ', '  ][ ][  '];
  function creature(addr) {
    var h = String(addr || '').replace(/^0x/, ''), by = [];
    for (var i = 0; i < 40; i += 2) by.push(parseInt(h.substr(i, 2), 16) || 0);
    var sd = SIDES[by[1] & 7], e1 = EYES[by[2] % EYES.length], e2 = by[3] & 1 ? EYES[by[4] % EYES.length] : e1;
    function mir(a, b2, c) { var x = FILL[a & 7], y = FILL[b2 & 7], z = FILL[c & 7]; return x + y + z + y + x; }
    var arms = by[17] & 3;
    return [TOPS[by[0] & 7],
      ' ' + sd[0] + ' ' + e1 + MOUTH[by[5] & 7] + e2 + ' ' + sd[1] + ' ',
      ' /' + mir(by[6], by[7], by[8]) + '\\ ',
      (arms === 1 ? '-' : arms === 2 ? '\\' : ' ') + '|' + mir(by[9], by[10], by[11]) + '|' + (arms === 1 ? '-' : arms === 2 ? '/' : ' '),
      ' \\' + mir(by[12], by[13], by[14]) + '/ ',
      FEET[by[15] & 7]].map(function (l) { return l.replace(/\s+$/, ''); });
  }
  function busiestSender(b) {
    var n = {}, best = -1;
    (b.txs || []).forEach(function (t) { n[t[0]] = (n[t[0]] || 0) + 1; if (best < 0 || n[t[0]] > n[best]) best = t[0]; });
    return best < 0 ? null : { ent: best, count: n[best] };
  }
  // Screens on house drawings: [row, col, width, height] inside the drawing, and what the block writes there.
  var SCREENS = {
    'prop-terminal-computer': [2, 3, 16, 4, 'the box\'s nano request, its program, the block\'s top method', function (c) {
      var a = c.ask || { word: 'block', prog: 'block ' + c.b.number };
      return ['$ nano ' + a.word, '> ' + String(a.prog).replace(/\s*\$\w\s*/, ' ').replace(/"\s*|\s*"/g, ''), '×' + c.top[1] + ' ' + c.top[0], '$_'];
    }],
    'prop-tv-set': [8, 3, 14, 5, 'the box\'s transaction', function (c) {
      var t = c.t;
      if (!t) return ['', ' no signal', '', ' block ' + String(c.b.number).slice(-5), ''];
      return ['tx ' + shortHash(c.hash), methodName(t), ethStr(t[2]) + ' ETH', 'gas ' + t[3] + 'k', 'tip ' + t[4] + ' gw'];
    }],
    'prop-computer': [3, 4, 7, 2, 'the first bytes of the block hash', function (c) { var h = String(c.b.hash).slice(2); return [h.slice(0, 7), h.slice(7, 14)]; }],
    'prop-till': [1, 9, 15, 1, 'ETH moved in the block', function (c) { var v = 'ETH ' + ethStr(c.eth); var p = Math.max(0, Math.floor((15 - v.length) / 2)); return [' '.repeat(p) + v]; }],
    'prop-ouija-board': [1, 20, 11, 1, 'the block\'s top method', function (c) { return [' ' + (mwords(c.top[0])[0] || c.top[0]).toUpperCase().slice(0, 9)]; }]
  };
  function screen(S, p, c) {
    var sc = SCREENS[p.e.id]; if (!sc) return false;
    var L = sc[5](c);
    for (var j = 0; j < sc[3]; j++) {
      var l = String(L[j] || '').slice(0, sc[2]);
      for (var i = 0; i < sc[2]; i++) S.put(p.x + sc[1] + i, p.y + sc[0] + j, l[i] || ' ', p.z, 'pn');
    }
    return sc[4];
  }
  // A transaction that cannot be named gets a pattern box instead of a drawing: an unknown 4-byte selector (openchain
  // has no name for it), calldata too short to hold one, or a contract creation. Returns null for a named transaction.
  function hexSeed(h) { h = String(h || '').replace(/^0x/, ''); var o = []; for (var i = 0; i < 8; i += 2) o.push(parseInt(h.substr(i, 2), 16) || 0); return o; }
  function unnamed(b, t, ti) {
    if (!Array.isArray(t)) return null;
    var to = b.addrs ? b.addrs[t[1]] : '', sel = t[9] != null ? t[9] : (/^0x[0-9a-f]+$/i.test(t[5] || '') ? t[5] : ''), n = t[7] != null ? t[7] : null, why;
    if (to === '0xcreate') why = 'contract creation';
    else if (sel) why = 'unnamed call ' + sel;
    else if (n != null && n > 0 && n < 4) why = 'raw calldata';
    else return null;
    var seed = t[8] ? hexSeed(t[8]) : hexSeed(sel ? sel : b.txh ? b.txh[ti] : b.hash);
    return { why: why, n: n, seed: seed, from: t[8] ? (n === 0 ? 'its empty calldata' : 'its ' + n + ' bytes') : sel ? 'its selector' : 'its hash' };
  }
  // How many boxes go to pattern: the block's share of unnamed txs times the drawn boxes, rounded, at least one when
  // the block has any, at most three. Boxes whose drawing missed its tx (nearest fit) go first, then the smallest.
  function dealUnnamed(b, rows) {
    var txs = b.txs || [], un = [], used = new Set();
    txs.forEach(function (t, i) { if (unnamed(b, t, i)) un.push(i); });
    rows.forEach(function (row) { if (row.ti >= 0) used.add(row.ti); });
    var drawn = rows.filter(function (row) { return row.no && !row.role && !/^panel/.test(row.holds || ''); });
    var have = drawn.filter(function (row) { return unnamed(b, txs[row.ti], row.ti); }).length;
    var want = un.length ? Math.min(3, Math.max(1, Math.round(drawn.length * un.length / txs.length))) : 0;
    var free = un.filter(function (i) { return !used.has(i); });
    drawn.filter(function (row) { return !unnamed(b, txs[row.ti], row.ti); })
      .sort(function (p, q) { return (p.matched === false ? 0 : 1) - (q.matched === false ? 0 : 1) || (p.box[1] - p.box[0]) * (p.box[3] - p.box[2]) - (q.box[1] - q.box[0]) * (q.box[3] - q.box[2]); })
      .forEach(function (row) { if (have >= want || !free.length) return; row.ti = free.shift(); row.kind = kindOf(txs[row.ti]); row.hi = false; have++; });
  }
  function patternBox(S, b, row) {
    var t = (b.txs || [])[row.ti], u = unnamed(b, t, row.ti); if (!u) return;
    var bx = row.box;
    for (var y = bx[2] + 1; y < bx[3]; y++) for (var x = bx[0] + 1; x < bx[1]; x++)
      if (S.g[y][x] === row.step && !/^w[fb]$|^no$/.test(S.cls[y][x])) { S.ch[y][x] = ' '; S.cls[y][x] = ''; S.z[y][x] = -1; }
    S.cur = row.step; cube(S, row.cube[0], row.cube[1], row.cube[2], row.cube[3], row.no); S.cur = 0;
    row.places = []; row.e = null; row.matched = null;
    row.pat = u; row.holds = 'pattern: ' + u.why + ', seeded from ' + u.from + ' (no drawing: the transaction has no name)';
  }
  // after the transactions are dealt out: write tags, screens and creature captions with each box's own facts
  function chainFacts(S, b, rows, asks) {
    var top = methodCounts(b)[0] || ['transfer', 0], eth = (b.txs || []).reduce(function (s, t) { return s + (t[2] || 0); }, 0);
    rows.forEach(function (row) {
      S.cur = row.step;
      var tp = tagParts(b, row); row.tag = tp;
      if (row.lab) tagText(tp, row.lab[2]).split('').forEach(function (ch, i) { S.put(row.lab[0] + i, row.lab[1], ch, row.lab[3], 'no'); });
      var c = { b: b, t: (b.txs || [])[row.ti], hash: tp.hash, ask: row.ask, top: top, eth: eth };
      (row.places || []).forEach(function (p) { var r = screen(S, p, c); if (r) row.screen = 'screen: ' + r; });
    });
    S.cur = 0;
  }

  // Panels: what the block is, as a museum card, a WibWob-DOS listing, a terminal and a micrograph.
  function panelInfo(b, nboxes) {
    var n = b.txs ? b.txs.length : 0;
    return frame('', [' BLOCK No. ' + b.number, ' ethereum mainnet', ' ' + '╌'.repeat(20), ' txs   ' + n, ' gas   ' + Math.round((b.full || 0) * 100) + '% full',
      ' fee   ' + (b.baseFeeGwei || 0).toFixed(3) + ' gwei', ' boxes ' + nboxes + '  ' + utc(b.time) + ' UTC'], 24);
  }
  function panelDos(b) {
    var body = ['C:\\BLOCK>dir'].concat(methodCounts(b).slice(0, 5).map(function (m) { return ' ' + rpad(m[0].toUpperCase().replace(/[^A-Z0-9]/g, '').slice(0, 8) || 'ETH', 9) + pad(m[1], 6); }), ['C:\\BLOCK>_']);
    var L = frame('[■]═WIBWOB-DOS', body, 21, 'double');
    return L.map(function (l, j) { return l + (j ? '░' : ' '); }).concat([' ' + '░'.repeat(21)]);
  }
  function panelCli(b, ask) {
    return frame('tty', ['$ nano "' + ask.say + '"', '> ' + ask.prog, '$ ww block ' + String(b.number).slice(-5), '> ' + (b.txs ? b.txs.length : 0) + ' txs, ' + Math.round((b.full || 0) * 100) + '% gas', '$ █'], 22);
  }
  function panelGraph(b) {   // gas used per tx, the block in eight bins
    var t = b.txs || [], bins = new Array(8).fill(0), rows = [];
    t.forEach(function (x, i) { bins[Math.floor(i * 8 / Math.max(1, t.length))] += Array.isArray(x) ? (x[3] || 0) : 1; });
    var mx = Math.max.apply(null, bins.concat([1]));
    for (var lvl = 5; lvl >= 1; lvl--) rows.push(' ' + bins.map(function (v) { return v / mx * 5 >= lvl - 0.5 ? '██' : '  '; }).join(''));
    rows.push(' ' + '─'.repeat(16)); rows.push(' first  →  last');
    return frame('gas', rows, 20);
  }

  function build(b, model) {
    var rnd = rng(b.hash), S = new Sheet(), lay = layout(rnd), hs = lay.hs, boxes = lay.boxes;
    var bw = blockWords(b), words = bw.words.slice(), used = new Set(), rows = [], wi = 0, asks = [];
    var traits = ['info', 'dos', 'cli', 'graph'].filter(function (t, i) { return rnd() < [0.9, 0.6, 0.6, 0.45][i]; });
    var singles = []; boxes.forEach(function (bx, i) { if (bx[4] === 'single') singles.push(i); });
    var slots = {}; rnd.sample(singles, Math.min(traits.length, singles.length)).forEach(function (i, k) { slots[i] = traits[k]; });
    var all = boxes.map(function (_, i) { return i; }), house = new Set(rnd.sample(all, Math.ceil(boxes.length * 0.6)));
    var beings = {}, sender = busiestSender(b);   // the block builder and the busiest sender, each drawn from its address
    if (b.addrs) {
      var free1 = singles.filter(function (i) { return !(i in slots); }), who = [];
      if (b.miner != null && b.addrs[b.miner]) who.push({ role: 'builder', ent: b.miner });
      if (sender && sender.ent !== b.miner && b.addrs[sender.ent]) who.push({ role: 'sender', ent: sender.ent, count: sender.count });
      rnd.sample(free1, Math.min(who.length, free1.length)).forEach(function (i, k) { beings[i] = who[k]; });
    }
    function ask(word, primer) {
      var say = primer ? 'a primer about ' + word : 'show me a ' + word;
      var prog = model ? model.program(say) : (primer ? 'primer' : 'picture') + ' $a " ' + word + ' "';
      var m = /^(picture|primer)\s+\$\w\s+"\s*(.*?)\s*"/.exec(prog || '');
      var a = { say: say, prog: prog, op: m ? m[1] : (primer ? 'primer' : 'picture'), word: m ? m[2] : word };
      asks.push(a); return a;
    }
    function nextWord() { return wi < words.length ? words[wi++] : 'any'; }

    boxes.forEach(function (bx, k) {
      var n = k + 1, c = bx[0], l = bx[1], w = bx[2], h = bx[3], shape = bx[4];
      S.cur = n;
      var r = cube(S, c, l, w, h, n), x0 = r[0], x1 = r[1], yt = r[2], yb = r[3];
      var iw = x1 - x0 - 3, ih = yb - yt - 2, lx = x0 + 2, floor = yb - 1, z = 5 + l * 0.01 + c * 0.001;
      var row = { no: n, shape: shape, step: n, lab: r[4], places: [], box: [x0, x1, yt, yb], cube: [c, l, w, h] };
      if (k in beings) {
        var bg = beings[k], ad = b.addrs[bg.ent], CL = creature(ad), cd = dims(CL);
        var cap = bg.role === 'builder' ? 'block builder' : 'sent ' + bg.count + ' txs';
        var L2 = CL.concat(['', cap]), d3 = dims(L2), cx = lx + Math.floor((iw - d3[0]) / 2), cy = floor - d3[1] + 1;
        S.place(CL, cx + Math.floor((d3[0] - cd[0]) / 2), cy, z, 'primer');
        S.place([cap], cx + Math.floor((d3[0] - cap.length) / 2), cy + d3[1] - 1, z, 'pn');
        var mine = -1; (b.txs || []).forEach(function (t, i) { if (mine < 0 && t[0] === bg.ent) mine = i; });
        row.ti = mine; row.addr = ad; row.role = bg.role;
        row.holds = (bg.role === 'builder' ? 'block builder ' : 'busiest sender ') + shortAddr(ad) + ', drawn from its address bytes';
        rows.push(row); return;
      }
      if (k in slots) {
        var t = slots[k], L;
        if (t === 'cli') { var a0 = ask(nextWord(), false); L = panelCli(b, a0); row.word = a0.word; row.prog = a0.prog; row.ask = a0; }
        else L = t === 'info' ? panelInfo(b, boxes.length) : t === 'dos' ? panelDos(b) : panelGraph(b);
        var d = dims(L);
        S.box(L, lx + Math.floor((iw - d[0]) / 2), floor - d[1] + 1 - Math.floor((ih - d[1]) / 2), z, 'pn');
        row.holds = 'panel: ' + t; rows.push(row); return;
      }
      if (shape === 'single' && rnd() < 0.12) {
        if (rnd() < 0.6) {
          var f = fitFiglet(rnd, [(n < 10 ? '0' : '') + n], NUMERAL, iw, ih);
          if (f) { var fd = dims(f.L); S.place(f.L, lx + Math.floor((iw - fd[0]) / 2), floor - fd[1] + 1 - Math.floor((ih - fd[1]) / 2), 4, 'fg'); row.holds = 'figlet ' + f.word + ' (' + f.font + ')'; }
        }
        if (!row.holds) row.holds = 'empty';
        rows.push(row); return;
      }
      var a = ask(nextWord(), house.has(k)), kind = a.op === 'primer' ? 'primer' : 'jgs';
      row.word = a.word; row.prog = a.prog; row.ask = a;
      var cnt = countWord(b, a.word);
      if (shape === 'wide' && cnt >= 2) {   // a pinned row of one small specimen, one per transaction that matches the word (capped)
        var p = choose(rnd, a.word, kind, 14, ih, used, 0.05);
        if (p) {
          var e = p.e, kk = Math.min(cnt, 6, Math.floor((iw + 2) / (e.w + 2)));
          if (kk >= 2) {
            var gap = Math.floor((iw - kk * e.w) / (kk + 1));
            for (var i = 0; i < kk; i++) { S.place(e.L, lx + gap + i * (e.w + gap), floor - e.h + 1, z, e.kind); row.places.push({ e: e, x: lx + gap + i * (e.w + gap), y: floor - e.h + 1, z: z }); }
            used.add(e.id); row.holds = label(e) + ' ×' + kk + (kk < cnt ? ' of ' + cnt : '') + ' (' + cnt + ' txs match "' + a.word + '")';
            row.matched = p.matched; row.e = e; rows.push(row); return;
          }
        }
      }
      var q = choose(rnd, a.word, kind, iw, ih, used, kind === 'primer' ? 0.12 : 0.3);
      if (q) {
        var e2 = q.e, sp = Math.min(2, Math.floor((iw - e2.w) / 2));
        var ex = lx + Math.floor((iw - e2.w) / 2) + rnd.int(-sp, sp);
        S.place(e2.L, ex, floor - e2.h + 1, z, e2.kind); row.places.push({ e: e2, x: ex, y: floor - e2.h + 1, z: z });
        used.add(e2.id); row.holds = label(e2); row.matched = q.matched; row.e = e2;
      }
      rows.push(row);
    });

    // big figlet on the roof of the run of columns with the most open air: the block's top word, else a house word
    S.cur = boxes.length + 1;   // the roof sign and roof drawings come last
    var top = BASE - NS * PH, runs = [];
    for (var a1 = 0; a1 < NC; a1++) for (var b1 = a1; b1 < NC; b1++) {
      var air = Math.min.apply(null, hs.slice(a1, b1 + 1).map(function (x) { return NS - x; }));
      if (air) runs.push([(b1 - a1 + 1) * air, a1, b1]);
    }
    var sign = new Set(), signRow = null;
    if (runs.length) {
      runs.sort(function (p, q) { return q[0] - p[0]; });
      var A = runs[0][1], B = runs[0][2], roof = BASE - Math.max.apply(null, hs.slice(A, B + 1)) * PH;
      var fw = (B - A + 1) * PW - 3, fh = roof - top - 2;
      // the builder's own tag from extraData when it is readable, else the block's top method word
      var xw = (String(b.extra || '').match(/[A-Za-z]{3,6}/) || [])[0], tw = mwords((methodCounts(b)[0] || [''])[0]).filter(function (w) { return w.length >= 3 && w.length <= 6; })[0];
      var cand = [], why = [];
      if (xw) { cand.push(xw.toUpperCase()); why.push('builder tag "' + b.extra + '"'); }
      if (tw) { cand.push(tw.toUpperCase()); why.push('top method ' + (methodCounts(b)[0] || [''])[0]); }
      var f2 = null, ci;
      for (ci = 0; ci < cand.length && !f2; ci++) f2 = fitFiglet(rnd, [cand[ci]], BIG, fw, fh, true);
      var rule = f2 ? why[ci - 1] : 'house word';
      f2 = f2 || fitFiglet(rnd, [rnd.pick(WORDS)], BIG, fw, fh, true);
      if (f2) {
        var d2 = dims(f2.L);
        S.place(f2.L, OX + A * PW + 2 + Math.floor((fw - d2[0]) / 2), roof - d2[1] - 1, 4, 'fg');
        for (var s = A; s <= B; s++) sign.add(s);
        signRow = { word: f2.word, font: f2.font, rule: rule };
      }
    }
    for (var c2 = 0; c2 < NC; c2++) {   // small things on the other roofs
      if (sign.has(c2) || hs[c2] === NS || rnd() > 0.6) continue;
      var roof2 = BASE - hs[c2] * PH, a2 = ask(nextWord(), true), p2 = choose(rnd, a2.word, 'primer', PW - 4, Math.min(10, roof2 - top - 2), used, 0.1);
      if (p2) {
        var rx = OX + c2 * PW + 2 + rnd.int(0, Math.max(0, PW - 4 - p2.e.w));
        S.place(p2.e.L, rx, roof2 - p2.e.h, 6, p2.e.kind); used.add(p2.e.id);
        rows.push({ no: null, step: boxes.length + 1, roof: c2, word: a2.word, prog: a2.prog, ask: a2, holds: label(p2.e), matched: p2.matched, e: p2.e, places: [{ e: p2.e, x: rx, y: roof2 - p2.e.h, z: 6 }] });
      }
    }
    S.cur = 0;
    assignTxs(b, rows);
    dealUnnamed(b, rows);
    rows.forEach(function (row) { if (row.no && !row.role && !/^panel/.test(row.holds || '')) patternBox(S, b, row); });
    chainFacts(S, b, rows, asks);
    'wib&wob'.split('').forEach(function (ch, i) { S.put(W - 9 + i, H - 2, ch, 99, 'sg'); });
    return { monitor: autoMonitor(b), S: S, W: W, H: H, rows: rows, sign: signRow, hs: hs, asks: asks, steps: boxes.length + 1 };
  }
  function label(e) { return e.kind === 'jgs' ? e.title + ' (jgs)' : e.name; }

  // HTML for the sheet: runs of one class become one span. With `upto`, cells drawn by a later step are left blank
  // (the reveal: one box at a time) and cells of step `upto` itself get the class `nw` so the page can fade them in.
  function html(S, upto, tone) {
    var out = [], all = upto == null;
    for (var y = 0; y < S.ch.length; y++) {
      var line = '', cur = null, buf = '';
      for (var x = 0; x < S.ch[y].length; x++) {
        var g = S.g[y][x], hid = !all && g > upto, c = hid ? '' : S.cls[y][x];
        if (c && tone && tone[g] && (c === 'jgs' || c === 'primer' || c === 'pn')) c += ' k' + tone[g];
        if (c && !all && g === upto) c += ' nw';
        if (c !== cur) { if (buf) line += cur ? '<span class="' + cur + '">' + esc(buf) + '</span>' : esc(buf); buf = ''; cur = c; }
        buf += hid ? ' ' : S.ch[y][x];
      }
      if (buf) line += cur ? '<span class="' + cur + '">' + esc(buf.replace(/ +$/, '')) + '</span>' : esc(buf.replace(/ +$/, ''));
      out.push(line);
    }
    return out.join('\n');
  }
  function esc(s) { return s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;'); }
  function text(S) { return S.ch.map(function (r) { return r.join('').replace(/ +$/, ''); }).join('\n'); }

  // ---------- the sidebar's words: Wib&Wob talk the block through, and a cut-up of its own words ----------
  // Same method as talkGen and cutupGen in lenses.js: every Wib, Wob and Scramble line is what the nano model writes;
  // only the grey `tx` header line is not the model's. Returns plain lines; the page shows them one by one.
  // A pronounceable name from an address: its first three bytes, each one syllable (16 consonants x 4 vowels).
  var CONS = 'bdfghklmnprstvwz', VOW = 'aeio';
  function nameOf(addr) {
    var h = String(addr || '').replace(/^0x/, ''); if (h.length < 6 || /[^0-9a-f]/i.test(h.slice(0, 6))) return String(addr || '?');
    var o = []; for (var i = 0; i < 6; i += 2) { var v = parseInt(h.substr(i, 2), 16); o.push(CONS[v >> 4] + VOW[v & 3]); }
    return o.join('-');
  }
  var opts = { names: false };
  function digest(b) {
    var tx = (b.txs || []).map(function (t, i) { return { i: i, f: t[0], to: t[1], eth: t[2] || 0, m: t[5] || '', ok: t[6] !== false && t[6] !== 0 }; });
    var meth = {}; tx.forEach(function (t) { var k = t.m || 'send'; meth[k] = (meth[k] || 0) + 1; });
    var bytes = []; for (var i = 2; i < 66; i += 2) bytes.push(parseInt(String(b.hash).substr(i, 2), 16) || 0);
    return { b: b, tx: tx, bytes: bytes, meth: Object.keys(meth).map(function (k) { return [k, meth[k]]; }).sort(function (a, c) { return c[1] - a[1]; }),
      label: function (i) { var e = b.ents && b.ents[i]; if (!e) return '?'; return opts.names && !e[2] && b.addrs && b.addrs[i] && b.addrs[i] !== '0xcreate' ? nameOf(b.addrs[i]) : e[0]; },
      eth: tx.reduce(function (s, t) { return s + t.eth; }, 0), failed: tx.filter(function (t) { return !t.ok; }).length };
  }
  function mwords(m) { return String(m).replace(/^0x.*/, '').replace(/_.*/, '').split(/(?=[A-Z])/).map(function (s) { return s.toLowerCase(); }).filter(function (s) { return s.length > 1; }); }
  function hpos(i, mod, salt) { return ((Math.imul(i + 1, 2654435761) ^ Math.imul((salt || 0) + 7, 40503)) >>> 0) % Math.max(1, mod); }
  var IMAGE = { transfer: 'rivers', send: 'birds', approve: 'silence', swap: 'the wind', mint: 'spring', burn: 'fire', deposit: 'home',
    withdraw: 'winter', execute: 'time', bridge: 'the sea', claim: 'dawn', stake: 'trees', multicall: 'the city', cancel: 'fog', handle: 'clouds',
    receive: 'the moon', commit: 'stars', fill: 'rain', exit: 'night', unwrap: 'flowers', wrap: 'snow', buy: 'coffee', sell: 'autumn', settle: 'mountains' };
  var KIND = ['a two line poem', 'a haiku', 'a short poem', 'a verse', 'a few lines', 'a three line poem'];
  var SPARE = ['stars', 'clouds', 'dreams', 'time', 'cats', 'the sun', 'summer', 'love', 'the forest'];
  var FACE = { wob: '༼つ⚆‿◕‿◕༽つ', wib: '༼つ◕‿◕‿⚆༽つ', cat: '/ᐠ｡ﻌ｡ᐟ\\' };
  function said(prog) { var m = /"\s(.*?)\s"/.exec(prog || ''); return m ? m[1].split(' / ').map(function (s) { return s.trim(); }).filter(Boolean) : []; }
  function scramble(s, seed) {
    return s.split(' ').map(function (w, i) { var a = w.split(''); for (var k = a.length - 1; k > 0; k--) { var j = hpos(seed + i * 7 + k, k + 1, 9); var t = a[k]; a[k] = a[j]; a[j] = t; } return a.join(''); }).join(' ');
  }
  function clip(s, n) { var w = s.split(' '); return w.length > n ? w.slice(0, n).join(' ') + ' …' : s; }
  // [{who: 'tx'|'wob'|'wib'|'cat', face, s}], up to 16 turns, one per distinct method
  function talk(b, model) {
    var P = digest(b), out = [], seen = {}, picks = [], memo = {};
    function ask(q) { if (!(q in memo)) memo[q] = model ? model.program(q) : ''; return memo[q]; }
    P.tx.forEach(function (t) { var k = t.m || 'send'; if (!seen[k] && picks.length < 16) { seen[k] = 1; picks.push(t); } });
    picks.forEach(function (t, turn) {
      var m = t.m || 'send', ws = mwords(m), key = ws[0] || 'send', bt = P.bytes[(turn * 3) % 32];
      var img = !t.ok ? 'fog' : t.eth >= 1 ? 'the sea' : IMAGE[key] || SPARE[hpos(t.i, SPARE.length, 11)];
      var raw = ws.join(' ') || (/^0x/.test(m) ? m : 'ether'), topic = img.replace(/^the /, '');
      var at = out.length;
      out.push({ who: 'tx', s: 'tx ' + t.i + '  ' + P.label(t.f) + (t.m ? ' → ' + m + ' @ ' + P.label(t.to) : ' → ' + t.eth + ' ETH → ' + P.label(t.to)) + (t.ok ? '' : '  ✗ failed') });
      var wob = said(ask('write ' + KIND[bt % KIND.length] + ' about ' + img + ' in a text editor'));
      var wl = wob[turn % Math.max(1, wob.length)] || '...';
      out.push({ who: 'wob', s: bt % 7 === 1 ? scramble(wl, turn) : wl });
      var bl;
      if (bt % 3 !== 0 && wl.indexOf(topic) >= 0) bl = wl.split(topic).join(raw);
      else bl = clip(said(ask('write ' + KIND[(bt >> 3) % 3] + ' about ' + raw + ' in a text editor')).join(' '), 10);
      if (!bl) bl = wl.indexOf(topic) >= 0 ? wl.split(topic).join(raw) : raw + ' ' + wl;
      out.push({ who: 'wib', s: bt % 5 === 2 ? scramble(bl, turn + 1) : bl });
      for (var q = at; q < out.length; q++) out[q].ti = t.i;
      if (bt % 4 === 3) {
        var p = ask('write tx ' + t.i + ' ' + raw + ' in a text editor'), cat = said(p).join(' ') || String(p).replace(/^open \$a text_editor ; /, '');
        out.push({ who: 'cat', s: scramble(clip(cat, 9), turn + 2), ti: t.i });
      }
    });
    out.forEach(function (l) { l.face = FACE[l.who] || ''; });
    return out;
  }
  function cutup(b) {
    var P = digest(b), pool = [], syms = (b.ents || []).filter(function (e) { return e[2]; }).map(function (e) { return e[0]; });
    P.meth.forEach(function (m) { mwords(m[0]).forEach(function (x) { pool.push(x); }); });
    (b.whispWords || []).forEach(function (x) { pool.push(x); pool.push(x); });   // Whispers: event names join the pool twice
    (b.texts || []).forEach(function (s) { s.split(/[^A-Za-z]+/).forEach(function (x) { if (x.length > 2) pool.push(x.toLowerCase()); }); });
    if (!pool.length) pool = ['send'];
    if (!syms.length) syms = ['ETH'];
    var k = 0, pk = function (a) { return a[P.bytes[k++ % 32] % a.length]; }, m1 = P.meth.length ? P.meth[0] : ['send', 0];
    return [pk(pool) + ' ' + pk(pool) + ' ' + pk(pool), pk(syms) + ' to no one', m1[1] + ' times ' + m1[0].toLowerCase(),
      'the ' + pk(syms) + ' ' + pk(pool) + 's the ' + pk(syms), '', pk(pool) + ' / ' + pk(pool) + ' / ' + pk(pool),
      P.failed ? P.failed + ' did not arrive' : 'everything arrived', Math.round((b.full || 0) * 100) + '% full of ' + pk(pool), '',
      pk(pool) + ' ' + pk(syms) + ' ' + pk(pool) + ' ' + pk(syms), 'and ' + P.eth.toFixed(1) + ' ether, moved'];
  }

  root.NanoCabinet = { layout: layout, rng: rng, GEO: { NC: NC, NS: NS, PW: PW, PH: PH, DX: DX, OX: OX, BASE: BASE }, kindOf: kindOf, unnamed: unnamed, nameOf: nameOf, opts: opts, creature: creature, SCREENS: SCREENS, shortHash: shortHash, tones: tones, autoMonitor: autoMonitor, autoRule: autoRule, KINDS: KINDS, MONITORS: MONITORS, build: build, html: html, text: text, talk: talk, cutup: cutup, W: W, H: H };
})(typeof window !== 'undefined' ? window : this);
