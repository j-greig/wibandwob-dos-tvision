// Run the script inside a WibWob-DOS PDF without a viewer: errors a viewer hides are printed, and so is the screen.
//   node kernel/tools/pdf_dry_run.mjs dist-web/wwdos.pdf [KEY ...]
// A KEY is a button's name (F9, Enter, Esc) or any other text, which is typed. Exits 1 when the script threw.
import fs from 'node:fs';
import vm from 'node:vm';
import zlib from 'node:zlib';

const [, , file, ...keys] = process.argv;
if (!file) { console.error('usage: pdf_dry_run.mjs FILE.pdf [KEY ...]'); process.exit(2); }
const wait = ms => new Promise(r => setTimeout(r, ms));

// The script is the largest compressed stream in the file.
function script(pdf) {
  let best = Buffer.alloc(0);
  for (let at = 0; (at = pdf.indexOf('stream\n', at)) >= 0; at += 7) {
    if (pdf.subarray(at - 3, at).toString() === 'end') continue;
    try {
      const s = zlib.inflateSync(pdf.subarray(at + 7, pdf.indexOf('endstream', at)));
      if (s.length > best.length) best = s;
    } catch { /* a font or a picture that is not compressed */ }
  }
  return best.toString('utf8');
}

let threw = 0;
const report = e => { threw++; console.log('THREW ' + String((e && e.stack) || e).split('\n').slice(0, 6).join('\n')); };
process.on('unhandledRejection', report);
process.on('uncaughtException', report);

const fields = {};
const page = {
  Date, Math, Promise,
  app: {
    setInterval: (s, ms) => setInterval(() => vm.runInContext(s, page), ms),
    setTimeOut: (s, ms) => setTimeout(() => vm.runInContext(s, page), ms),
    clearInterval() {},
  },
  getField: n => fields[n] ??= { value: '', buttonSetCaption() {}, setFocus() {} },
};
vm.createContext(page);
vm.runInContext(script(fs.readFileSync(file)), page);

const has = name => vm.runInContext(`Object.prototype.hasOwnProperty.call(WW_KEYS, ${JSON.stringify(name)})`, page);
await wait(4000);
for (const key of keys) {
  if (has(key)) vm.runInContext(`wwKeyName(${JSON.stringify(key)})`, page);
  else for (const ch of key) { vm.runInContext(`wwTypeChar(${JSON.stringify(ch)})`, page); await wait(40); }
  await wait(1000);
}
await wait(1000);
const { cols, rows, cells } = vm.runInContext('({ cols: WW.cols, rows: WW.rows, cells: WW.cur })', page);
for (let y = 0; y < rows; y++) {
  let line = '';
  for (let x = 0; x < cols; x++) { const g = cells[(y * cols + x) * 3] & 0x1fffff; if (g) line += String.fromCodePoint(g); }
  console.log(line.trimEnd());
}
process.exit(threw ? 1 : 0);
