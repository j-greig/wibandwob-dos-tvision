// What the assistant can do on this page. Each action calls the page object the buttons use.
import { App } from "./js/page.js";
import { KINDS } from "./js/ready.js";

const none = { type: "object", properties: {}, additionalProperties: false };

export function registerActions(actions) {
  const add = (name, effect, description, inputSchema, execute) => actions.register({ name, effect, description, inputSchema, execute });

  add("get_tool", "read", "Read the open tool as a visitor sees it: its words, its buttons, what it holds, the last test, its version and its link. The visitor uses it too, so read it again each turn.", none, () => App.page.getState());

  add("read_lesson", "read", "Read how a tool is written, with one working example of the nearest kind. Call it before you write or change a tool.", {
    type: "object", additionalProperties: false, required: ["kind"],
    properties: { kind: { type: "string", enum: KINDS, description: "The example nearest to the wish. draw picks names or numbers with no repeats, one at a time; order mixes a whole list; quiz asks and marks; scores is for two sides; surprise ends at a secret moment; signup has a limit; split shares a typed amount." } },
  }, ({ kind }) => App.page.lesson(kind));

  add("read_text", "read", "Read the text of the open tool, to change it.", none, () => App.page.readText());

  add("make_tool", "write", "Check a tool's text, open it and press every button once. Send the whole text each time, also for a change. Returns the line to mend, or the faults, or what the tool shows. The visitor can undo it.", {
    type: "object", additionalProperties: false, required: ["wish", "text"],
    properties: {
      wish: { type: "string", minLength: 3, maxLength: 1000, description: "What the visitor asked for, in one short sentence. Keep it the same when you mend a tool." },
      text: { type: "string", minLength: 10, maxLength: 12000, description: "The whole tool, one instruction a line, starting with: app NAME" },
    },
  }, (args) => App.page.make(args));

  add("use_tool", "write", "Use the open tool as a person would. Presses, types and waits in order, and returns what changed after each step, and all the words at the end.", {
    type: "object", additionalProperties: false, required: ["steps"],
    properties: {
      steps: {
        type: "array", minItems: 1, maxItems: 40,
        items: {
          type: "object", additionalProperties: false, required: ["do"],
          properties: {
            do: { type: "string", enum: ["press", "type", "wait"] },
            what: { type: "string", maxLength: 200, description: "The button's or field's words, exactly as get_tool shows them." },
            text: { type: "string", maxLength: 200, description: "What to type, or how many of the tool's seconds to wait, at most 120. They pass quickly." },
          },
        },
      },
    },
  }, ({ steps }) => App.page.use(steps));

  add("report_test", "write", "Show the visitor how the test went. Call it once, after use_tool.", {
    type: "object", additionalProperties: false, required: ["works", "tried"],
    properties: {
      works: { type: "boolean", description: "True only when the words on the tool were right after your steps." },
      tried: { type: "string", maxLength: 2000, description: "One short sentence: what you did and what it showed, such as: Two cakes and a tea came to 6.20." },
      problem: { type: "string", maxLength: 2000, description: "Needed when works is false: what it showed, and what it should have shown." },
    },
  }, (args) => App.page.report(args));

  add("remove_tool", "irreversible", "Throw away the open tool and what is in it. Only when the visitor asks. The browser asks them to confirm.", {
    type: "object", additionalProperties: false, required: ["expectedVersion"],
    properties: { expectedVersion: { type: "integer", minimum: 0, description: "The version from get_tool in this turn." } },
  }, ({ expectedVersion }) => (expectedVersion === App.page.version ? App.page.remove() : { ok: false, reason: "The tool has changed since it was read. Read it again first." }));
}
