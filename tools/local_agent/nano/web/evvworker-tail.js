// Appended to OpenEVV's evv.js to make evv/evvworker.js (build_cabinet.py --evv). The engine runs in this worker so a
// line's synthesis never stalls the page. A threaded build starts its own threads from this same file, named
// 'em-pthread-N'; only the first worker answers the page.
if (typeof self !== 'undefined' && !/^em-pthread/.test(self.name || '')) {
  var evvReady = EVV({ print: function () {}, printErr: function () {} });
  evvReady.then(function () { postMessage({ ready: true }); }, function (e) { postMessage({ ready: false, error: String(e && e.message || e) }); });
  self.onmessage = function (e) {
    var id = e.data.id, args = e.data.args;
    evvReady.then(function (m) {
      var rc = -1, buf = null;
      try { try { m.FS.unlink('/say.wav'); } catch (x) {} rc = m.callMain(args); if (rc === 0) buf = m.FS.readFile('/say.wav').slice().buffer; } catch (err) { rc = -1; }
      postMessage({ id: id, rc: rc, buf: buf }, buf ? [buf] : []);
    });
  };
}
