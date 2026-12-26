// embed/portrait.html as one file that opens from anywhere, a phone's Files app too.
// usage: node embed/one-file.mjs OUT.html [--voice voice/wibwob-voice.bin]      (with the voice in it: never commit it, docs/voices.md)
// needs esbuild (ESBUILD=its folder, if node cannot find it)
import { createRequire } from 'node:module';
import { readFileSync, writeFileSync } from 'node:fs';
import { gzipSync } from 'node:zlib';
import { dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const { buildSync } = createRequire(import.meta.url)(process.env.ESBUILD || 'esbuild');
const here = dirname(fileURLToPath(import.meta.url)), page = readFileSync(here + '/portrait.html', 'utf8');
const [, code] = /<script type="module">([\s\S]*?)<\/script>/.exec(page);
const desk = gzipSync(readFileSync(here + '/desk/wwdos-webgl.html'), { level: 9 }).toString('base64');
const unpack = `const DESK = URL.createObjectURL(await new Response(new Blob([Uint8Array.from(atob(document.getElementById('desk-gz').textContent), c => c.charCodeAt(0))]).stream().pipeThrough(new DecompressionStream('gzip'))).blob());\n`;
const js = buildSync({ stdin: { contents: unpack + code.replace("'desk/wwdos-webgl.html'", 'DESK'), resolveDir: here }, bundle: true, format: 'esm', write: false }).outputFiles[0].text;
const safe = s => s.replace(/<\/script/g, '<\\/script');
const voice = process.argv[3] === '--voice' ? `<script>window.VOICE64 = '${readFileSync(process.argv[4]).toString('base64')}';</script>\n` : '';
const out = page.replace('<script src="../tools/voice/small_voice.js"></script>', () => `${voice}<script>${safe(readFileSync(here + '/../tools/voice/small_voice.js', 'utf8'))}</script>`).replace(/<script src="wibwob-embed.js"([^>]*)><\/script>/, (_, more) => `<script${more}>${safe(readFileSync(here + '/wibwob-embed.js', 'utf8'))}</script>\n<script id="desk-gz" type="application/octet-stream">${desk}</script>`)
  .replace(/<script type="module">[\s\S]*?<\/script>/, () => `<script type="module">${safe(js)}</script>`);
writeFileSync(process.argv[2], out);
console.log(process.argv[2], (out.length / 1e6).toFixed(1), 'MB');
