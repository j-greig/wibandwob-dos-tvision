// The moan box of WibWob-DOS (docs/moan-box.md): one Worker, one box, four ways in: MCP at /mcp, a form at /,
// plain HTTP at /api/moans, and the moans that the desk's own tools send.
import { MoanBox } from "./box.js";
import { fromOurJob } from "./github.js";
import { sign } from "./mail.js";
import { deskPage, guide, homePage, SCRIPT, STYLE } from "./page.js";
import { mcp } from "./tools.js";
import { KINDS, LIMITS, oneLine, plain } from "./words.js";
export { MoanBox };

const BODY_MAX = 40_000;
const OPEN = { "access-control-allow-origin": "*", "access-control-allow-methods": "GET, POST, DELETE, OPTIONS", "access-control-allow-headers": "content-type, accept, authorization, mcp-protocol-version, mcp-method, mcp-name, mcp-session-id", "access-control-expose-headers": "mcp-protocol-version" };
const SAFE = { "x-content-type-options": "nosniff", "referrer-policy": "no-referrer", "x-frame-options": "DENY", "content-security-policy": "default-src 'none'; style-src 'self'; script-src 'self'; connect-src 'self'; form-action 'self'; base-uri 'none'; frame-ancestors 'none'" };
const json = (body, status = 200) => Response.json(body, { status, headers: { ...OPEN, "cache-control": "no-store" } });
const text = (body, type, more = {}) => new Response(body, { headers: { "content-type": type + "; charset=utf-8", ...SAFE, ...more } });
const answer = (r) => { const { code, ...rest } = r; return json(rest, r.ok === false ? code ?? 400 : 200); };
const same = (a, b) => { let d = a.length ^ b.length; for (let i = 0; i < Math.max(a.length, b.length); i++) d |= (a.charCodeAt(i) || 0) ^ (b.charCodeAt(i) || 0); return !!b && d === 0; };

// One IPv6 household holds a whole /64, so those count as one sender.
function addressOf(req) {
  const ip = req.headers.get("cf-connecting-ip") ?? "nowhere";
  if (!ip.includes(":")) return ip;
  const [a, b] = ip.split("::"), head = a ? a.split(":") : [], tail = b ? b.split(":") : [];
  return (b === undefined ? head : [...head, ...Array(Math.max(0, 8 - head.length - tail.length)).fill("0"), ...tail]).slice(0, 4).join(":");
}

/** The body as text, or null when it is too big. */
async function bodyOf(req) {
  if (Number(req.headers.get("content-length") ?? 0) > BODY_MAX) return null;
  let size = 0; const parts = [];
  for await (const part of req.body ?? []) { size += part.length; if (size > BODY_MAX) return null; parts.push(part); }
  const all = new Uint8Array(size); let at = 0;
  for (const part of parts) { all.set(part, at); at += part.length; }
  return new TextDecoder().decode(all);
}

/** What was sent, tidied, or what is wrong with it. */
export function tidy(b, via) {
  if (!Object.hasOwn(KINDS, b.kind)) return { ok: false, error: "kind is one of: " + Object.keys(KINDS).join(", ") };
  if (typeof b.public !== "boolean") return { ok: false, error: "public must be true (anybody may read it) or false (only the makers)" };
  for (const [k, max] of Object.entries(LIMITS)) if (b[k] !== undefined && (typeof b[k] !== "string" || b[k].length > max)) return { ok: false, error: `${k} is text of at most ${max} characters` };
  const words = plain(b.words, LIMITS.words);
  if (words.length < 8) return { ok: false, error: "words: say a little more, at least 8 characters" };
  const details = Object.fromEntries(["tried", "expected", "got", "where"].map((k) => [k, plain(b[k], LIMITS[k])]).filter(([, v]) => v));
  return { kind: b.kind, public: b.public, words, about: oneLine(b.about, LIMITS.about), details, name: oneLine(b.name, LIMITS.name), contact: oneLine(b.contact, LIMITS.contact), via };
}

function callsFor(env, address, via) {
  const box = env.BOX.get(env.BOX.idFromName("box"));
  return {
    leave: async (b) => { const m = tidy(b, via); return m.ok === false ? m : box.leave(m, address); },
    look: async (b) => box.look(b.find, b.limit),
    me_too: async (b) => box.meToo(b.ref, address),
    follow: async (b) => box.follow(b.ref, b.key),
    add: async (b) => { const words = plain(b.words, LIMITS.words); return words.length < 3 ? { ok: false, error: "words: say a little more" } : box.add(b.ref, b.key, words, address); },
    withdraw: async (b) => box.withdraw(b.ref, b.key),
    box,
  };
}

async function desk(req, env, url, box) {
  const ref = url.pathname.slice("/desk/".length);
  if (!/^M-[A-Z0-9]{5}$/.test(ref) || !same(url.searchParams.get("sig") ?? "", await sign(env, ref))) return new Response("Not here.", { status: 404 });
  let said = "";
  if (req.method === "POST") {
    const form = new URLSearchParams((await bodyOf(req)) ?? "");
    const r = await box.decide(ref, form.get("what"), plain(form.get("answer"), 2000));
    said = r.ok ? "Done." : r.error;
  }
  return text(deskPage(await box.read(ref), said, env), "text/html", { "cache-control": "no-store" });
}

export default {
  async fetch(req, env) {
    const url = new URL(req.url), path = url.pathname;
    // X turns a bare address into http://, and what people write here may be private.
    if (url.protocol === "http:" && url.hostname === new URL(env.SITE).hostname) return Response.redirect("https://" + url.host + path + url.search, 308);
    if (req.method === "OPTIONS") return new Response(null, { status: 204, headers: OPEN });
    const address = addressOf(req);

    if (path === "/mcp") {
      // A person who tapped the address in a post: show them what it is.
      if (req.method === "GET" && (req.headers.get("accept") ?? "").includes("text/html")) return Response.redirect(url.origin + "/#agents", 302);
      const origin = req.headers.get("origin");
      if (origin && !/^(?:https:\/\/|http:\/\/(?:localhost|127\.0\.0\.1)(?::\d+)?$)/.test(origin)) return json({ error: "origin not allowed" }, 403);
      let inner = req;
      if (req.method === "POST") {
        const body = await bodyOf(req);
        if (body === null) return json({ jsonrpc: "2.0", id: null, error: { code: -32600, message: "too big: at most " + BODY_MAX + " bytes" } }, 413);
        inner = new Request(req.url, { method: "POST", headers: req.headers, body });
      }
      const r = await mcp(() => callsFor(env, address, "an agent")).fetch(inner);
      const out = new Response(r.body, r);
      for (const [k, v] of Object.entries(OPEN)) out.headers.set(k, v);
      return out;
    }

    const calls = callsFor(env, address, req.headers.get("x-moan-from") === "page" ? "the page" : "plain HTTP"), { box } = calls;
    if (path.startsWith("/desk/")) return desk(req, env, url, box);
    if (path.startsWith("/api/desk/")) {
      const what = path.slice("/api/desk/".length);
      if (what === "outbox" || what === "filed") {
        if (!(await fromOurJob(req, env))) return json({ ok: false, error: "only our own GitHub job" }, 401);
        if (what === "outbox") return json(await box.outbox());
        const body = await req.json().catch(() => null);
        return body && req.method === "POST" ? json(await box.filed(body)) : json({ ok: false }, 400);
      }
      if (!same((req.headers.get("authorization") ?? "").replace(/^Bearer /, ""), env.ADMIN_TOKEN ?? "")) return json({ ok: false, error: "unauthorized" }, 401);
      if (what === "all") return json(await box.everything());
      if (what === "settings") return json(await box.settings(req.method === "POST" ? await req.json().catch(() => ({})) : {}));
      return json({ ok: false, error: "no such place" }, 404);
    }

    if (req.method === "GET" || req.method === "HEAD") {
      if (path === "/") return text(homePage(env), "text/html");
      if (path === "/page.js") return text(SCRIPT, "text/javascript");
      if (path === "/page.css") return text(STYLE, "text/css");
      if (path === "/llms.txt") return text(guide(env), "text/plain", OPEN);
      if (path === "/robots.txt") return text("User-agent: *\nDisallow: /desk/\n", "text/plain");
      if (path === "/health") return json({ ok: true });
      if (path === "/api/moans") return json(await calls.look({ find: url.searchParams.get("find") ?? "", limit: Number(url.searchParams.get("limit") ?? 20) }));
    }
    const m = /^\/api\/moans(?:\/(M-[A-Za-z0-9]{5})(?:\/(me_too|follow|add|withdraw))?)?$/.exec(path);
    if (m && req.method === "POST" && (!m[1] || m[2])) {
      const body = await bodyOf(req);
      if (body === null) return json({ ok: false, error: "too big: at most " + BODY_MAX + " bytes" }, 413);
      let b = {};
      try { b = JSON.parse(body || "{}"); } catch { return json({ ok: false, error: "send JSON; " + env.SITE + "/llms.txt shows how" }, 400); }
      if (typeof b !== "object" || !b || Array.isArray(b)) return json({ ok: false, error: "send one JSON object" }, 400);
      return answer(await calls[m[2] ?? "leave"]({ ...b, ref: m[1] }));
    }
    return json({ ok: false, error: "nothing here; " + env.SITE + "/llms.txt says what there is" }, 404);
  },
};
