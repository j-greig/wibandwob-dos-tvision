/*
 * Five programs from play.core by Andreas Gysin (ertdfgcvb), https://github.com/ertdfgcvb/play.core
 * Copyright Andreas Gysin. Licensed under the Apache License, Version 2.0 (see playcore-LICENSE.txt).
 *
 * Modified for the WibWob-DOS cabinet: each program's main() is lifted out of its ES module, the play.core
 * runner, Desktop window and colour output are removed, and each takes a seed (from the block hash bytes)
 * that sets its constants. The character patterns and formulas are the originals.
 *   Sin Sin (demos/sinsin_wave.js)   Mod Xor (demos/mod_xor.js)   Plasma (demos/plasma.js)
 *   Spiral (demos/spiral.js, after a shader by ahihi)   10 PRINT (basics/10print.js)
 */
(function (root) {
  'use strict';
  var sin = Math.sin, cos = Math.cos, floor = Math.floor, abs = Math.abs, round = Math.round, PI = Math.PI, TAU = PI * 2;
  function len(x, y) { return Math.sqrt(x * x + y * y); }
  // c: { x, y } cell in the box; k: { time ms, frame, cols, rows, aspect }; s: seed bytes (0-255)
  var P = {
    sinsin: { title: 'Sin Sin', pattern: '┌┘└┐╰╮╭╯', main: function (c, k, s) {
      var t = k.time * 0.0005 + s[0], o = sin(c.y * c.x * sin(t) * (0.002 + s[1] / 255 * 0.002) + c.y * 0.01 + t) * (12 + s[2] % 16);
      return round(abs(c.x + c.y + o)) % 8;
    } },
    modxor: { title: 'Mod Xor', pattern: '└┧─┨┕┪┖┫┘┩┙┪━', main: function (c, k, s) {
      var t1 = floor(k.frame / 2), t2 = floor(k.frame / 128) + s[0], x = c.x, y = c.y + t1, m = t2 * 2 % 30 + 31;
      var i = (x + y ^ x - y) % m & 1;
      return (t2 + i) % 13;
    } },
    plasma: { title: 'Plasma', pattern: '$?01▄abc+-><:. ', main: function (c, k, s) {
      var t1 = k.time * 0.0009 + s[0], m = Math.min(k.cols, k.rows) || 1;
      var stx = 2 * (c.x - k.cols / 2) / m * k.aspect, sty = 2 * (c.y - k.rows / 2) / m;
      var v1 = sin((c.x * sin(t1) + c.y * cos(t1)) * (0.06 + s[1] / 255 * 0.04));
      var v2 = cos(len(stx - sin(-t1), sty - cos(-t1)) * 4);
      return Math.min(14, floor((v1 + v2 + 2) / 4 * 15));
    } },
    spiral: { title: 'Spiral', pattern: '▅▃▁?ab012:. ', main: function (c, k, s) {
      var t = k.time * 0.0006 + s[0], m = Math.min(k.cols, k.rows) || 1;
      var stx = 2 * (c.x - k.cols / 2) / m * k.aspect, sty = 2 * (c.y - k.rows / 2) / m, r = len(stx, sty) || 0.001;
      var turn = Math.atan2(sty, stx) / TAU + 0.03 * TAU * t, nsub = 1 + s[1] % 3 * 0.5, tsub = nsub * turn % nsub;
      var ts = tsub + 0.1 * sin(3 * t) * sin(50 * (Math.pow(r, 0.1) - 0.4 * t));
      var it = floor(12 * ts % 12), ir = floor(1.5 / Math.pow(r * 0.5, 0.6) + 5 * t);
      return ((it + ir) % 12 + 12) % 12;
    } },
    tenprint: { title: '10 PRINT', pattern: '╱╲', main: function (c, k, s) {
      // the original draws once with Math.random(); here the hash bytes are the dice, and one row scrolls in per second
      var y = c.y + floor(k.time / 1000), h = (c.x * 374761393 + y * 668265263 + s[0] * 2246822519 + s[1]) | 0;
      h = (h ^ (h >>> 13)) * 1274126177 | 0;
      return (h >>> 16) & 1;
    } }
  };
  // which program a method family runs
  var BY_KIND = { xf: 'sinsin', sw: 'modxor', mi: 'plasma', bu: 'plasma', sd: 'tenprint', ap: 'spiral', ot: 'spiral', fl: 'spiral' };
  root.NanoPlay = { P: P, BY_KIND: BY_KIND };
})(typeof window !== 'undefined' ? window : globalThis);
