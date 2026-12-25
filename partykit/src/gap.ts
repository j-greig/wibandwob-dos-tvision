/**
 * The Gap as a party: desks and visitors in different browsers (embed/gap/room.js holds all of it; docs/rooms-gap.md).
 * One room, one ledger. It is kept in the room's storage, so what was in the gap or on the shelf when the last visitor
 * left is still there for the next one. Join with embed/gap.html?room=wss://HOST/parties/gap/ROOM
 */
import type * as Party from "partykit/server";
// @ts-expect-error: plain JavaScript, shared with the page and the native hub
import { Room } from "../../embed/gap/room.js";

export default class GapParty implements Party.Server {
  private inside!: Room;
  private timer: ReturnType<typeof setInterval> | null = null;
  // A visitor can choose conn.id (?_pk=), so the room counts connections itself.
  private ids = new WeakMap<Party.Connection, string>();
  private count = 0;

  constructor(readonly room: Party.Room) {}

  async onStart() {
    const saved = await this.room.storage.get("room");
    this.inside = new Room({
      saved,
      save: (s: unknown) => { this.room.storage.put("room", s).catch((e) => console.error("gap: not saved:", e)); },
    });
  }

  onConnect(conn: Party.Connection) {
    const id = String(++this.count);
    if (!this.inside.connect(id, (text: string) => conn.send(text), () => conn.close())) { conn.close(); return; }
    this.ids.set(conn, id);
    this.timer ??= setInterval(() => void this.inside.step(), 500);
  }

  onMessage(text: string, sender: Party.Connection) {
    const id = this.ids.get(sender);
    if (id) this.inside.message(id, text);
  }

  onClose(conn: Party.Connection) {
    const id = this.ids.get(conn);
    if (id) this.inside.close(id);
    if (!this.inside.people.size && this.timer) { clearInterval(this.timer); this.timer = null; }   // an empty room costs nothing
  }

  onError(conn: Party.Connection) { this.onClose(conn); }
}
