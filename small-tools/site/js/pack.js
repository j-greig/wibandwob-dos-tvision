// A first check of a tool's text with no desk running, for other sites' assistants. The
// desk's own checker reads it again when the link is opened. The text is left on this site
// under a short name (worker/index.js, handover); it holds no visitor's words but the wish.

const STARTS = new Set("app about colours colour size can let keep calc list head foot text centre big ticker line gap button field page check choice tabs show feed table tint meter chart art dye menu item box row at if else end every when key start do part use for edge snug limit ground touch map tile sign".split(" "));

export async function pack({ text, wish }, base) {
  const lines = String(text || "").trim().split("\n");
  const no = (n, reason) => ({ ok: false, reason: `Line ${n}: ${reason}. Mend it and send the whole tool again.` });
  if (!/^app \S/.test(lines[0])) return no(1, "the first line must be app NAME");
  if (lines.length > 160) return no(160, "the tool is too long");
  let deep = 0;
  let art = false;
  for (const [i, raw] of lines.entries()) {
    const line = raw.trim();
    if (art) { if (line === "end") art = false; continue; }
    if (!line || line.startsWith("#")) continue;
    const word = line.split(/[\s:]/)[0];
    if (!STARTS.has(word)) return no(i + 1, `a tool has no "${word.slice(0, 30)}"`);
    if (word === "can" && line !== "can sound") return no(i + 1, "a tool may only have: can sound");
    if (/(^|[:;]|\bdo\b)\s*run\s/.test(line)) return no(i + 1, "a tool may not use run");
    if (/^(let\s+)?list\s+\w+\s*=\s*""$/.test(line)) return no(i + 1, `= "" puts one blank line in the list; an empty list is only: ${line.replace(/\s*=.*/, "")}`);
    if (word === "art" || word === "map") { art = true; continue; }
    if (["box", "row", "if", "menu", "part", "for"].includes(word)) deep++;
    if (word === "end" && --deep < 0) return no(i + 1, "this end closes nothing");
  }
  if (deep > 0 || art) return no(lines.length, "an end is missing");
  if (!lines.some((l) => /^\s*button\s/.test(l))) return no(lines.length, "a tool needs at least one button");
  const title = lines[0].trim().slice(4);
  const left = await fetch(new URL("/t", base), { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify({ text: lines.join("\n"), wish }) });
  if (!left.ok) return { ok: false, reason: await left.text() };
  return { ok: true, title, link: `${new URL("/", base).href}#t=${(await left.json()).id}`, checked: "Its lines are in order. Nobody has tried it yet." };
}
