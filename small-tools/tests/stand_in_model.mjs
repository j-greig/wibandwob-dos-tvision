// A scripted stand-in for the model, so both sites can be tried and tested with no key.
// It picks the next tool the way a good model should. It never claims to be a real model.

const SHEET = `app Walk sign-up
about Takes names for a walk with 12 places
colours white on blue
size 40
let who = ""
list walkers
calc free = 12 - count(walkers)
head PLACES LEFT
gap
big {pad(free, -3)}
gap
field who Name
button Join : add walkers if(who == "", "Somebody", who) if free > 0; who = ""
button Take off : drop walkers if count(walkers) > 0
show walkers 6
foot {if(free == 0, "The walk is full", count(walkers) & " coming")}`;

const text = (m) => (typeof m.content === "string" ? m.content : (m.content || []).map((p) => p.text || "").join(""));

export function decide(body) {
  const system = body.messages.filter((m) => m.role === "system").map(text).join("\n");
  const last = body.messages.map((m) => m.role).lastIndexOf("user");
  const asked = text(body.messages[last] || {});
  const results = body.messages.slice(last + 1).filter((m) => m.role === "tool").map(text);
  const offered = (body.tools || []).map((t) => t.function.name);
  const tool = (part) => offered.find((n) => n.includes(part));
  const call = (name, args) => ({ call: { name, args } });

  if (tool("report_test")) {
    if (!results.length) return call(tool("get_tool"), {});
    if (results.length === 1) return call(tool("use_tool"), { steps: [{ do: "press", what: "Join" }, { do: "press", what: "Join" }] });
    if (results.length === 2) return call(tool("report_test"), { works: true, tried: "Pressed Join twice and 10 places were left out of 12." });
    return { say: "I joined twice and 10 of 12 places were left, so it does the job." };
  }
  if (tool("make_tool")) {
    if (/throw|remove/i.test(asked)) {
      if (!results.length) return call(tool("get_tool"), {});
      if (results.length === 1) return call(tool("remove_tool"), { expectedVersion: Number(results[0].match(/"version":\s*(\d+)/)?.[1] || 0) });
      return { say: "It is gone, or you kept it." };
    }
    if (!results.length) return call(tool("read_lesson"), { kind: "counter" });
    if (results.length === 1) return call(tool("make_tool"), { wish: "A sign-up sheet for our walk with 12 places", text: SHEET });
    if (results.length === 2 && tool("test_bench")) return call(tool("test_bench"), { request: "Wish: A sign-up sheet for our walk with 12 places" });
    const link = results.join(" ").match(/https?:\/\/[^\s"\\]+#t=\w+/)?.[0];
    return { say: `Here is a sign-up sheet with 12 places.${link ? ` ${link}` : " Wob joined twice and it counted down to 10."}` };
  }
  if (tool("get_walks") || tool("tool_bench")) {
    if (!results.length) return call(tool("get_walks"), {});
    if (/tool|sheet|sign/i.test(asked) && results.length === 1) return call(tool("tool_bench"), { request: "Sign-up sheet for the river walk, 12 places, with names" });
    return { say: results.length > 1 ? `Small Tools said: ${results[1].slice(0, 3000)}` : "The river walk is on Saturday, with 12 places." };
  }
  return { say: `Stand-in model. System prompt of ${system.length} characters.` };
}

export function answer(body) {
  const move = decide(body);
  const base = { id: "stand-in", object: "chat.completion.chunk", created: 0, model: "stand-in" };
  const calls = move.call && [{ index: 0, id: `call_${body.messages.length}`, type: "function", function: { name: move.call.name, arguments: JSON.stringify(move.call.args) } }];
  if (!body.stream) return { ...base, object: "chat.completion", choices: [{ index: 0, message: { role: "assistant", content: move.say || null, tool_calls: calls }, finish_reason: calls ? "tool_calls" : "stop" }] };
  const events = [
    { ...base, choices: [{ index: 0, delta: calls ? { role: "assistant", tool_calls: calls } : { role: "assistant", content: move.say }, finish_reason: null }] },
    { ...base, choices: [{ index: 0, delta: {}, finish_reason: calls ? "tool_calls" : "stop" }] },
  ];
  return new Response(events.map((e) => `data: ${JSON.stringify(e)}\n\n`).join("") + "data: [DONE]\n\n").body;
}
