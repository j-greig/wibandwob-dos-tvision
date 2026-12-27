// The mail to our own person, and the signed address of each moan's desk page.
import { noLinks } from "./words.js";

export async function sign(env, ref) {
  if (!env.ADMIN_TOKEN) throw new Error("ADMIN_TOKEN is not set");
  const key = await crypto.subtle.importKey("raw", new TextEncoder().encode(env.ADMIN_TOKEN), { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
  const sig = await crypto.subtle.sign("HMAC", key, new TextEncoder().encode("desk|" + ref));
  return [...new Uint8Array(sig)].slice(0, 16).map((b) => b.toString(16).padStart(2, "0")).join("");
}

export async function mailText(env, post) {
  const one = async (r) => {
    const d = JSON.parse(r.details);
    const lines = [["About", r.about], ["Said", r.words], ["Did", d.tried], ["Expected", d.expected], ["Got", d.got], ["Where", d.where], ["From", r.name], ["Answer to", r.contact], ["Came by", r.via]]
      .filter(([, v]) => v).map(([k, v]) => `${k}: ${noLinks(v)}`);
    const fate = r.shown ? "Public. It becomes a GitHub issue within the hour, unless it is a thank you." : r.public ? `NOT public yet, because: ${r.held}. Open the page below to decide.` : "Private: they did not want it shown.";
    return `${r.ref} (${r.kind})\n${lines.join("\n")}\n${fate}\n${env.SITE}/desk/${r.ref}?sig=${await sign(env, r.ref)}`;
  };
  const held = post.filter((r) => r.public && !r.shown).length;
  return {
    subject: `Moan box: ${post.length} new` + (held ? `, ${held} for you to decide` : ""),
    text: "Strangers wrote what follows. Links in it are broken on purpose.\n\n" + (await Promise.all(post.map(one))).join("\n\n----\n\n") + "\n",
  };
}
