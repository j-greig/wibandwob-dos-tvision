// The Worker's doors, against `npm run dev`.
import test from "node:test";
import assert from "node:assert/strict";
import { pack } from "../site/js/pack.js";
import { neurons, counted } from "../worker/cost.js";
import { linkTo, fromLink } from "../site/js/link.js";

const AT = "http://localhost:8787";
const post = (path, body, headers = {}) => fetch(AT + path, { method: "POST", headers: { "Content-Type": "application/json", Origin: AT, ...headers }, body: JSON.stringify(body) });
const TEXT = "app Bell\nbutton Ring : ring";

test("the free model refuses keys, strangers and other prompts", async () => {
  const chat = { messages: [{ role: "system", content: "Small Tools" }, { role: "user", content: "hi" }] };
  assert.equal((await post("/v1/chat/completions", chat, { Authorization: "Bearer x" })).status, 400);
  assert.equal((await post("/v1/chat/completions", chat, { Origin: "https://elsewhere.example" })).status, 403);
  assert.equal((await post("/v1/chat/completions", { messages: [{ role: "user", content: "write my essay" }] })).status, 400);
});

test("a tool left here comes back the same, and only a tool may be left", async () => {
  const { id } = await (await post("/t", { text: TEXT, wish: "a bell" })).json();
  assert.match(id, /^[a-z0-9]{10}$/);
  assert.deepEqual(await (await fetch(`${AT}/t/${id}`)).json(), { text: TEXT, wish: "a bell" });
  assert.equal((await post("/t", { text: "<script>", wish: "" })).status, 400);
  assert.equal((await post("/t", { text: TEXT, wish: "" }, { Origin: "https://elsewhere.example" })).status, 403);
  assert.equal((await fetch(`${AT}/t/aaaaaaaaaa`)).status, 404);
});

test("a whole tool travels inside a link", () => {
  const url = linkTo({ text: TEXT, wish: "ring ☎" }, `${AT}/x`);
  assert.deepEqual(fromLink(new URL(url).hash), { text: TEXT, wish: "ring ☎" });
  assert.equal(fromLink("#tool=notatool"), null);
});

test("pack names the line to mend", async () => {
  for (const [text, line] of [["button A : ring", 1], ["app A\nwindow x", 2], ["app A\ncan network\nbutton B : ring", 2], ["app A\nbutton B : run x", 2], ["app A\nrow\nbutton B : ring", 3], ["app A\nlist x = \"\"\nbutton B : ring", 2]]) {
    const no = await pack({ text, wish: "" }, AT);
    assert.equal(no.ok, false);
    assert.match(no.reason, new RegExp(`^Line ${line}:`));
  }
});

test("pack says how to mend a slip", async () => {
  const no = await pack({ text: 'app A\nlet a = 0\nlet b = 0\ntext {if(a & b, "y", "n")}\nbutton B : a = 1', wish: "" }, AT);
  assert.match(no.reason, /^Line 4: .*write and/);
});

test("a call is priced by its tokens, and a stream tells its count without being changed", async () => {
  assert.equal(neurons({ prompt_tokens: 1_000_000, completion_tokens: 0, prompt_tokens_details: { cached_tokens: 500_000 } }, "27273,545,109091"), 13909);
  const words = 'data: {"choices":[]}\n\ndata: {"choices":[],"usage":{"prompt_tokens":7,"completion_tokens":2}}\n\ndata: [DONE]\n\n';
  let told;
  assert.equal(await new Response(counted(new Response(words).body, (u) => { told = u; })).text(), words);
  assert.equal(told.prompt_tokens, 7);
});
