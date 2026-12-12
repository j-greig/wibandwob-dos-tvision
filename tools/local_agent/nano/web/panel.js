// A small collapsible panel: a title bar with an open/closed toggle, and a body. No page-specific code.
// Markup:  <section data-panel="Feed" [data-closed] [data-grow]> ...body... </section>   then Panel.upgrade(document)
// Script:  var p = Panel.create({ title: 'Feed', open: true, grow: false }); parent.appendChild(p.el); p.body.textContent = '…';
// A panel fires 'panel:toggle' on its element (detail.open) when it opens or closes.
(function (root) {
  'use strict';
  function make(el, title, open, grow) {
    el.classList.add('pnl');
    if (grow) el.classList.add('pnl-grow');
    var bar = document.createElement('button'), body = document.createElement('div');
    bar.type = 'button'; bar.className = 'pnl-bar';
    body.className = 'pnl-body';
    while (el.firstChild) body.appendChild(el.firstChild);
    el.appendChild(bar); el.appendChild(body);
    var api = {
      el: el, body: body, bar: bar,
      title: function (t) { if (t != null) { title = String(t); draw(); } return title; },
      open: function (v) { if (v != null) { open = !!v; draw(); el.dispatchEvent(new CustomEvent('panel:toggle', { detail: { open: open } })); } return open; },
      toggle: function () { return api.open(!open); }
    };
    function draw() {
      bar.textContent = '';
      var mark = document.createElement('span'), name = document.createElement('span');
      mark.className = 'pnl-mark'; mark.textContent = open ? '[−]' : '[+]';
      name.className = 'pnl-title'; name.textContent = title;
      bar.appendChild(mark); bar.appendChild(name);
      bar.setAttribute('aria-expanded', String(open));
      el.classList.toggle('pnl-closed', !open);
      body.hidden = !open;
    }
    bar.addEventListener('click', function () { api.toggle(); });
    el._panel = api;
    draw();
    return api;
  }
  function create(o) {
    o = o || {};
    var el = document.createElement('section');
    if (o.id) el.id = o.id;
    return make(el, o.title || '', o.open !== false, !!o.grow);
  }
  function upgrade(scope) {
    var out = {};
    (scope || document).querySelectorAll('[data-panel]').forEach(function (el) {
      if (el._panel) { out[el.id || el.dataset.panel] = el._panel; return; }
      out[el.id || el.dataset.panel] = make(el, el.dataset.panel, !el.hasAttribute('data-closed'), el.hasAttribute('data-grow'));
    });
    return out;
  }
  root.Panel = { create: create, upgrade: upgrade, of: function (el) { return el && el._panel; } };
})(typeof window !== 'undefined' ? window : this);
