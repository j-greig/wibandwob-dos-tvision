// Takes the drawings out of the page "One cat" for the desk (docs/house.md). The page draws them; this only writes down what it drew.
// usage: node tools/gap/one_cat.mjs PAGE.html OUT.txt
//        node tools/gap/one_cat.mjs PAGE.html --draw HOUSE STATE VISITS GIFT MINDING TICK     one sheet as the page draws it, for the test
import { readFileSync, writeFileSync } from 'node:fs';

const [page, out, ...ask] = process.argv.slice(2);
const html = readFileSync(page, 'utf8'), from = html.indexOf('const D=['), to = html.indexOf('// two neighbours both lit');
if (from < 0 || to < from) throw new Error('this is not the page, or it has changed: no drawings where they were');
// Only the part that holds drawings and rules is run, on a document that is not there.
const none = new Proxy(function () {}, { get: (_, k) => k === Symbol.toPrimitive ? () => 0 : none, apply: () => none });
const P = new Function('document', 'matchMedia', 'addEventListener', 'devicePixelRatio',
  html.slice(from, to) + ';return {D,TH,W,H,MOVE,GIFT,sheet,stir,visit,lend,days(n){visits=n}}')(none, () => ({ matches: false }), () => {}, 1);
const { D, TH, W, H } = P;

if (out === '--draw') {
  for (const line of readFileSync(0, 'utf8').trim().split('\n')) {
    const [n, k, visits, gift, minding, tick] = line.split(' ');
    P.days(+visits);
    let s = P.sheet(+n, k);
    if (+tick) s = P.stir(s, +n, k, +tick);
    if (+gift) s = P.visit(s, +n);
    s = P.lend(s, +n, +minding);
    for (const row of s) console.log(row.map(c => c.slice(0, -1)).join('') + '\t' + row.map(c => c.slice(-1)).join(''));
  }
} else {
  const L = [`one cat ${W} ${H}`], tab = (...a) => a.join('\t');
  // The runs of cells in which b is not a.
  const runs = (a, b) => b.forEach((row, y) => { for (let x = 0; x < W; x++) if (row[x] !== a[y][x]) { let e = x; while (e < W && row[e] !== a[y][e]) e++;
    L.push(tab('.', x, y, row.slice(x, e).map(c => c.slice(0, -1)).join(''), row.slice(x, e).map(c => c.slice(-1)).join(''))); x = e; } });
  P.days(0);
  D.forEach((d, n) => {
    L.push(tab('house', n, d.n, d.l), tab('at', ...d.at), tab('mind', ...TH.at[n]), tab('gift', P.GIFT[n].n, P.GIFT[n].a));
    d.text.forEach((r, y) => L.push(tab('row', r, d.col[y])));
    const base = d.text.map((r, y) => [...r].map((c, x) => c + d.col[y][x]));
    for (const k of Object.keys(d.d)) {
      L.push(tab('state', k));
      if (k === 'late') { for (const r of d.d[k]) L.push(tab('.', ...r)); continue; }
      const s = P.sheet(n, k);
      runs(base, s);
      L.push(tab('given', k));
      runs(s, P.visit(s, n));
    }
  });
  for (const [name, ink, rows] of TH.all) L.push(tab('thing', name, ink, ...rows));
  for (const [n, keys, a, c, y0, y1, b, e] of P.MOVE) L.push(tab('move', n, keys, a, c, y0, y1, b, e));
  writeFileSync(out, L.join('\n') + '\n');
  console.log(`${D.length} houses, ${L.length} lines, ${D.reduce((a, d) => a + Object.keys(d.d).length, 0)} states`);
}
