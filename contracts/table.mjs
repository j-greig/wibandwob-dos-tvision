// Writes app/house_table.h from house.json, so the desk and the contract's tests cannot differ. usage: node contracts/table.mjs [--check]
import { readFileSync, writeFileSync } from 'node:fs';
const at = f => new URL(f, import.meta.url), t = JSON.parse(readFileSync(at('house.json'), 'utf8'));
const row = (name, list) => `const char* const ${name}[] = {${list.map(s => JSON.stringify(s)).join(', ')}};\n`;
const bits = t.bytes[0].bits.map((b, i) => `const unsigned k${b[0].toUpperCase()}${b.slice(1)} = ${1 << i};\n`).join('');
const text = `// Written by contracts/table.mjs from contracts/house.json. Change that, not this.
#pragma once
namespace house {
const int kRooms = ${t.rooms};
// Byte 0 of a room's four: ${t.bytes[0].says}.
${bits}// Bytes 1 to 3: ${t.bytes.slice(1).map(b => b.says).join('; ')}.
enum Byte { kWay, kPaper, kTable, kCalls };
${row('kThings', t.bytes[2].things)}// What each room gives the whole house, from the first.
enum Gives { kNothing, ${t.gives.map(g => 'k' + g.name.replace(/(^| )(\w)/g, (_, a, c) => c.toUpperCase())).join(', ')} };
}  // namespace house
`;
const file = at('../app/house_table.h');
if (process.argv[2] === '--check') { if (readFileSync(file, 'utf8') !== text) { console.error('app/house_table.h is old: node contracts/table.mjs'); process.exit(1); } } else writeFileSync(file, text);
