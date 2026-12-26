#!/usr/bin/env node
// Reads Wib and Wob's small voice from its token page on Base, checks its sha256 and writes
// voice/wibwob-voice.bin (or the path given). git ignores it because this
// script fetches it. Where it comes from and where we use it: docs/voices.md.
//
// usage: node tools/voice/fetch_voice.mjs [out]
import { mkdirSync, writeFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

if (process.argv.includes('-h') || process.argv.includes('--help')) {
  console.log('usage: node tools/voice/fetch_voice.mjs [out]\nReads the small voice from Base into voice/wibwob-voice.bin.');
  process.exit(0);
}
const here = dirname(fileURLToPath(import.meta.url));
const out = resolve(process.argv[2] || resolve(here, '../../voice/wibwob-voice.bin'));
const packed = await createRequire(import.meta.url)('./small_voice.js').fromChain();
mkdirSync(dirname(out), { recursive: true });
writeFileSync(out, packed);
console.log(`${out}: ${packed.length} bytes, sha256 as expected`);
