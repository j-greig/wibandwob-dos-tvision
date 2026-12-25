/**
 * The Gap as a party: desks and visitors in different browsers (embed/gap/room.js holds all of it; docs/crossings.md).
 * One room, one ledger. The ledger is kept in the room's storage, so what was in the gap or on the shelf when the last visitor
 * left is still there for the next one. Join with embed/gap.html?room=wss://HOST/parties/gap/ROOM
 */
import type * as Party from "partykit/server";
// @ts-expect-error: plain JavaScript, shared with the page and the native hub
import { Room } from "../../embed/gap/room.js";

export default class GapParty implements Party.Server {
  private inside!: Room;
  private timer: ReturnType<typeof setInterval> | null = null;

  constructor(readonly room: Party.Room) {}

  async onStart() {
    const saved = await this.room.storage.get("ledger");
    this.inside = new Room({ saved, save: (s: unknown) => { void this.room.storage.put("ledger", s); } });
  }

  onConnect(conn: Party.Connection) {
    if (!this.inside.connect(conn.id, (text: string) => conn.send(text))) { conn.close(); return; }
    this.timer ??= setInterval(() => void this.inside.step(), 500);
  }

  onMessage(text: string, sender: Party.Connection) { this.inside.message(sender.id, text); }

  onClose(conn: Party.Connection) {
    this.inside.close(conn.id);
    if (!this.inside.people.size && this.timer) { clearInterval(this.timer); this.timer = null; }   // an empty room costs nothing
  }

  onError(conn: Party.Connection) { this.onClose(conn); }
}
