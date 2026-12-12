// node web/test_parity.js nano.bin cases.jsonl  (cases: {goal, py}) -> how many JS programs equal Python's
const fs = require('fs'), Nano = require('./nano.js');
(async () => {
  const m = await Nano.load(fs.readFileSync(process.argv[2]));
  const rows = fs.readFileSync(process.argv[3], 'utf8').trim().split('\n').map(JSON.parse);
  let same = 0, t0 = Date.now();
  for (const r of rows) { const js = m.program(r.goal); if (js === r.py) same++; else console.log('DIFF', r.goal, '\n  py', r.py, '\n  js', js); }
  console.log(`${same}/${rows.length} equal, ${((Date.now() - t0) / rows.length).toFixed(0)} ms per request`);
})();
