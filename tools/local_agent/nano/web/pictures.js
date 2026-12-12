// Artwork picker for the `picture` and `primer` statements: a port of art.py's Picker over window.NANO_ART
// (art.js, written by `python3 tools/local_agent/nano/art.py js web/art.js`). Wib&Wob primers plus Joan G. Stark's
// (jgs) pieces; a jgs piece keeps its signature and opens titled with its name and "(jgs)".
// blockWords(block) turns an Ethereum block into many words for pictures: method names, token symbols, events.
(function (root) {
  function makePicker(data, primerOnly) {
    var cat = data.pieces.filter(function (e) { return !primerOnly || e.kind === 'primer'; });
    var stop = new Set(data.stop), syn = data.syn, byName = {}, index = {};
    cat.forEach(function (e, i) {
      byName[e.name] = e;
      e.words.forEach(function (w) { (index[w] = index[w] || []).push(i); });
    });
    function wordsOf(s) {
      var out = [];
      (String(s).toLowerCase().match(/[a-z0-9]+/g) || []).forEach(function (w) {
        if (stop.has(w) || w.length < 2) return;
        out.push(w);
        if (w.length > 3 && /s$/.test(w) && !/ss$/.test(w)) out.push(w.slice(0, -1));
      });
      return out;
    }
    function scores(ws) {
      var sc = {};
      ws.forEach(function (w, k) {
        (index[w] || []).forEach(function (i) {
          var pos = cat[i].words.indexOf(w);
          sc[i] = (sc[i] || 0) + 3 / (1 + pos) + 1 + (k === 0 ? 0.5 : 0);
        });
      });
      return sc;
    }
    function rand(xs) { return xs[Math.floor(Math.random() * xs.length)]; }
    return {
      size: cat.length,
      wordsOf: wordsOf,
      has: function (text) {
        var ws = wordsOf(text);
        if (Object.keys(scores(ws)).length) return true;
        var alt = [];
        ws.forEach(function (w) { (syn[w] || []).forEach(function (s) { alt.push(s); }); });
        return Object.keys(scores(alt)).length > 0;
      },
      pick: function (text, used) {
        used = used || new Set();
        var name = String(text).trim().toLowerCase().replace(/ - /g, '-').replace(/ /g, '-');
        if (byName[name] && !used.has(byName[name].id)) return byName[name];
        var ws = wordsOf(text).filter(function (w) { return w !== 'any'; });
        var free = cat.filter(function (e) { return !used.has(e.id); });
        if (!free.length) free = cat;
        if (!ws.length) return rand(free);
        var sc = scores(ws);
        if (!Object.keys(sc).length) {
          var alt = [];
          wordsOf(text).forEach(function (w) { (syn[w] || []).forEach(function (s) { alt.push(s); }); });
          sc = scores(alt);
        }
        var ids = Object.keys(sc).map(Number);
        var ranked = ids.filter(function (i) { return !used.has(cat[i].id); });
        if (!ranked.length) ranked = ids;
        if (!ranked.length) return rand(free);
        ranked.sort(function (a, b) { return sc[b] - sc[a] || a - b; });
        var best = sc[ranked[0]];
        return cat[rand(ranked.filter(function (i) { return sc[i] >= best - 0.01; }).slice(0, 6))];
      }
    };
  }

  var pickers = null;
  function get(primerOnly) {
    if (!root.NANO_ART) return null;
    if (!pickers) pickers = [makePicker(root.NANO_ART, false), makePicker(root.NANO_ART, true)];
    return pickers[primerOnly ? 1 : 0];
  }

  // Words from a block, most telling first: method names (split from camelCase), token symbols, event names.
  // A block object as chain.js / blocks.js hold it: {txs: [{method, symbol, ...}], ...}; unknown fields are skipped.
  function blockWords(block, limit) {
    var seen = new Set(), out = [];
    function add(s) {
      String(s || '').replace(/([a-z])([A-Z])/g, '$1 $2').split(/[^A-Za-z0-9]+/).forEach(function (w) {
        w = w.toLowerCase();
        if (w.length < 3 || /^\d+$/.test(w) || /^0x/.test(w) || seen.has(w)) return;
        seen.add(w); out.push(w);
      });
    }
    (block.methods || []).forEach(add);
    (block.symbols || []).forEach(add);
    (block.events || []).forEach(add);
    (block.txs || []).forEach(function (t) { add(t.method || t.fn || t.name); add(t.symbol); add(t.event); });
    if (block.extra) add(block.extra);
    return out.slice(0, limit || 40);
  }

  // A program of `picture` statements, one per word that has an artwork (camelCase split: swapExactTokensForETH ->
  // swap, tokens, eth), n of them (at most 8, the variables $a-$h); short lists repeat words chosen by the bytes.
  function plan(texts, n, bytes) {
    var pk = get(false);
    if (!pk) return '';
    var seen = new Set(), ws = [];
    texts.forEach(function (s) {
      String(s || '').replace(/([a-z])([A-Z])/g, '$1 $2').toLowerCase().split(/[^a-z]+/).forEach(function (w) {
        if (w.length > 2 && !seen.has(w) && !/^(for|exact|supporting|fee|by|order|id|from|efficient|hum|the|and)$/.test(w) && pk.has(w)) {
          seen.add(w); ws.push(w);
        }
      });
    });
    if (!ws.length) return '';
    n = Math.max(1, Math.min(8, n));
    var pick = ws.slice(0, n);
    for (var i = 0; pick.length < n; i++) pick.push(ws[(bytes && bytes.length ? bytes[i % bytes.length] : i) % ws.length]);
    return pick.map(function (w, k) { return 'picture $' + 'abcdefgh'[k] + ' " ' + w + ' "'; }).join(' ; ');
  }

  root.NanoArt = { picker: get, blockWords: blockWords, plan: plan };
})(typeof window !== 'undefined' ? window : globalThis);
