/** The worker: /parties/gap/ROOM is a Gap (gap.ts), /party/ROOM and /parties/main/ROOM an older shared layout (server.ts). */
import { routePartykitRequest } from "partyserver";
import { GapParty } from "./gap";
import { WibWobRoom } from "./server";
export { GapParty, WibWobRoom };

interface Env extends Record<string, unknown> { Gap: DurableObjectNamespace<GapParty>; Main: DurableObjectNamespace<WibWobRoom> }

export default {
  async fetch(request: Request, env: Env): Promise<Response> {
    const url = new URL(request.url);
    url.pathname = url.pathname.replace(/^\/party\//, "/parties/main/");
    return (await routePartykitRequest(new Request(url, request), env)) ?? new Response("a room is at /parties/gap/NAME\n", { status: 404 });
  },
};
