// The slips a model makes when it writes a tool, each with the line that mends it. The desk's
// own checker finds the rest; it says what it could not read, not what to write instead.

const noWords = (s) => s.replace(/"[^"]*"/g, (w) => `"${"_".repeat(w.length - 2)}"`);

/** Up to the first comma or closing bracket that belongs to the opening one at `from`. */
function firstPart(s, from) {
  let deep = 0;
  for (let i = from; i < s.length; i++) {
    if (s[i] === "(") deep++;
    else if (s[i] === ")" && deep-- === 0) return s.slice(from, i);
    else if (s[i] === "," && deep === 0) return s.slice(from, i);
  }
  return s.slice(from);
}
const outside = (s) => { let deep = 0; return [...s].filter((c) => (c === "(" ? (deep++, false) : c === ")" ? (deep--, false) : deep === 0)).join(""); };

/** Every condition on a line: in if(c, a, b), and after the words if and when. */
function conditions(line) {
  const found = [];
  for (const m of line.matchAll(/\bif\(/g)) found.push(firstPart(line, m.index + 3));
  for (const m of line.matchAll(/(?:^when|\bif)\s+([^;:}]+)/g)) found.push(m[1]);
  return found;
}

/** The actions of a line, or "". A colon in a label or in quotes is not the one that starts them. */
function actionsOf(line) {
  if (!/^(button|every|when|key|start|touch|do)\b/.test(line)) return "";
  const at = line.search(/\s:\s|:\s|:$/);
  return at < 0 ? "" : line.slice(at).replace(/^\s*:/, "");
}

/** What tells how full a list is: count(list), and any calc made from it. */
function howFull(list, lines) {
  const count = `count(${list})`;
  const calcs = lines.filter((l) => l.includes(count)).map((l) => l.match(/^\s*calc\s+(\w+)/)?.[1]).filter(Boolean);
  return (condition) => condition.includes(count) || calcs.some((name) => new RegExp(`\\b${name}\\b`).test(condition));
}

/** A line that adds first and asks "is it full?" after tells the last one in that it is full. */
function askedLate(parts, counters) {
  for (const [i, part] of parts.entries()) {
    const list = part.match(/^(?:add|top)\s+(\w+)/)?.[1];
    if (!list) continue;
    const late = parts.slice(i + 1).find((p) => /^say\b/.test(p) && counters.get(list)?.(p.split(/\bif\b/).pop()));
    if (late) return `the say comes after the add, so the last one let in is told it is full. Put the say before the add ${list}`;
  }
  return "";
}

function slipIn(line, lists, counters) {
  const bare = noWords(line);
  const blank = bare.match(/^(?:let\s+)?list\s+(\w+)\s*=\s*""$/);
  if (blank) return `= "" puts one blank line in the list. For an empty list write only: list ${blank[1]}`;
  if (/^big\b.*\|\s*(big\b|\{)/.test(bare)) return "big shows one thing. For two side by side write row 18 * and then two lines of big and then end";
  for (const c of conditions(bare)) {
    if (/\belse\b/.test(c)) return "an action has no else. Write two actions: x = 2 if a == 1; x = 3 if a != 1";
    if (/&&|\|\|/.test(c)) return "a condition uses the words and, or, not. Write: a and b";
    if (/&/.test(outside(c))) return "& joins words. In a condition write and: if a == 1 and b == 1";
    if (/(^|[^=!<>])=([^=]|$)/.test(c)) return "a condition compares with two equals signs: if a == 1";
  }
  const parts = actionsOf(bare).split(";").map((a) => a.trim());
  const late = askedLate(parts, counters);
  if (late) return late;
  if (/^head\b/.test(bare) && line.replace(/\{[^}]*\}/g, "00").length - 5 > 38) return "the head is too long and will be cut. Keep it under 36 letters and put the rest in a text line";
  for (const part of parts) {
    if (/^if\b/.test(part)) return "an action cannot start with if. Put the if last, on each action: score = score + 1 if answer == a * b; says = \"No\" if answer != a * b";
    const drop = part.match(/^drop\s+(\w+)\s*\(?\s*chosen\(/);
    if (drop) return `chosen gives the words and drop wants a line. For the chosen line write only: drop ${drop[1]}`;
    const more = part.match(/^(\w+)\s*(\+\+|--|[+*/-]=)/);
    if (more) return `write it in full: ${more[1]} = ${more[1]} ${more[2][0]} ${/=/.test(more[2]) ? "..." : "1"}`;
    const set = part.match(/^(\w+)\s*=/);
    if (set && lists.has(set[1])) return `${set[1]} is a list. To empty it write: clear ${set[1]}. To add to it write: add ${set[1]} "words"`;
    if (/^\w+\s*=[^=]/.test(part) && /,\s*\w+\s*=[^=]/.test(outside(part))) return "actions are parted by ; and not by a comma";
  }
  return "";
}

/** The first slip in a text, as { line, reason }, or null. */
export function slip(text) {
  const lines = text.trim().split("\n");
  const lists = new Set(lines.map((l) => l.match(/^\s*list\s+(\w+)/)?.[1]).filter(Boolean));
  const counters = new Map([...lists].map((l) => [l, howFull(l, lines)]));
  let drawing = false;
  for (const [i, raw] of lines.entries()) {
    const line = raw.trim();
    if (drawing) { drawing = line !== "end"; continue; }
    if (/^(art|map)\b/.test(line)) { drawing = true; continue; }
    const reason = slipIn(line, lists, counters);
    if (reason) return { line: i + 1, reason };
  }
  return null;
}
