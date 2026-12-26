// Writes app/house_table.h from house.json, so the desk and the contract's tests cannot differ. usage: node contracts/table.mjs [--check]
import { readFileSync, writeFileSync } from 'node:fs';
const at = f => new URL(f, import.meta.url), t = JSON.parse(readFileSync(at('house.json'), 'utf8'));
const text = `// Written by contracts/table.mjs from contracts/house.json. Change that, not this.
#pragma once
namespace house {
const int kHouses = ${t.houses};
// Byte 0 of a house's four: ${t.bytes[0].says}. The rest: ${t.bytes[1].says}.
${t.bytes[0].bits.map((b, i) => `const unsigned k${b[0].toUpperCase()}${b.slice(1)} = ${1 << i};\n`).join('')}}  // namespace house
`;
const file = at('../app/house_table.h');
if (process.argv[2] === '--check') { if (readFileSync(file, 'utf8') !== text) { console.error('app/house_table.h is old: node contracts/table.mjs'); process.exit(1); } } else writeFileSync(file, text);
