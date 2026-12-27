// Serves two small sites from one Worker and pays for a few chats a day, so people can try
// the assistants with no key. A visitor's own key never comes here: the page sends it
// straight to the provider they chose.

import { DurableObject } from "cloudflare:workers";
import { neurons, counted } from "./cost.js";

const PATHS = /^\/v1\/chat\/completions$/;
const FULL = "Today's free chats are used up. Add your own key in AI model settings to carry on. The ready tools still work without a chat.";
const MAX_BODY = 160_000;

const cors = (extra = {}) => ({
  "Access-Control-Allow-Origin": "*",
  "Access-Control-Allow-Methods": "GET, HEAD, POST, OPTIONS",
  "Access-Control-Allow-Headers": "Content-Type",
  "Access-Control-Max-Age": "86400",
  ...extra,
});

// Plain text, because the chat shows a plain-text refusal to the visitor as it is written.
const say = (status, message) => new Response(message, { status, headers: cors({ "Content-Type": "text/plain; charset=utf-8" }) });

/** The folder a host name serves. */
export function folderFor(host, env) {
  return host === env.CLUB_HOST ? "/club" : "/site";
}

/** Which of our two sites a request comes from, or null. */
export function ourOrigin(request, env) {
  const origin = request.headers.get("Origin");
  return env.OUR_ORIGINS.split(",").includes(origin) ? origin : null;
}

/** Keep only what a chat needs, and bound it. */
export function cleanBody(body, think = "", model = "") {
  if (!Array.isArray(body?.messages) || !body.messages.length || body.messages.length > 80) return null;
  const roles = new Set(["system", "user", "assistant", "tool", "developer"]);
  if (!body.messages.every((m) => roles.has(m?.role))) return null;
  // Only our own agents talk through here. This stops casual reuse; the daily limit stops the rest.
  const system = body.messages.filter((m) => m.role === "system" || m.role === "developer").map((m) => (typeof m.content === "string" ? m.content : JSON.stringify(m.content))).join("\n");
  if (!/Small Tools|Fernside Walkers/.test(system)) return null;
  const out = { messages: body.messages, stream: body.stream === true, max_tokens: Math.min(Number(body.max_tokens) || 4000, 4000), temperature: 0.3 };
  if (Array.isArray(body.tools) && body.tools.length && body.tools.length <= 20) { out.tools = body.tools; out.tool_choice = "auto"; }
  // Thinking first can use up the 90 seconds a chat has. THINK names who may: maker, tester, both.
  const thinks = think === "both" || think === (/You are Wob/.test(system) ? "tester" : "maker");
  if (/gemma/.test(model)) out.chat_template_kwargs = { enable_thinking: thinks };
  else out.reasoning_effort = thinks ? "low" : "none";
  if (out.stream) out.stream_options = { include_usage: true };
  return out;
}

/** Ask the model; if nothing has come back after a while, ask once more. */
export async function soon(run, wait) {
  const late = Symbol("late");
  const asked = run();
  asked.catch(() => {});
  const first = await Promise.race([asked, new Promise((r) => setTimeout(r, wait, late))]);
  return first === late ? run() : first;
}

async function chat(request, env) {
  if (request.method === "OPTIONS") return new Response(null, { status: 204, headers: cors() });
  if (request.method !== "POST") return say(405, "Send a POST.");
  if (request.headers.has("Authorization")) return say(400, "This address takes no key. Your own key belongs with your own provider.");
  if (!ourOrigin(request, env)) return say(403, "This address only serves this site's own pages. Use your own provider's address.");
  const text = await request.text();
  if (text.length > MAX_BODY) return say(413, "That conversation is too long. Start a new chat.");
  let body;
  try { body = cleanBody(JSON.parse(text), env.THINK, env.MODEL); } catch { body = null; }
  if (!body) return say(400, "That request is not one of this site's own.");
  const meter = env.METER.get(env.METER.idFromName("all"));
  const spare = await meter.take(request.headers.get("CF-Connecting-IP") || "unknown", Number(env.CALLS_PER_DAY), Number(env.CALLS_PER_VISITOR));
  if (spare !== "ok") return say(429, spare === "visitor" ? "You have used today's free chats. Add your own key in AI model settings to carry on." : FULL);
  // Book the most this call can cost, then put back what it did not use.
  const most = neurons({ prompt_tokens: text.length / 3, completion_tokens: body.max_tokens }, env.PRICES);
  if (!(await meter.book(most, Number(env.NEURONS_PER_DAY)))) return say(429, FULL);
  const settle = (usage) => meter.settle(most - neurons(usage, env.PRICES));
  try {
    const answer = await soon(() => env.AI.run(env.MODEL, body), Number(env.WAIT_MS) || 20000);
    if (body.stream) return new Response(counted(answer, settle), { headers: cors({ "Content-Type": "text/event-stream", "Cache-Control": "no-store" }) });
    if (answer?.usage) await settle(answer.usage);
    return Response.json(answer, { headers: cors({ "Cache-Control": "no-store" }) });
  } catch (error) {
    console.error("model failed", error?.message);
    return say(502, "The free model did not answer. Try again, or add your own key in AI model settings.");
  }
}

/**
 * Tools that another site's assistant asked for. The text is kept under a short name, so the
 * assistant can pass the link on without copying a thousand letters. Same text, same name.
 */
async function handover(request, env, url) {
  if (request.method === "OPTIONS") return new Response(null, { status: 204, headers: cors() });
  const store = env.METER.get(env.METER.idFromName("tools"));
  if (request.method === "GET") {
    const text = await store.tool(url.pathname.slice(3));
    return text ? new Response(text, { headers: cors({ "Content-Type": "application/json", "Cache-Control": "public, max-age=3600", "X-Content-Type-Options": "nosniff" }) }) : say(404, "There is no tool with that name.");
  }
  if (request.method !== "POST") return say(405, "Send a GET or a POST.");
  if (!ourOrigin(request, env)) return say(403, "Only this site's own pages can leave a tool here.");
  const body = await request.text();
  if (body.length > 14_000) return say(413, "That tool is too long.");
  let tool;
  try { tool = JSON.parse(body); } catch { tool = null; }
  if (typeof tool?.text !== "string" || !/^app \S/.test(tool.text) || typeof tool.wish !== "string") return say(400, "That is not a tool.");
  const meter = env.METER.get(env.METER.idFromName("handover"));
  if ((await meter.take(request.headers.get("CF-Connecting-IP") || "unknown", 2000, 100)) !== "ok") return say(429, "No more tools can be left here today.");
  return Response.json({ id: await store.leave(JSON.stringify({ text: tool.text, wish: tool.wish.slice(0, 160) })) }, { headers: cors() });
}

async function file(request, env, url) {
  if (request.method === "OPTIONS") return new Response(null, { status: 204, headers: cors() });
  if (request.method !== "GET" && request.method !== "HEAD") return say(405, "Not here.");
  const inside = new URL(url);
  inside.pathname = folderFor(url.hostname, env) + url.pathname;
  const found = await env.ASSETS.fetch(new Request(inside, request));
  const headers = new Headers(found.headers);
  for (const [k, v] of Object.entries(cors())) headers.set(k, v);
  headers.set("X-Content-Type-Options", "nosniff");
  headers.set("Referrer-Policy", "no-referrer");
  headers.set("Cache-Control", /\.woff2$/.test(url.pathname) ? "public, max-age=604800" : "no-cache");
  // Pages may not be framed, except the bridge that other sites' assistants load.
  if (!url.pathname.startsWith("/bridge/")) headers.set("Content-Security-Policy", "frame-ancestors 'none'");
  const place = headers.get("Location");
  if (place) headers.set("Location", place.replace(/^\/(site|club)(?=\/|$)/, "") || "/");
  return new Response(found.body, { status: found.status, headers });
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (PATHS.test(url.pathname)) return chat(request, env);
    if (/^\/t(\/[a-z0-9]{10})?$/.test(url.pathname)) return handover(request, env, url);
    return file(request, env, url);
  },
};

/** Counts model calls and keeps the tools that were handed over. Addresses are hashed with a salt that lasts one day. */
export class Meter extends DurableObject {
  tool(id) { return this.ctx.storage.get(`tool:${id}`); }

  async leave(text) {
    const bytes = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(text));
    const id = [...new Uint8Array(bytes).slice(0, 10)].map((b) => "abcdefghjkmnpqrstuvwxyz23456789"[b % 31]).join("");
    await this.ctx.storage.put(`tool:${id}`, text);
    return id;
  }

  async book(most, perDay) {
    const kept = (await this.ctx.storage.get("spent")) || {};
    const day = new Date().toISOString().slice(0, 10);
    const spent = kept.day === day ? kept.spent : 0;
    if (spent + most > perDay) return false;
    await this.ctx.storage.put("spent", { day, spent: spent + most });
    return true;
  }

  async settle(unused) {
    const kept = await this.ctx.storage.get("spent");
    if (kept) await this.ctx.storage.put("spent", { ...kept, spent: Math.max(0, kept.spent - unused) });
  }

  async take(address, perDay, perVisitor) {
    const day = new Date().toISOString().slice(0, 10);
    if (this.day !== day) {
      const kept = await this.ctx.storage.get("day");
      if (kept?.day === day) Object.assign(this, kept);
      else { Object.assign(this, { day, all: 0, who: {}, salt: crypto.randomUUID() }); }
    }
    const bytes = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(this.salt + address));
    const who = [...new Uint8Array(bytes).slice(0, 8)].map((b) => b.toString(16).padStart(2, "0")).join("");
    if (this.all >= perDay) return "all";
    if ((this.who[who] || 0) >= perVisitor) return "visitor";
    this.all++;
    this.who[who] = (this.who[who] || 0) + 1;
    await this.ctx.storage.put("day", { day: this.day, all: this.all, who: this.who, salt: this.salt });
    return "ok";
  }
}
