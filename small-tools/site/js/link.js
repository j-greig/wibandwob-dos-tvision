// A tool inside a link. The part after # stays in the browser: no server sees it.
const pack = (s) => btoa(String.fromCharCode(...new TextEncoder().encode(s))).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
const unpack = (s) => new TextDecoder().decode(Uint8Array.from(atob(s.replace(/-/g, "+").replace(/_/g, "/")), (c) => c.charCodeAt(0)));

export function linkTo({ text, wish = "" }, base) {
  const url = new URL("./", base);
  url.hash = `tool=${pack(JSON.stringify({ text, wish }))}`;
  return url.href;
}

export function fromLink(hash) {
  const m = String(hash || "").match(/^#tool=([\w-]{8,24000})$/);
  if (!m) return null;
  try {
    const { text, wish } = JSON.parse(unpack(m[1]));
    return typeof text === "string" ? { text, wish: typeof wish === "string" ? wish.slice(0, 200) : "" } : null;
  } catch { return null; }
}

/** The tool that a page address names: whole in the link, or left here under a short name. */
export async function toolAt(address) {
  const { hash, origin } = new URL(address);
  const short = hash.match(/^#t=([a-z0-9]{10})$/)?.[1];
  if (!short) return fromLink(hash);
  try {
    const got = await fetch(`${origin}/t/${short}`);
    if (!got.ok) return null;
    const { text, wish } = await got.json();
    return typeof text === "string" ? { text, wish: String(wish || "").slice(0, 200) } : null;
  } catch { return null; }
}
