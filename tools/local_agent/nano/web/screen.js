// A drawn stand-in for the film engine, for pages that cannot ship it: it takes the same stage lines the Desk
// sends (open, rect, close, raise, title, text) and draws a Turbo Vision-style desktop on a canvas, with menu bar,
// status line, frames, titles and shadows. The demo uses it when the build has no film.html (build.py --canvas).
(function (root) {
  'use strict';
  var C = { desk: '#0000aa', deskInk: '#5555ff', bar: '#aaaaaa', barInk: '#000000', win: '#000000', frame: '#ffffff',
    frameDim: '#aaaaaa', text: '#e8e8e8', shadow: '#333333' };

  var SHADE = { '█': 1, '▓': 0.75, '▒': 0.5, '░': 0.25 };   // block shades as fills: no seams between cells

  var WIDE = /[\u1100-\u115f\u2e80-\u303e\u3041-\u33ff\u3400-\u4dbf\u4e00-\u9fff\uac00-\ud7a3\uf900-\ufaff\ufe30-\ufe4f\uff00-\uff60\uffe0-\uffe6]/;
  function hex(c) { c = c.replace('#', ''); return [parseInt(c.substr(0, 2), 16), parseInt(c.substr(2, 2), 16), parseInt(c.substr(4, 2), 16)]; }
  function mix(a, b, f) { var p = hex(a), q = hex(b); return 'rgb(' + p.map(function (v, i) { return Math.round(v * f + q[i] * (1 - f)); }).join(',') + ')'; }

  function Screen(canvas, welcome) {
    this.cv = canvas; this.ctx = canvas.getContext('2d'); this.wins = []; this.dirty = true;
    if (welcome) this.wins.push({ name: 'welcome', x: 2, y: 1, w: 62, h: 10, title: 'welcome', lines: welcome.split('\n') });
    var self = this;
    this.ro = new ResizeObserver(function () { self.measure(); });
    this.ro.observe(canvas);
    this.measure();
    (function loop() { if (self.dirty) self.draw(); requestAnimationFrame(loop); })();
  }
  Screen.prototype.measure = function () {
    var r = this.cv.getBoundingClientRect(), dpr = window.devicePixelRatio || 1;
    this.cw = 8; this.ch = 16;
    var px = this.cellPx || 4;   // CSS pixels per cell across; a cell is twice as tall
    this.cols = Math.max(40, Math.floor(r.width / px)); this.rows = Math.max(12, Math.floor(r.height / (px * 2)));
    var dev = Math.max(2, Math.round(px * dpr));   // whole device pixels per cell, so shaded cells meet without seams
    this.cv.width = this.cols * dev; this.cv.height = this.rows * dev * 2;
    this.ctx.setTransform(dev / this.cw, 0, 0, dev * 2 / this.ch, 0, 0);
    this.dirty = true;
  };
  Screen.prototype.zoom = function (px) { this.cellPx = Math.max(3, Math.min(10, px)); this.measure(); return this.cellPx; };
  Screen.prototype.find = function (n) { for (var i = 0; i < this.wins.length; i++) if (this.wins[i].name === n) return i; return -1; };
  Screen.prototype.run = function (line) {
    var bar = line.indexOf('|'), head = (bar < 0 ? line : line.slice(0, bar)).trim().split(/\s+/), tail = bar < 0 ? '' : line.slice(bar + 1);
    var cmd = head[0], n = head[1], i = this.find(n);
    this.dirty = true;
    if (cmd === 'open') {
      var w = { name: n, x: +head[2], y: +head[3], w: +head[4], h: +head[5], title: tail, lines: [] };
      if (i >= 0) this.wins.splice(i, 1);
      this.wins.unshift(w); return '';
    }
    if (cmd === 'hint') return '';
    if (i < 0) return 'no window: ' + n;
    var win = this.wins[i];
    if (cmd === 'rect') { win.x = +head[2]; win.y = +head[3]; win.w = Math.max(4, +head[4]); win.h = Math.max(3, +head[5]); }
    else if (cmd === 'close') this.wins.splice(i, 1);
    else if (cmd === 'raise') { this.wins.splice(i, 1); this.wins.unshift(win); }
    else if (cmd === 'title') win.title = tail;
    else if (cmd === 'text') win.lines = tail.split('/');
    else if (cmd === 'ink') win.ink = head[2];
    else return 'unknown: ' + cmd;
    return '';
  };
  Screen.prototype.info = function () {
    return { cols: this.cols, rows: this.rows, windows: this.wins.map(function (w) { return { name: w.name, x: w.x, y: w.y, w: w.w, h: w.h, title: w.title }; }) };
  };
  Screen.prototype.draw = function () {
    this.dirty = false;
    var g = this.ctx, cw = this.cw, ch = this.ch, cols = this.cols, rows = this.rows, H = rows - 2;
    g.textBaseline = 'top';
    if (!this.font) {   // the largest size whose advance fits the 8-pixel cell
      for (var px = 16; px >= 9; px--) { g.font = px + 'px "DejaVu Sans Mono", "IBM Plex Mono", Menlo, Consolas, monospace'; if (g.measureText('M').width <= cw) break; }
      this.font = g.font;
    }
    g.font = this.font;
    function cell(x, y, c, ink, paper) {
      if (x < 0 || y < 0 || x >= cols || y >= rows) return;
      g.fillStyle = paper; g.fillRect(x * cw, y * ch, cw, ch);
      var shade = SHADE[c];
      if (shade) { g.fillStyle = mix(ink, paper, shade); g.fillRect(x * cw, y * ch, cw, ch); }
      else if (c && c !== ' ') { g.fillStyle = ink; g.fillText(c, x * cw, y * ch + 1); }
    }
    function str(x, y, s, ink, paper) { for (var i = 0; i < s.length; i++) cell(x + i, y, s[i], ink, paper); }
    // desktop: a fine blue checker, as the EGA theme draws it
    for (var y = 1; y < rows - 1; y++) for (var x = 0; x < cols; x++) cell(x, y, '░', C.deskInk, C.desk);
    for (var k = this.wins.length - 1; k >= 0; k--) {
      var w = this.wins[k], ox = w.x, oy = w.y + 1, front = k === 0;
      var ww = Math.min(w.w, cols - ox), hh = Math.min(w.h, H - w.y);
      if (ww < 2 || hh < 2) continue;
      for (y = 1; y <= hh; y++) { cell(ox + ww, oy + y, ' ', '#000', C.shadow); cell(ox + ww + 1, oy + y, ' ', '#000', C.shadow); }
      for (x = 2; x < ww + 2; x++) cell(ox + x, oy + hh, ' ', '#000', C.shadow);
      var fr = front ? C.frame : C.frameDim, h1 = front ? '═' : '─', v1 = front ? '║' : '│';
      var tl = front ? '╔' : '┌', tr = front ? '╗' : '┐', bl = front ? '╚' : '└', br = front ? '╝' : '┘';
      for (y = 0; y < hh; y++) for (x = 0; x < ww; x++) {
        var c = ' ';
        if (y === 0) c = x === 0 ? tl : x === ww - 1 ? tr : h1;
        else if (y === hh - 1) c = x === 0 ? bl : x === ww - 1 ? br : h1;
        else if (x === 0 || x === ww - 1) c = v1;
        cell(ox + x, oy + y, c, fr, C.win);
      }
      if (front && ww > 10) { str(ox + 2, oy, '[■]', fr, C.win); str(ox + ww - 5, oy, '[↑]', fr, C.win); }
      var t = ' ' + (w.title || '') + ' ';
      if (t.length > ww - 10) t = t.slice(0, Math.max(0, ww - 10));
      str(ox + Math.floor((ww - t.length) / 2), oy, t, fr, C.win);
      for (y = 0; y < hh - 2 && y < w.lines.length; y++) {
        var ln = w.lines[y] || '';
        // A wide glyph (East Asian wide, as in the kaomoji's つ) takes two cells, as in a terminal. Glyphs are drawn
        // after the row's paper, so a fallback-font glyph a little wider than its cell is not cut by its neighbour.
        var gl = [], cx = 0;
        for (x = 0; x < ln.length && cx < ww - 2; x++) { var cw2 = WIDE.test(ln[x]) ? 2 : 1; gl.push([cx, ln[x]]); cx += cw2; }
        for (x = 0; x < Math.min(cx, ww - 2); x++) cell(ox + 1 + x, oy + 1 + y, ' ', w.ink || C.text, C.win);
        gl.forEach(function (q) { if (SHADE[q[1]]) cell(ox + 1 + q[0], oy + 1 + y, q[1], w.ink || C.text, C.win); else if (q[1] !== ' ') { g.fillStyle = w.ink || C.text; g.fillText(q[1], (ox + 1 + q[0]) * cw, (oy + 1 + y) * ch + 1); } });
      }
    }
    // the bars last: a shadow may reach the status line
    for (x = 0; x < cols; x++) { cell(x, 0, ' ', C.barInk, C.bar); cell(x, rows - 1, ' ', C.barInk, C.bar); }
    str(1, 0, ' File  Window  View  Help', C.barInk, C.bar);
    str(1, rows - 1, ' Alt-X Exit  F6 Next  Alt-F3 Close', C.barInk, C.bar);
  };
  root.NanoScreen = Screen;
})(typeof window !== 'undefined' ? window : this);
