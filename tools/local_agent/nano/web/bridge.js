// Put into the demo's copy of the film page (build.py): the page's parent drives the live stage by postMessage,
// so the demo works whether or not the two frames share an origin.
//   {nano: 'run', id, lines: [...]} -> {nano: 'ran', id, results: [...]}   ('' for each line that ran)
//   {nano: 'info', id}              -> {nano: 'info', id, cols, rows, windows}
// When the engine is up it posts {nano: 'ready', cols, rows, windows}.
(function () {
  function info() {
    var t = window.wwdosTerm || {}, s = window.wwdosStage;
    return { cols: t.cols || 80, rows: t.rows || 25, windows: s ? s.windows() : [] };
  }
  window.addEventListener('message', function (e) {
    var m = e.data || {}, s = window.wwdosStage;
    if (!s || !m.nano) return;
    if (m.nano === 'run') {
      var results = (m.lines || []).map(function (l) { try { return s.run(l); } catch (err) { return String(err); } });
      // the engine applies queued lines at its next idle: answer after it has had a frame
      setTimeout(function () { e.source.postMessage({ nano: 'ran', id: m.id, results: results }, '*'); }, 40);
    } else if (m.nano === 'info') {
      var o = info(); o.nano = 'info'; o.id = m.id;
      e.source.postMessage(o, '*');
    }
  });
  var tries = 0, iv = setInterval(function () {
    var s = window.wwdosStage;
    if (s && s.run('hint |') !== 'the app is not up yet' && (s.windows().length || ++tries > 50)) {
      clearInterval(iv);
      var o = info(); o.nano = 'ready';
      window.parent.postMessage(o, '*');
    }
  }, 100);
})();
