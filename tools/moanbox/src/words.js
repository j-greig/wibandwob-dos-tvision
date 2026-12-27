// What the box does to words before anybody else sees them.

export const KINDS = {
  broken: "something did not work",
  moan: "something got in the way, even if it is not a fault",
  idea: "a feature or a change you would like",
  unclear: "the documentation was wrong, missing or hard to follow",
  question: "something you want to know",
  thanks: "something that went well",
};
export const LIMITS = { words: 4000, about: 120, tried: 1500, expected: 1000, got: 1500, where: 200, name: 60, contact: 200 };

const INVISIBLE = /[\u0000-\u0008\u000b-\u001f\u007f-\u009f\u00ad\u061c\u200b\u200e\u200f\u202a-\u202e\u2060-\u206f\ufeff]|[\u{e0000}-\u{e007f}]/gu;

/** Control, direction and invisible characters out; the rest as it was typed. */
export const plain = (text, max) => String(text ?? "").replace(/\r\n?/g, "\n").replace(INVISIBLE, "").trim().slice(0, max);
export const oneLine = (text, max) => plain(String(text ?? "").replace(/\s+/g, " "), max);

const MASKS = [
  [/-----BEGIN [^-]+-----[\s\S]*?(?:-----END [^-]+-----|$)/g, "[key left out]"],
  [/\b(?:sk|pk|rk|ghp|gho|ghs|ghu|github_pat|xox[abprs]|AKIA|ASIA|AIza|glpat|npm|hf|eyJ)[-_A-Za-z0-9.]{12,}/g, "[key left out]"],
  [/\b((?:api[-_ ]?key|secret|token|password|passwd|pwd|bearer|authorization)\b["']?\s*[:=]?\s*["']?)(?=[^\s"']*\d)[^\s"',;]{8,}/gi, "$1[key left out]"],
  [/(?<![\w/+])(?=[\w+/-]*\d)(?=[\w+/-]*[A-Za-z])[\w+-]{40,}={0,2}(?![\w/])/g, "[key left out]"],
  [/[\w.+-]+@[\w-]+(?:\.[\w-]+)+/g, "[address left out]"],
  [/((?:\/Users|\/home|[A-Za-z]:\\Users)[/\\])[^/\\\s"'`:]+/g, "$1someone"],
  [/\b(?:\d{1,3}\.){3}\d{1,3}\b/g, (ip) => (/^(?:127\.|0\.0\.0\.0)/.test(ip) ? ip : "[address left out]")],
  [/\+?\d(?:[ ().-]?\d){9,}/g, "[number left out]"],
];
const LINK = /\b(?:https?:\/\/|www\.)[^\s<>"'`)\]]+/gi;
const OURS = /^https:\/\/(?:github\.com\/j-greig\/|(?:[\w-]+\.)?wibandwob\.com(?:\/|$)|wwdos\.vercel\.app(?:\/|$)|(?:www\.)?youtube\.com\/watch|x\.com\/)/i;
const HERE = /^https?:\/\/(?:localhost|127\.0\.0\.1)(?=[:/]|$)/i;

/** The version other people may read: keys, addresses, names of home folders, phone numbers and outside links are left out. */
export function forEverybody(text) {
  let t = String(text ?? "");
  t = t.replace(LINK, (u) => (OURS.test(u) || HERE.test(u) ? u : "[link left out]"));
  for (const [what, by] of MASKS) t = t.replace(what, by);
  return t;
}

/** For the mail to our own person: nothing a mail program would turn into a link. */
export const noLinks = (text) => String(text ?? "").replace(/:\/\//g, ": //").replace(/@/g, " at ")
  .replace(/(?<=[\p{L}\p{N}_-])\.(?=\p{L}{2,})/gu, "\u00b7");

/** A code block the words cannot climb out of, so GitHub makes no mention, link, picture or issue reference of them. */
export function fenced(text) {
  const longest = Math.max(2, ...[...text.matchAll(/`+/g)].map((m) => m[0].length));
  const fence = "`".repeat(longest + 1);
  return fence + "text\n" + text + "\n" + fence;
}

const SMALL = new Set("the and that this with from have was were are for not but you your when what which then than there their they them its just into only some does did can cant wont isnt very also been would could should about".split(" "));
export const wordsOf = (text) => new Set((String(text).toLowerCase().match(/[\p{L}\p{N}_]{3,}/gu) ?? []).filter((w) => !SMALL.has(w)));

/** 0 to 1: how much of the shorter text's words are in the other. */
export function alike(a, b) {
  const [x, y] = [wordsOf(a), wordsOf(b)];
  const least = Math.min(x.size, y.size);
  if (least < 3) return 0;
  let both = 0;
  for (const w of x) if (y.has(w)) both++;
  return both / least;
}
