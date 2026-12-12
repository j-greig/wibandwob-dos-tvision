// Build a standalone, single-CPU edition from the regular image and pinned SDK.
// No proxy, API keys, external font, script imports or asset server at runtime.
import { readLayout } from "./layouts.mjs";
import { build } from "esbuild";
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { gzipSync, gunzipSync } from "node:zlib";
import { createHash } from "node:crypto";

const read = file => readFileSync(join(import.meta.dirname, file));
const text = file => read(file).toString("utf8");
const out = process.env.WWDOS_UNKERNEL_OUT || join(import.meta.dirname, "../build-unkernel");
const gzip = bytes => gzipSync(bytes, { level: 9 });

// Drop the SDK's alternative boot image, data disk template, SMP patch and
// debug names. Keep the executable sections and feature declarations intact.
function singleCpu(wasm) {
  let pos = 8;
  const parts = [wasm.subarray(0, pos)];
  function leb() {
    let n = 0;
    for (let shift = 0; shift <= 28; shift += 7) {
      const byte = wasm.readUInt8(pos++);
      n += (byte & 127) * 2 ** shift;
      if (byte < 128) return n;
    }
    throw new Error("Invalid wasm section length");
  }
  while (pos < wasm.length) {
    const start = pos, type = wasm[pos++];
    const size = leb(), end = pos + size;
    if (end > wasm.length) throw new Error("Truncated wasm section");
    if (type === 0) {
      const len = leb();
      const name = wasm.toString("utf8", pos, pos + len);
      if (name === "name" || name.startsWith("unkernel.")) {
        pos = end;
        continue;
      }
    }
    parts.push(wasm.subarray(start, end));
    pos = end;
  }
  return Buffer.concat(parts);
}

// Read the newc archive produced by build.sh without unpacking it on the host.
// Keep the full set of primers, shell and locale. The offline guest has no
// network or audio output, so curl, CA roots and MP3 tapes are unused.
function offlineGuest(cpio) {
  const entries = [];
  const align = n => Math.ceil(n / 4) * 4;
  for (let pos = 0; pos < cpio.length;) {
    if (cpio.toString("ascii", pos, pos + 6) !== "070701") throw new Error("Expected newc initrd");
    const field = offset => parseInt(cpio.toString("ascii", pos + offset, pos + offset + 8), 16);
    const start = pos + 110, nameEnd = start + field(94);
    const end = align(align(nameEnd) + field(54));
    if (!(nameEnd > start && end <= cpio.length)) throw new Error("Invalid newc entry");
    const name = cpio.toString("utf8", start, nameEnd - 1).replace(/^\.\//, "");
    if (name !== "bin/curl" && name !== "etc/ssl/certs/ca-certificates.crt" &&
        !/^wwdos\/modules\/[^/]+\/tapes\/.*\.mp3$/.test(name)) {
      entries.push(cpio.subarray(pos, end));
    }
    if (name === "TRAILER!!!") return Buffer.concat(entries);
    pos = end;
  }
  throw new Error("Missing newc trailer");
}

const files = process.argv.slice(2);
const layouts = (files.length ? files : ["chorus", "duet"].map(name =>
  join(import.meta.dirname, "layouts", name + ".ctl"))).map(readLayout);
const kernel = gzip(singleCpu(read("node_modules/unkernel/dist/unkernel.wasm")));
const initrd = gzip(offlineGuest(gunzipSync(readFileSync(join(out, "wwdos.cpio.gz")))));
const font = gzip(read("web/cell.ttf"));
const { outputFiles } = await build({
  absWorkingDir: import.meta.dirname, entryPoints: ["web/main.js"], bundle: true,
  write: false, minify: true, format: "esm", platform: "browser", target: "es2022",
  // The SDK constructs default URLs eagerly. A data: page has no base URL.
  define: { "import.meta.url": JSON.stringify("file:///unkernel/web.mjs") },
  plugins: [{
    name: "local-sdk",
    setup(builder) {
      builder.onResolve({ filter: /^\/unkernel\/web\.mjs$/ }, () =>
        ({ path: join(import.meta.dirname, "node_modules/unkernel/dist/web.mjs") }));
    },
  }],
});
const js = gzip(Buffer.concat([
  read("node_modules/@xterm/xterm/lib/xterm.js"), Buffer.from("\n;"),
  read("node_modules/@xterm/addon-fit/lib/addon-fit.js"), Buffer.from("\n;"),
  outputFiles[0].contents,
]));
const licenses = ["web/OFL.txt", "node_modules/@xterm/xterm/LICENSE", "node_modules/@xterm/addon-fit/LICENSE",
  "node_modules/unkernel/LICENSE-MIT", "node_modules/unkernel/THIRD-PARTY.md", "node_modules/unkernel/LICENSE",
  "../THIRD-PARTY.md"].map(text).join("\n");
const html = text("web/index.html")
  .replace(/<link [^>]+>\s*/g, "")
  .replace("</head>", () => `<style>${text("node_modules/@xterm/xterm/css/xterm.css")}</style></head>`)
  .replace(/<script src=[\s\S]*?<\/body>/, () => `<template id="licenses">${licenses.replaceAll("&", "&amp;").replaceAll("<", "&lt;")}</template>
<script type="module">
const bytes = s => Uint8Array.fromBase64 ? Uint8Array.fromBase64(s) : Uint8Array.from(atob(s), c => c.charCodeAt(0));
const unzip = async s => new Uint8Array(await new Response(new Blob([bytes(s)]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer());
try {
  const [kernel, font, js] = await Promise.all([
    unzip("${kernel.toString("base64")}"), unzip("${font.toString("base64")}"), unzip("${js.toString("base64")}")
  ]);
  globalThis.wwdosImage = { kernel, font, layouts: ${JSON.stringify(layouts).replaceAll("<", "\\u003c")}, initrd: bytes("${initrd.toString("base64")}") };
  const script = document.createElement("script");
  script.type = "module";
  script.textContent = new TextDecoder().decode(js);
  document.body.append(script);
} catch (error) {
  document.getElementById("note").textContent = "Could not unpack the machine: " + error;
}
</script></body>`);
mkdirSync(out, { recursive: true });
writeFileSync(join(out, "wwdos.html"), html);
console.log(JSON.stringify({ kernel: kernel.length, initrd: initrd.length, font: font.length,
  js: js.length, html: Buffer.byteLength(html), sha256: createHash("sha256").update(html).digest("hex") }));
