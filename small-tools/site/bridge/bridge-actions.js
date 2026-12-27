// What other sites' assistants can do here. A packed tool is kept on this site under a short
// name, so its link is short. Nothing of the visitor's changes, so no card is needed beyond
// the one their own site shows before it asks us.
import { lesson } from "../js/language.js";
import { pack } from "../js/pack.js";

const site = new URL("../", import.meta.url).href;
const open = { effect: "read", availability: "bridge", callerOrigins: ["*"] };

export function registerActions(actions) {
  actions.register({
    ...open, name: "read_lesson",
    description: "Read how a tool is written, with one working example of the nearest kind. Call it before you write a tool.",
    inputSchema: { type: "object", additionalProperties: false, required: ["kind"], properties: { kind: { type: "string", enum: ["counter", "money", "laps", "timer", "list", "cards"] } } },
    execute: ({ kind }) => lesson(kind),
  });
  actions.register({
    ...open, name: "make_tool",
    description: "Check a tool's text and put it in a link that opens it on Small Tools. Returns the link, or the line to mend.",
    inputSchema: {
      type: "object", additionalProperties: false, required: ["wish", "text"],
      properties: { wish: { type: "string", minLength: 3, maxLength: 160 }, text: { type: "string", minLength: 10, maxLength: 12000, description: "The whole tool, one instruction a line, starting with: app NAME" } },
    },
    execute: (args) => pack(args, site),
  });
}
