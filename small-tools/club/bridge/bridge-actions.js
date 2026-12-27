// What other sites' assistants can read here.

import { WALKS } from "../walks.js";

export function registerActions(actions) {
  actions.register({
    name: "get_walks",
    description: "Read the club's coming walks: name, date, start time, miles, ground and places.",
    effect: "read",
    availability: "bridge",
    callerOrigins: ["*"],
    inputSchema: { type: "object", properties: {}, additionalProperties: false },
    execute: () => ({ walks: WALKS }),
  });
}
