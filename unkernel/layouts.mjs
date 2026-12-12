import { existsSync, readFileSync } from "node:fs";
import { basename, join } from "node:path";

function readWindow(line, source) {
  const [cmd, ...args] = line.split(/\s+/);
  if (cmd !== "cmd:open_primer") throw new Error(`${source}: expected cmd:open_primer`);
  const fields = Object.fromEntries(args.map(arg => {
    const split = arg.indexOf("=");
    if (split < 1) throw new Error(`${source}: expected key=value`);
    return [arg.slice(0, split), decodeURIComponent(arg.slice(split + 1))];
  }));
  const { path } = fields;
  if (!path || basename(path) !== path || !path.endsWith(".txt")) throw new Error(`${source}: invalid primer`);
  // The guest may have several modules. Resolve bare names at build time.
  const matches = ["wibwob-2026", "example-primers"].map(m => `modules/${m}/primers/${path}`)
    .filter(file => existsSync(join(import.meta.dirname, "..", file)));
  if (matches.length !== 1) throw new Error(`${source}: expected one match for ${path}`);
  fields.path = matches[0];
  for (const key of ["x", "y", "w", "h"]) {
    if (!/^\d+$/.test(fields[key]) || Number(fields[key]) > 4096) throw new Error(`${source}: invalid ${key}`);
    fields[key] = Number(fields[key]);
  }
  if (fields.w < 3 || fields.h < 3) throw new Error(`${source}: window too small`);
  return fields;
}

export function readLayout(file) {
  const windows = [];
  for (const [i, raw] of readFileSync(file, "utf8").split("\n").entries()) {
    const line = raw.trim();
    if (line && !line.startsWith("#")) windows.push(readWindow(line, `${file}:${i + 1}`));
  }
  if (!windows.length) throw new Error(`${file}: empty layout`);
  return {
    name: basename(file, ".ctl"),
    width: Math.max(...windows.map(w => w.x + w.w)),
    height: Math.max(...windows.map(w => w.y + w.h)),
    windows,
  };
}
