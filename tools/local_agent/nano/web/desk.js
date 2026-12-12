// The executor for nano programs in the browser: a port of dsl.Executor that drives the film engine's live stage
// (wwdosStage.run lines: open, rect, close, raise, title, text) instead of the desktop's HTTP API.
// The page keeps the window model (type, title, content, z order); the engine only draws. The generative window
// types (life, cube, orbit, gradient, test pattern) are animated here by sending new text a few times a second.
(function (root) {
  'use strict';
  var N = root.Nano;
  var TITLES = { text_editor: 'Untitled', life: 'Game of Life', cube: 'Cube', orbit: 'Orbit', gradient: 'Gradient',
    test_pattern: 'Test Pattern', verse: 'Verse', paint: 'Paint' };
  var ANIMATED = { life: 1, cube: 1, orbit: 1, gradient: 1 };

  function ProgramError(m) { this.message = m; }
  ProgramError.prototype = Object.create(Error.prototype);
  ProgramError.prototype.name = 'ProgramError';

  function overlaps(a, b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

  function splitStatements(toks) {
    var out = [], cur = [], inStr = false;
    toks.forEach(function (t) {
      if (t === '"') inStr = !inStr;
      if (t === ';' && !inStr) { if (cur.length) out.push(cur); cur = []; } else cur.push(t);
    });
    if (inStr) throw new ProgramError('unclosed string');
    if (cur.length) out.push(cur);
    return out;
  }
  function readString(t, i) {
    if (t[i] !== '"') throw new ProgramError('expected string at ' + t.slice(i, i + 3).join(' '));
    var j = t.indexOf('"', i + 1), lines = [], cur = [];
    t.slice(i + 1, j).forEach(function (w) { if (w === '/') { lines.push(cur.join(' ')); cur = []; } else cur.push(w); });
    lines.push(cur.join(' '));
    return [lines.join('\n'), j + 1];
  }
  function detok(s) {
    [' ,', ' .', ' !', ' ?', ' :', ' ;', " '", "' "].forEach(function (p) {
      s = s.split(p).join(p === "' " ? "'" : p.trim());
    });
    return s;
  }

  // ---------------- figlet (fitting: glyphs slide together until they touch) ----------------
  function figlet(text, fontName) {
    var F = root.FIGFONTS && (root.FIGFONTS[fontName] || root.FIGFONTS.standard);
    if (!F) return text;
    var out = [];
    for (var r = 0; r < F.h; r++) out.push('');
    String(text).split('').forEach(function (ch) {
      var g = F.c[ch] || F.c['?'] || F.c[' '];
      var gw = Math.max.apply(null, g.map(function (s) { return s.length; }));
      var shift = gw;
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
        for (var k = 0; k < gw; k++) {
          var pos = start + k, prev = pos < base.length ? base[pos] : ' ', c = gl[k];
          res[pos] = c !== ' ' ? c : prev;
        }
        for (var q = 0; q < res.length; q++) if (res[q] === undefined) res[q] = ' ';
        out[r] = res.join('');
      }
    });
    return out.map(function (s) { return s.replace(/ +$/, ''); }).join('\n').replace(/^\n+|\n+$/g, '');
  }

  // ---------------- generative windows ----------------
  function rnd(seed) { var s = seed >>> 0 || 1; return function () { s ^= s << 13; s ^= s >>> 17; s ^= s << 5; return ((s >>> 0) % 100000) / 100000; }; }
  function blank(w, h) { var g = []; for (var y = 0; y < h; y++) { var r = []; for (var x = 0; x < w; x++) r.push(' '); g.push(r); } return g; }
  function plot(g, x, y, c) { x = Math.round(x); y = Math.round(y); if (y >= 0 && y < g.length && x >= 0 && x < g[0].length) g[y][x] = c; }
  function line(g, x0, y0, x1, y1, c) {
    var n = Math.max(Math.abs(x1 - x0), Math.abs(y1 - y0), 1);
    for (var i = 0; i <= n; i++) plot(g, x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, c);
  }
  function show(g) { return g.map(function (r) { return r.join(''); }).join('\n'); }

  var GEN = {
    life: function (st, w, h, t) {
      if (!st.cells || st.w !== w || st.h !== h) {
        var r = rnd(st.seed); st.w = w; st.h = h; st.cells = [];
        for (var y = 0; y < h; y++) { var row = []; for (var x = 0; x < w; x++) row.push(r() < 0.3 ? 1 : 0); st.cells.push(row); }
        st.age = 0;
      } else {
        var c = st.cells, n = [];
        for (y = 0; y < h; y++) {
          n.push([]);
          for (x = 0; x < w; x++) {
            var k = 0;
            for (var dy = -1; dy <= 1; dy++) for (var dx = -1; dx <= 1; dx++)
              if (dx || dy) k += c[(y + dy + h) % h][(x + dx + w) % w];
            n[y].push(k === 3 || (k === 2 && c[y][x]) ? 1 : 0);
          }
        }
        st.cells = n;
        if (++st.age > 160) { st.cells = null; st.seed++; }
      }
      return (st.cells || []).map(function (r) { return r.map(function (v) { return v ? '█' : ' '; }).join(''); }).join('\n');
    },
    cube: function (st, w, h, t) {
      var g = blank(w, h), a = t * 0.9, b = t * 0.6, s = Math.min(w / 2.2, h) * 0.32, cx = w / 2, cy = h / 2;
      var V = [], E = [[0, 1], [1, 3], [3, 2], [2, 0], [4, 5], [5, 7], [7, 6], [6, 4], [0, 4], [1, 5], [2, 6], [3, 7]];
      for (var i = 0; i < 8; i++) {
        var x = (i & 1 ? 1 : -1), y = (i & 2 ? 1 : -1), z = (i & 4 ? 1 : -1);
        var x1 = x * Math.cos(a) - z * Math.sin(a), z1 = x * Math.sin(a) + z * Math.cos(a);
        var y1 = y * Math.cos(b) - z1 * Math.sin(b), z2 = y * Math.sin(b) + z1 * Math.cos(b);
        var p = 3 / (4 + z2);
        V.push([cx + x1 * s * 2 * p, cy + y1 * s * p]);
      }
      E.forEach(function (e) { line(g, V[e[0]][0], V[e[0]][1], V[e[1]][0], V[e[1]][1], '·'); });
      V.forEach(function (v) { plot(g, v[0], v[1], 'O'); });
      return show(g);
    },
    orbit: function (st, w, h, t) {
      var g = blank(w, h), cx = w / 2, cy = h / 2;
      plot(g, cx, cy, '@');
      [[0.35, 1.3, 'o'], [0.6, 0.8, '*'], [0.85, 0.45, '•']].forEach(function (o, i) {
        var rx = o[0] * w / 2, ry = o[0] * h / 2;
        for (var k = 0; k < 40; k++) { var q = k / 40 * Math.PI * 2; plot(g, cx + rx * Math.cos(q), cy + ry * Math.sin(q), '.'); }
        var a = t * o[1] + i * 2;
        plot(g, cx + rx * Math.cos(a), cy + ry * Math.sin(a), o[2]);
      });
      return show(g);
    },
    gradient: function (st, w, h, t) {
      var ramp = ' ░▒▓█▓▒░', out = [];
      for (var y = 0; y < h; y++) {
        var s = '';
        for (var x = 0; x < w; x++) s += ramp[Math.floor(((x / Math.max(1, w)) * 8 + y * 0.15 + t * 0.8)) % 8];
        out.push(s);
      }
      return out.join('\n');
    },
    test_pattern: function (st, w, h) {
      var bars = '█▓▒░ ░▒▓', out = [];
      for (var y = 0; y < h; y++) {
        var s = '';
        for (var x = 0; x < w; x++) s += bars[Math.floor(x / Math.max(1, w) * 8)];
        out.push(s);
      }
      var lab = ' TEST PATTERN ', my = Math.floor(h / 2), mx = Math.max(0, Math.floor((w - lab.length) / 2));
      if (h > 0) out[my] = (out[my].slice(0, mx) + lab + out[my].slice(mx + lab.length)).slice(0, w);
      return out.join('\n');
    },
    verse: function (st) {
      var r = rnd(st.seed), pick = function (a) { return a[Math.floor(r() * a.length)]; };
      var A = ['the cursor blinks', 'a window opens', 'the desktop hums', 'two shapes drift', 'the screen remembers'];
      var B = ['in amber light', 'like a slow tide', 'beside the frame', 'without a sound', 'under the menu bar'];
      var C = ['and nothing is lost', 'and the cells breathe', 'and somebody types', 'and the clock ticks on'];
      return [pick(A), pick(B), pick(A), pick(C)].join('\n');
    },
    paint: function () { return ''; }
  };

  // ---------------- the desk ----------------
  // send(lines) runs stage lines in the engine (async); info() returns {cols, rows, windows: [{name,x,y,w,h,title}]}.
  function Desk(send, info) {
    this.send = send; this.info = info; this.wins = []; this.next = 1; this.cols = 80; this.rows = 25; this.t0 = Date.now();
    this.queue = [];
  }
  Desk.prototype.area = function () { return [this.cols, this.rows - 2]; };
  Desk.prototype.emit = function (l) { this.queue.push(l); };
  Desk.prototype.flush = function () { var q = this.queue; this.queue = []; return q.length ? this.send(q) : Promise.resolve([]); };

  // Take the engine's view: windows a person dragged, resized or closed with the mouse.
  Desk.prototype.sync = async function () {
    var inf = await this.info(), self = this;
    this.cols = inf.cols; this.rows = inf.rows;
    var byName = {};
    inf.windows.forEach(function (w, i) { byName[w.name] = [w, i]; });
    this.wins = this.wins.filter(function (w) { return byName[w.id]; });
    this.wins.forEach(function (w) { var e = byName[w.id][0]; w.rect = { x: e.x, y: e.y, w: e.w, h: e.h }; w.z = byName[w.id][1]; });
    inf.windows.forEach(function (e, i) {    // windows the page did not open (the welcome note)
      if (!self.wins.some(function (w) { return w.id === e.name; }))
        self.wins.push({ id: e.name, type: 'text_editor', title: e.title || '', content: '', rect: { x: e.x, y: e.y, w: e.w, h: e.h }, z: i, st: {} });
    });
    this.wins.sort(function (a, b) { return a.z - b.z; });
  };

  Desk.prototype.byId = function (id) { for (var i = 0; i < this.wins.length; i++) if (this.wins[i].id === id) return this.wins[i]; return null; };
  Desk.prototype.toFront = function (id) {
    var w = this.byId(id); if (!w) return;
    this.wins = [w].concat(this.wins.filter(function (x) { return x !== w; }));
    this.emit('raise ' + id);
  };
  Desk.prototype.setRect = function (w, r) {
    w.rect = { x: r.x, y: r.y, w: Math.max(4, r.w), h: Math.max(3, r.h) };
    this.emit('rect ' + w.id + ' ' + w.rect.x + ' ' + w.rect.y + ' ' + w.rect.w + ' ' + w.rect.h);
    if (w.type !== 'text_editor' || w.gen) this.draw(w);
  };
  // A lens gives a window its own drawing function: gen.draw(innerW, innerH) -> text; gen.anim redraws it on tick.
  Desk.prototype.bind = function (id, gen) {
    var w = this.byId(id); if (!w) return;
    w.gen = gen;
    if (gen.ink && this.inks) this.emit('ink ' + id + ' ' + gen.ink);
    if (gen.title) { w.title = gen.title; this.emit('title ' + id + ' |' + gen.title); }
    this.draw(w);
  };
  Desk.prototype.body = function (w) {
    var iw = Math.max(1, w.rect.w - 2), ih = Math.max(1, w.rect.h - 2), t = (Date.now() - this.t0) / 1000;
    if (w.gen) return w.gen.draw(iw, ih);
    if (w.type === 'text_editor') return w.content;
    return GEN[w.type](w.st, iw, ih, t);
  };
  Desk.prototype.draw = function (w) {
    // text NAME |a/b/c : the engine splits lines on '/', so a slash in the text becomes a box-drawing diagonal (the atlas has no fraction slash)
    var s = this.body(w).replace(/\//g, '╱').split('\n').join('/');
    this.emit('text ' + w.id + ' |' + (s === '' ? ' ' : s));
  };
  Desk.prototype.tick = function () {
    var self = this, any = false;
    this.wins.forEach(function (w) { if (w.gen ? w.gen.anim : ANIMATED[w.type]) { self.draw(w); any = true; } });
    if (any) return this.flush();
  };

  Desk.prototype.freeSlot = function (w, h) {
    var A = this.area(), W = A[0], H = A[1], taken = this.wins.map(function (x) { return x.rect; });
    var tries = [[w, h], [Math.floor(w * 2 / 3), Math.floor(h * 2 / 3)], [Math.floor(w / 2), Math.floor(h / 2)], [24, 8]];
    for (var k = 0; k < tries.length; k++) {
      var ww = Math.min(tries[k][0], W), hh = Math.min(tries[k][1], H);
      for (var y = 0; y <= H - hh; y++) for (var x = 0; x <= W - ww; x += 2) {
        var r = { x: x, y: y, w: ww, h: hh };
        if (!taken.some(function (t) { return overlaps(r, t); })) return r;
      }
    }
    return { x: 0, y: 0, w: Math.min(w, W), h: Math.min(h, H) };
  };
  Desk.prototype.region = function (name) {
    var A = this.area(), W = A[0], H = A[1], hw = Math.floor(W / 2), hh = Math.floor(H / 2);
    var R = { left: [0, 0, hw, H], right: [hw, 0, W - hw, H], top: [0, 0, W, hh], bottom: [0, hh, W, H - hh],
      topleft: [0, 0, hw, hh], topright: [hw, 0, W - hw, hh], bottomleft: [0, hh, hw, H - hh],
      bottomright: [hw, hh, W - hw, H - hh], center: [0, 0, W, H], full: [0, 0, W, H] }[name];
    if (!R) throw new ProgramError('unknown region ' + name);
    return { x: R[0], y: R[1], w: R[2], h: R[3] };
  };

  Desk.prototype.select = function (t, i) {
    var tok = t[i];
    if (N.VARS.indexOf(tok) >= 0) {
      if (!(tok in this.vars)) throw new ProgramError(tok + ' was never opened or found');
      return [[this.vars[tok]], i + 1];
    }
    if (tok !== '[') throw new ProgramError('expected selector at ' + t.slice(i, i + 3).join(' '));
    var j = i + 1, kind = t[j], ws = this.wins, ids;
    if (kind === 'type') { var typ = t[j + 1]; j += 2; ids = ws.filter(function (w) { return w.type === typ; }).map(function (w) { return w.id; }); }
    else if (kind === 'title') {
      var rs = readString(t, j + 1), want = detok(rs[0]).trim().toLowerCase(); j = rs[1];
      ids = ws.filter(function (w) { return (w.title || '').trim().toLowerCase() === want; }).map(function (w) { return w.id; });
    } else if (kind === 'front' || kind === 'only') { ids = ws.length ? [ws[0].id] : []; j += 1; }
    else if (kind === 'all') { ids = ws.map(function (w) { return w.id; }); j += 1; }
    else if (kind === 'text') { ids = ws.filter(function (w) { return w.type === 'text_editor' && w.content.trim(); }).map(function (w) { return w.id; }); j += 1; }
    else if (kind === 'narrower' || kind === 'wider') {
      var n = +t[j + 1]; j += 2;
      ids = ws.filter(function (w) { return kind === 'narrower' ? w.rect.w < n : w.rect.w > n; }).map(function (w) { return w.id; });
    } else throw new ProgramError('unknown selector ' + kind);
    if (t[j] !== ']') throw new ProgramError('selector not closed');
    return [ids, j + 1];
  };
  Desk.prototype.one = function (t, i) {
    var r = this.select(t, i);
    if (!r[0].length) throw new ProgramError('no window matches ' + t.slice(i, r[1]).join(' '));
    return [r[0][0], r[1]];
  };
  Desk.prototype.editor = function (id) {
    var w = this.byId(id);
    if (!w || w.type !== 'text_editor') throw new ProgramError((w ? w.title : id) + ' is not a text editor');
    return w;
  };
  Desk.prototype.append = function (w, s) {
    w.content = w.content && !/\n$/.test(w.content) ? w.content + '\n' + s : w.content + s;
    this.draw(w);
  };

  Desk.prototype.open = function (type, title, size) {
    var id = 'w' + (this.next++), sz = size || (type === 'text_editor' ? [60, 16] : [50, 16]), r = this.freeSlot(sz[0], sz[1]);
    var w = { id: id, type: type, title: title || TITLES[type], content: '', rect: r, st: { seed: 1 + Math.floor(Math.random() * 1e6) } };
    this.wins.unshift(w);
    this.emit('open ' + id + ' ' + r.x + ' ' + r.y + ' ' + r.w + ' ' + r.h + ' |' + w.title);
    this.draw(w);
    return id;
  };

  Desk.prototype.layout = function (rows, area) {
    rows = rows.filter(function (r) { return r.length; });
    if (!rows.length) throw new ProgramError('empty layout');
    var rh = Math.floor(area.h / rows.length), self = this;
    rows.forEach(function (row, ri) {
      var y = area.y + ri * rh, h = ri < rows.length - 1 ? rh : area.h - ri * rh, cw = Math.floor(area.w / row.length);
      row.forEach(function (id, ci) {
        var x = area.x + ci * cw, w = ci < row.length - 1 ? cw : area.w - ci * cw;
        self.setRect(self.byId(id), { x: x, y: y, w: w, h: h });
      });
    });
  };

  Desk.prototype.step = function (t) {
    // "write CAT in big letters" with no editor open: open one for it instead of failing
    if (/^(write|replace|figlet)$/.test(t[0]) && t.slice(1, 5).join(' ') === '[ type text_editor ]' &&
        !this.select(t, 1)[0].length) this.step(['open', '$h', 'text_editor']);
    var op = t[0], self = this, A = this.area(), r, j, s, w, ids;
    if (op === 'open') {
      if (N.VARS.indexOf(t[1]) < 0 || N.TYPES.indexOf(t[2]) < 0) throw new ProgramError('bad open ' + t.slice(0, 3).join(' '));
      var title = t[3] === 'title' ? detok(readString(t, 4)[0]) : null;
      this.vars[t[1]] = this.open(t[2], title);
    } else if (op === 'picture' || op === 'primer') {
      // an artwork in an editor: a Wib&Wob primer, or a jgs piece titled "<name> (jgs)" with its signature kept (pictures.js)
      var pk = root.NanoArt && root.NanoArt.picker(op === 'primer');
      if (N.VARS.indexOf(t[1]) < 0 || !pk) throw new ProgramError('bad ' + op);
      this.artUsed = this.artUsed && this.artUsed.size < 200 ? this.artUsed : new Set();
      var e = pk.pick(detok(readString(t, 2)[0]), this.artUsed); this.artUsed.add(e.id);
      var aid = this.open('text_editor', e.kind === 'jgs' ? e.title + ' (jgs)' : e.name, [e.w + 2, e.h + 2]);
      w = this.byId(aid); w.content = e.art; this.draw(w);
      this.vars[t[1]] = aid;
    } else if (op === 'find') {
      ids = this.select(t, 2)[0];
      if (!ids.length) throw new ProgramError('find: nothing matches ' + t.slice(2).join(' '));
      this.vars[t[1]] = ids[0];
    } else if (op === 'write' || op === 'replace') {
      r = this.one(t, 1); w = this.editor(r[0]); s = detok(readString(t, r[1])[0]);
      if (op === 'write') this.append(w, s); else { w.content = s; this.draw(w); }
    } else if (op === 'figlet') {
      r = this.one(t, 1); w = this.editor(r[0]); var rs = readString(t, r[1]);
      this.append(w, figlet(rs[0], t[rs[1]] || 'standard'));
    } else if (op === 'reverse') {
      w = this.editor(this.one(t, 1)[0]);
      w.content = w.content.split('\n').filter(function (l) { return l.trim(); }).reverse().join('\n'); this.draw(w);
    } else if (op === 'copy') {
      r = this.one(t, 1); var src = this.byId(r[0]), dst = this.editor(this.one(t, r[1])[0]);
      dst.content = src.content; this.draw(dst);
    } else if (op === 'close' || op === 'keep') {
      ids = this.select(t, 1)[0];
      this.wins.filter(function (x) { return (ids.indexOf(x.id) >= 0) === (op === 'close'); }).forEach(function (x) {
        self.emit('close ' + x.id);
      });
      this.wins = this.wins.filter(function (x) { return (ids.indexOf(x.id) >= 0) !== (op === 'close'); });
    } else if (op === 'focus') {
      this.toFront(this.one(t, 1)[0]);
    } else if (op === 'tile') {
      var n = this.wins.length; if (!n) return;
      var c = Math.ceil(Math.sqrt(n)), rowsN = Math.ceil(n / c), list = this.wins.slice().reverse(), grid = [];
      for (var i = 0; i < rowsN; i++) grid.push(list.slice(i * c, (i + 1) * c).map(function (x) { return x.id; }));
      this.layout(grid, this.region('full'));
    } else if (op === 'cascade') {
      var back = this.wins.slice().reverse(), k = back.length;
      back.forEach(function (x, i) { self.setRect(x, { x: i * 2, y: i, w: A[0] - (k - 1) * 2, h: A[1] - (k - 1) }); });
    } else if (op === 'layout') {
      j = 1; var area = this.region('full');
      if (t[1] === 'in') { area = this.region(t[2]); j = 3; }
      var rowsL = [], cur = [], seen = {};
      while (j < t.length) {
        if (t[j] === '|') { rowsL.push(cur); cur = []; j++; continue; }
        r = this.select(t, j); j = r[1];
        r[0].forEach(function (id) { if (!seen[id]) { cur.push(id); seen[id] = 1; } });
      }
      rowsL.push(cur);
      this.layout(rowsL, area);
    } else if (op === 'fill' || op === 'put') {
      r = this.select(t, 1); var reg = this.region(t[r[1]]), rn = t[r[1]];
      r[0].forEach(function (id) {
        var x = self.byId(id);
        if (op === 'fill') return self.setRect(x, reg);
        var o = x.rect, ww = Math.min(o.w, reg.w), hh = Math.min(o.h, reg.h);
        var nx = ['left', 'topleft', 'bottomleft'].indexOf(rn) >= 0 ? reg.x : reg.x + reg.w - ww;
        var ny = ['top', 'topleft', 'topright'].indexOf(rn) >= 0 ? reg.y : reg.y + reg.h - hh;
        if (rn === 'center' || rn === 'full') { nx = reg.x + Math.floor((reg.w - ww) / 2); ny = reg.y + Math.floor((reg.h - hh) / 2); }
        if (rn === 'left' || rn === 'right') ny = o.y + hh <= reg.y + reg.h ? o.y : reg.y;
        if (rn === 'top' || rn === 'bottom') nx = o.x + ww <= reg.x + reg.w ? o.x : reg.x;
        self.setRect(x, { x: nx, y: ny, w: ww, h: hh });
      });
    } else if (op === 'size' || op === 'move') {
      r = this.select(t, 1); var a = t[r[1]], b = t[r[1] + 1];
      r[0].forEach(function (id) {
        var x = self.byId(id), o = { x: x.rect.x, y: x.rect.y, w: x.rect.w, h: x.rect.h };
        if (op === 'size') {
          o.w = a === '=' ? o.w : Math.min(+a, A[0]); o.h = b === '=' ? o.h : Math.min(+b, A[1]);
          o.x = Math.min(o.x, A[0] - o.w); o.y = Math.min(o.y, A[1] - o.h);
        } else { o.x = a === '=' ? o.x : +a; o.y = b === '=' ? o.y : +b; }
        self.setRect(x, o);
      });
    } else throw new ProgramError('unknown statement ' + op);
  };

  // Runs a program; returns {ok, why, done}: done counts the statements that ran.
  Desk.prototype.run = async function (program) {
    await this.sync();
    this.vars = {};
    var toks = program.replace(/;/g, ' ; ').split(/\s+/).filter(Boolean), done = 0, res = { ok: true, why: '' };
    try {
      var sts = splitStatements(toks);
      for (var i = 0; i < sts.length; i++) { this.step(sts[i]); done++; }
    } catch (e) { res = { ok: false, why: e.message || String(e) }; }
    var replies = await this.flush();
    var bad = (replies || []).filter(function (x) { return x; });
    if (bad.length && res.ok) res.why = 'engine: ' + bad[0];
    res.done = done;
    return res;
  };

  root.NanoDesk = { Desk: Desk, figlet: figlet };
})(typeof window !== 'undefined' ? window : this);
