// The time view: each block's desk kept as a card, standing in an isometric file that runs from the top left (oldest)
// to the bottom right (the live desk, in front). NanoTimeline(canvas, source) draws it; push(label) keeps a picture of
// the source canvas as it is now, before the next block clears it. Click a card to lay it flat; click again to return.
(function (root) {
  'use strict';
  var COS = 0.927, SIN = 0.375, SNAP = 800, KEEP = 40;   // a 22 degree rise; pictures kept 800 px wide

  function Timeline(canvas, source) {
    this.cv = canvas; this.src = source; this.g = canvas.getContext('2d'); this.cards = []; this.label = '';
    this.t0 = 0; this.sel = null; this.hits = [];
    var self = this;
    new ResizeObserver(function () { self.size(); }).observe(canvas);
    this.size();
    canvas.addEventListener('click', function (e) {
      var r = canvas.getBoundingClientRect(), x = e.clientX - r.left, y = e.clientY - r.top;
      if (self.sel) { self.sel = null; return; }
      if (self.onpick && self.onpick() === false) return;
      for (var i = self.hits.length - 1; i >= 0; i--) {   // front card first
        var h = self.hits[i], dx = x - h.px, dy = y - h.py, u = dx / (COS * h.s), v = (dy + u * SIN * h.s) / h.s;
        if (u >= 0 && u <= h.w && v >= 0 && v <= h.h) { self.sel = h.card; return; }
      }
    });
    (function loop() { self.draw(); setTimeout(function () { requestAnimationFrame(loop); }, 70); })();
  }
  Timeline.prototype.size = function () {
    var r = this.cv.getBoundingClientRect(), d = window.devicePixelRatio || 1;
    this.W = r.width; this.H = r.height; this.cv.width = Math.round(r.width * d); this.cv.height = Math.round(r.height * d); this.dpr = d;
  };
  Timeline.prototype.push = function (label) {
    var s = this.src; if (!s.width || !s.height) return;
    var c = document.createElement('canvas'); c.width = SNAP; c.height = Math.round(SNAP * s.height / s.width);
    c.getContext('2d').drawImage(s, 0, 0, c.width, c.height);
    this.cards.push({ img: c, label: label || this.label });
    if (this.cards.length > KEEP) this.cards.shift();
    this.t0 = Date.now();
  };
  Timeline.prototype.draw = function () {
    var g = this.g, W = this.W, H = this.H, d = this.dpr;
    if (!W || !H || !this.src.width) return;
    g.setTransform(d, 0, 0, d, 0, 0); g.globalAlpha = 1; g.fillStyle = '#000'; g.fillRect(0, 0, W, H);
    var aspect = this.src.height / this.src.width, pad = Math.max(6, Math.min(W, H) * 0.04), lab = 13;
    // the front card: as large as leaves room for the file behind it
    var s = Math.min((H - pad * 2 - lab) * 0.62 / (aspect + SIN), W * 0.36 / COS);   // card width in px before the skew
    var cw = s * COS, rise = s * SIN, chh = s * aspect;
    var end = { x: W - pad - cw, y: H - pad - lab - chh }, start = { x: pad, y: pad + rise };
    var len = Math.hypot(end.x - start.x, end.y - start.y), least = Math.max(16, cw * 0.14);
    var room = Math.max(1, Math.floor(len / least)), shown = this.cards.slice(-room), n = shown.length;
    var gap = Math.max(least, Math.min(cw * (W > H * 4 ? 0.95 : 0.5), len / Math.max(1, n)));   // a few cards stand well apart; many close up
    var slide = Math.min(1, (Date.now() - this.t0) / 600); slide = 1 - Math.pow(1 - slide, 3);
    var self = this; this.hits = [];
    function at(k) {   // k steps behind the live card (0 = live)
      var f = Math.min(1, k * gap / len); return { x: end.x + (start.x - end.x) * f, y: end.y + (start.y - end.y) * f };
    }
    function card(img, p, alpha, label, live) {
      g.setTransform(d * COS * s / img.width, -d * SIN * s / img.width, 0, d * s * aspect / img.height, d * p.x, d * p.y);
      g.globalAlpha = alpha; g.drawImage(img, 0, 0);
      g.globalAlpha = Math.min(1, alpha + 0.25); g.strokeStyle = live ? '#ffffff' : '#aaaaaa'; g.lineWidth = img.width / s;
      g.strokeRect(0, 0, img.width, img.height);
      g.setTransform(d * COS, -d * SIN, 0, d, d * p.x, d * (p.y + chh));
      g.fillStyle = live ? '#ffffff' : '#aaaaaa'; g.font = '10px ui-monospace, Menlo, Consolas, monospace'; g.textBaseline = 'top';
      g.fillText(label, 2, 3);
    }
    for (var i = 0; i < n; i++) {
      var k = n - i, c = shown[i], a = at(k), b = at(k - 1);
      // a new block: every card steps one place back, and the picture of the desk as it was leaves the front
      var p = { x: b.x + (a.x - b.x) * slide, y: b.y + (a.y - b.y) * slide };
      var alpha = Math.max(0.28, 1 - (k - 1 + slide) * 0.75 / Math.max(4, room));
      card(c.img, p, alpha, c.label.replace(/^block /, ''), false);
      this.hits.push({ card: c, px: p.x, py: p.y, s: s, w: 1, h: aspect });
    }
    var front = at(0);
    g.globalAlpha = 1;
    card(this.src, { x: front.x, y: front.y - (1 - slide) * chh * 0.25 }, slide, (this.label.replace(/^block /, '') + ' now').trim(), true);
    g.setTransform(d, 0, 0, d, 0, 0); g.globalAlpha = 1;
    if (!n) { g.fillStyle = '#777'; g.font = '11px ui-monospace, Menlo, Consolas, monospace'; g.textBaseline = 'top'; g.fillText('each new block will leave its desk standing here', pad, pad); }
    if (this.sel) {   // one card laid flat
      var im = this.sel.img, fs = Math.min((W - pad * 2) / im.width, (H - pad * 2 - 16) / im.height), fx = (W - im.width * fs) / 2, fy = (H - 16 - im.height * fs) / 2;
      g.fillStyle = 'rgba(0,0,0,.82)'; g.fillRect(0, 0, W, H);
      g.drawImage(im, fx, fy, im.width * fs, im.height * fs); g.strokeStyle = '#fff'; g.lineWidth = 1; g.strokeRect(fx, fy, im.width * fs, im.height * fs);
      g.fillStyle = '#fff'; g.font = '11px ui-monospace, Menlo, Consolas, monospace'; g.textBaseline = 'top'; g.fillText(self.sel.label + ' · click to return', fx, fy + im.height * fs + 3);
    }
  };
  root.NanoTimeline = Timeline;
})(typeof window !== 'undefined' ? window : this);
