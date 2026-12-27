// The same Worker with a stand-in for the model, for trying both sites on one machine.
// Run: tools/assemble.sh local && npx wrangler dev -c wrangler.dev.jsonc
import worker, { Meter } from "./index.js";
import { answer } from "../tests/stand_in_model.mjs";

export { Meter };
export default {
  fetch: (request, env, ctx) => worker.fetch(request, { ...env, AI: { run: async (model, body) => answer(body) } }, ctx),
};
