// What the assistant can read on this page.
import { WALKS } from "./walks.js";

export function registerActions(actions) {
  actions.register({
    name: "get_walks",
    description: "Read the club's coming walks: name, date, start time, miles, ground and places. Call it before answering about a walk, in each turn that needs it.",
    effect: "read",
    inputSchema: { type: "object", properties: {}, additionalProperties: false },
    execute: () => ({ walks: WALKS }),
  });
}
