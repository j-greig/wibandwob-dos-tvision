// The box with a stand-in judge and post office: both ask the test (OUT).
import box, { MoanBox as Real } from "../src/index.js";
const ask = async (env, path, body) => {
  const r = await env.OUT.fetch("http://out/" + path, { method: "POST", body: JSON.stringify(body) });
  if (!r.ok) throw new Error("no " + path);
  return r.json();
};
export class MoanBox extends Real {
  constructor(ctx, env) {
    super(ctx, { ...env, AI: { run: (_, x) => ask(env, "judge", x) }, EMAIL: { send: (m) => ask(env, "mail", m) } });
  }
}
export default box;
