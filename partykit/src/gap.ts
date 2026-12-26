/**
 * The Gap on a server: desks and visitors in different browsers and terminals (embed/gap/room.js holds all of it;
 * docs/rooms-gap.md). One room, one ledger. It is kept in the room's storage, so what was in the gap or on the shelf when the
 * last visitor left is still there for the next one. Join with embed/gap.html?room=wss://HOST/parties/gap/ROOM
 */
import { Server, type Connection, type WSMessage } from "partyserver";
// @ts-expect-error: plain JavaScript, shared with the page and the native hub
import { Room } from "../../embed/gap/room.js";
// @ts-expect-error: the same
import { isFriends } from "../../embed/gap/wire.js";

export class GapParty extends Server {
  private inside!: Room;
  private timer: ReturnType<typeof setInterval> | null = null;
  // A visitor can choose conn.id (?_pk=), so the room counts connections itself.
  private ids = new WeakMap<Connection, string>();
  private count = 0;

  async onStart() {
    const saved = await this.ctx.storage.get("room");
    this.inside = new Room({
      saved,
      friends: isFriends(this.name),
      save: (s: unknown) => { this.ctx.storage.put("room", s).catch((e: unknown) => console.error("gap: not saved:", e)); },
    });
  }

  onConnect(conn: Connection) {
    const id = String(++this.count);
    if (!this.inside.connect(id, (text: string) => conn.send(text), () => conn.close())) { conn.close(); return; }
    this.ids.set(conn, id);
    this.timer ??= setInterval(() => void this.inside.step(), 500);
  }

  onMessage(sender: Connection, text: WSMessage) {
    const id = this.ids.get(sender);
    if (id) this.inside.message(id, text);
  }

  onClose(conn: Connection) {
    const id = this.ids.get(conn);
    if (id) this.inside.close(id);
    if (!this.inside.people.size && this.timer) { clearInterval(this.timer); this.timer = null; }   // an empty room costs nothing
  }

  onError(conn: Connection) { this.onClose(conn); }
}
