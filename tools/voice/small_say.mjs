#!/usr/bin/env node
// The small voice behind the options of macOS `say` that the desk uses (app/sound/voice.cpp), so a machine
// without `say` can speak:
//   small_say.mjs -v '?'                                  the two voices
//   small_say.mjs -v <voice> [-r <wpm>] -o out.wav [--file-format=WAVE --data-format=LEI16@22050] <words>
// The voice's file is $WWDOS_VOICE_FILE, else voice/wibwob-voice.bin (tools/voice/fetch_voice.mjs writes it).
import { readFileSync, renameSync, writeFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const VOICES = { 'Sandy (English (UK))': 'wib', 'Grandpa (English (UK))': 'wob' };
const args = process.argv.slice(2);
const opt = (name) => { const i = args.indexOf(name); return i < 0 ? undefined : args[i + 1]; };
const fail = (why) => { console.error(`small_say: ${why}`); process.exit(1); };

if (args.length === 0 || args.includes('--help')) {
  console.log("usage: small_say.mjs -v '?' | -v <voice> [-r <wpm>] -o out.wav <words>");
  process.exit(args.length ? 0 : 2);
}
const voice = opt('-v');
if (voice === '?') {
  for (const v of Object.keys(VOICES)) console.log(`${v} en_GB    # Hello! My name is ${v.split(' ')[0]}.`);
  process.exit(0);
}
const out = opt('-o'), words = args[args.length - 1];
if (!VOICES[voice]) fail(`no voice called ${voice}`);
if (!out) fail('no -o file');

const root = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const small = createRequire(import.meta.url)('./small_voice.js');
const speak = await small.start(await small.check(readFileSync(process.env.WWDOS_VOICE_FILE || resolve(root, 'voice/wibwob-voice.bin'))))
  .catch((e) => fail(e.message));
const pcm = Buffer.from(speak(VOICES[voice], words, Number(opt('-r')) || 200).buffer);
const head = Buffer.alloc(44);
head.write('RIFF', 0); head.writeUInt32LE(36 + pcm.length, 4); head.write('WAVEfmt ', 8);
head.writeUInt32LE(16, 16); head.writeUInt16LE(1, 20); head.writeUInt16LE(1, 22);
head.writeUInt32LE(small.RATE, 24); head.writeUInt32LE(small.RATE * 2, 28); head.writeUInt16LE(2, 32); head.writeUInt16LE(16, 34);
head.write('data', 36); head.writeUInt32LE(pcm.length, 40);
writeFileSync(out + '.part', Buffer.concat([head, pcm]));
renameSync(out + '.part', out);   // whole or not there
