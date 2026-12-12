// Live blocks for the Lenses tab's Follow mode: a browser port of fetch_rich.py. NanoLive.latest(after) resolves to the
// newest block in rich.js's shape when its number is above `after`, to null when there is no newer one, and rejects
// when the page cannot reach the network (a published artifact): the caller then replays the recorded blocks.
// Public node and openchain signature lookup; no key.
(function (root) {
  var RPC = 'https://ethereum-rpc.publicnode.com', SIG = 'https://api.openchain.xyz/signature-database/v1/lookup?filter=true&function=';
  var TRANSFER = '0xddf252ad1be2c89b69c2b068fc378daa952ba7f163c4a11628f55a4df523b3ef', names = {}, syms = {};
  function rpc(method, params) {
    return fetch(RPC, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ jsonrpc: '2.0', id: 1, method: method, params: params }) })
      .then(function (r) { return r.json(); }).then(function (j) { return j.result; });
  }
  function hexBytes(h) { var o = []; for (var i = 2; i + 1 < h.length; i += 2) o.push(parseInt(h.substr(i, 2), 16)); return o; }
  function utf8(bytes) { try { return new TextDecoder('utf-8', { fatal: true }).decode(new Uint8Array(bytes)); } catch (e) { return null; } }
  function abiString(h) {
    if (!h || h === '0x') return '';
    var b = hexBytes(h), s;
    if (b.length === 32) s = utf8(b.filter(function (x) { return x; }));
    else { var n = 0; for (var i = 60; i < 64; i++) n = n * 256 + (b[i] || 0); s = utf8(b.slice(64, 64 + Math.min(n, 64))); }
    return (s || '').replace(/[^\x20-\x7e]/g, '').trim().slice(0, 14);
  }
  function readable(inp) {
    if (!inp || inp.length < 10) return '';
    var s = utf8(hexBytes(inp)); if (s === null) return '';
    s = s.replace(/^\0+|\0+$/g, '').trim();
    if (s.length >= 4 && !/[\x00-\x1f\x7f]/.test(s) && (s.match(/[A-Za-z]/g) || []).length >= s.length * 0.5) return s.slice(0, 160);
    return '';
  }
  function extraText(h) {   // the builder's tag in extraData, when it is printable text
    var s = String.fromCharCode.apply(null, hexBytes(h || '0x'));
    s = s.replace(/[^\x20-\x7e]/g, ' ').replace(/\s+/g, ' ').trim();
    return (s.match(/[A-Za-z]/g) || []).length >= 3 ? s.slice(0, 32) : '';
  }
  function symbol(addr) {
    if (addr in syms) return Promise.resolve(syms[addr]);
    return rpc('eth_call', [{ to: addr, data: '0x95d89b41' }, 'latest']).then(abiString, function () { return ''; })
      .then(function (s) { return s || rpc('eth_call', [{ to: addr, data: '0x06fdde03' }, 'latest']).then(abiString, function () { return ''; }); })
      .then(function (s) { return (syms[addr] = s || ''); });
  }
  function build(b, receipts) {
    var rc = {}, base = parseInt(b.baseFeePerGas || '0x0', 16), ents = [], idx = {}, called = {}, txs = [], xfers = [], texts = [], want = {}, topics = [], tidx = {};
    (receipts || []).forEach(function (r) { rc[r.transactionHash] = r; });
    function ent(a) { a = (a || '0x0').toLowerCase(); if (!(a in idx)) { idx[a] = ents.length; ents.push([a, 0]); } return idx[a]; }
    var txh = [], miner = ent(b.miner);
    b.transactions.forEach(function (t) {
      txh.push(t.hash);
      var r = rc[t.hash] || {}, inp = t.input || '0x', txt = readable(inp);
      if (txt) texts.push(txt);
      var m = inp.length >= 10 && !txt ? inp.slice(0, 10) : '';
      if (m && !(m in names)) want[m] = 1;
      var f = ent(t.from), to = ent(t.to || '0xcreate');
      if (m) { ents[to][1] = 1; called[to] = (called[to] || 0) + 1; }
      var tip = Math.max(0, parseInt(r.effectiveGasPrice || t.gasPrice || '0x0', 16) - base) / 1e9;
      // fields 7-11: calldata length in bytes, a 4-byte seed folded from the calldata (FNV-1a), the full selector,
      // event topic0s as [index into topics, count], and printable runs of 5+ ASCII bytes inside the calldata
      var cd = hexBytes(inp), h = 0x811c9dc5, ev = {};
      cd.forEach(function (v) { h = Math.imul(h ^ v, 16777619) >>> 0; });
      var frag = txt ? '' : (String.fromCharCode.apply(null, cd.slice(4, 4096)).match(/[A-Za-z][\x20-\x7e]{4,}/g) || []).filter(function (x) { return (x.match(/[A-Za-z]/g) || []).length >= 4; }).slice(0, 2).join(' / ').slice(0, 40);
      (r.logs || []).forEach(function (lg) { var k = (lg.topics || [])[0]; if (k) { if (!(k in tidx)) { tidx[k] = topics.length; topics.push(k); } ev[tidx[k]] = (ev[tidx[k]] || 0) + 1; } });
      txs.push([f, to, Math.round(parseInt(t.value, 16) / 1e14) / 1e4, Math.floor(parseInt(r.gasUsed || '0x0', 16) / 1000), Math.round(tip * 1000) / 1000, m, (r.status || '0x1') === '0x1' ? 1 : 0,
        cd.length, ('0000000' + h.toString(16)).slice(-8), m, Object.keys(ev).map(function (k) { return [+k, ev[k]]; }), frag]);
      (r.logs || []).forEach(function (lg) {
        var tp = lg.topics || [];
        if (tp.length === 3 && tp[0] === TRANSFER && xfers.length < 400) {
          var tok = ent(lg.address); ents[tok][1] = 1; called[tok] = (called[tok] || 0) + 1;
          xfers.push([tok, ent('0x' + tp[1].slice(26)), ent('0x' + tp[2].slice(26))]);
        }
      });
    });
    var top = Object.keys(called).sort(function (x, y) { return called[y] - called[x]; }).slice(0, 14).map(Number), sel = Object.keys(want);
    var lookups = top.map(function (i) { return symbol(ents[i][0]).then(function (s) { if (s) ents[i].push(s); }); });
    for (var i = 0; i < sel.length; i += 40) {
      lookups.push(fetch(SIG + sel.slice(i, i + 40).join(',')).then(function (r) { return r.json(); }).then(function (j) {
        var fn = (j.result || {}).function || {};
        Object.keys(fn).forEach(function (s) { names[s] = fn[s] && fn[s][0] ? fn[s][0].name.split('(')[0] : ''; });
      }, function () {}));
    }
    return Promise.all(lookups).then(function () {
      txs.forEach(function (t) { if (t[5]) { var nm = names[t[5]]; t[9] = nm ? '' : t[5]; t[5] = nm || t[5].slice(0, 6); } });
      return { number: parseInt(b.number, 16), hash: b.hash, time: parseInt(b.timestamp, 16), full: Math.round(parseInt(b.gasUsed, 16) / parseInt(b.gasLimit, 16) * 1000) / 1000,
        baseFeeGwei: Math.round(base / 1e6) / 1e3, txs: txs, xfers: xfers, texts: texts.slice(0, 10), live: true, txh: txh, miner: miner, extra: extraText(b.extraData), parent: b.parentHash, stateRoot: b.stateRoot, topics: topics,
        addrs: ents.map(function (e) { return e[0]; }),
        ents: ents.map(function (e) { return [e.length > 2 ? e[2] : e[0].slice(0, 6) + '…' + e[0].slice(-2), e[1], e.length > 2 ? 1 : 0]; }) };
    });
  }
  function latest(after) {
    return rpc('eth_getBlockByNumber', ['latest', true]).then(function (b) {
      if (!b || !b.transactions) throw new Error('no block');
      if (parseInt(b.number, 16) <= (after || 0)) return null;
      return rpc('eth_getBlockReceipts', [b.number]).then(function (rcp) { return build(b, rcp); });
    });
  }
  // one block in full by number (the wall opens a past block in the Now view)
  function byNumber(n) {
    var h = '0x' + n.toString(16);
    return rpc('eth_getBlockByNumber', [h, true]).then(function (b) {
      if (!b || !b.transactions) throw new Error('no block ' + n);
      return rpc('eth_getBlockReceipts', [h]).then(function (rcp) { return build(b, rcp); });
    });
  }
  // a JSON-RPC batch: calls is [[method, params], ...]; answers come back in the same order (null for an error)
  function batch(calls) {
    return fetch(RPC, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(calls.map(function (c, i) { return { jsonrpc: '2.0', id: i, method: c[0], params: c[1] }; })) })
      .then(function (r) { if (!r.ok) throw new Error('rpc ' + r.status); return r.json(); })
      .then(function (js) { var o = []; (Array.isArray(js) ? js : [js]).forEach(function (j) { o[j.id] = j.result === undefined ? null : j.result; }); return o; });
  }
  // event names for a block's topic0s (the Whispers experiment): openchain's event lookup, one request per 40
  // unknown topics, every answer kept in `evnames` for the page's life. Resolves to {topic: 'Swap', ...}.
  var EVT = 'https://api.openchain.xyz/signature-database/v1/lookup?filter=true&event=', evnames = {};
  function events(b) {
    var want = (b.topics || []).filter(function (k) { return !(k in evnames); }), jobs = [];
    for (var i = 0; i < want.length; i += 40) (function (part) {
      jobs.push(fetch(EVT + part.join(',')).then(function (r) { return r.json(); }).then(function (j) {
        var ev = (j.result || {}).event || {};
        part.forEach(function (k) { evnames[k] = ev[k] && ev[k][0] ? ev[k][0].name.split('(')[0] : ''; });
      }, function () {}));
    })(want.slice(i, i + 40));
    return Promise.all(jobs).then(function () { var o = {}; (b.topics || []).forEach(function (k) { o[k] = evnames[k] || ''; }); return o; });
  }
  root.NanoLive = { events: events, latest: latest, byNumber: byNumber, batch: batch, rpc: rpc };
})(typeof window !== 'undefined' ? window : globalThis);
