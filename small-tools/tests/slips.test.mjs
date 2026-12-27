// Slips a model makes, and lines that look like slips and are right.
import test from "node:test";
import assert from "node:assert/strict";
import { slip } from "../site/js/slips.js";
import { READY, MORE } from "../site/js/ready.js";
import { LANGUAGE } from "../site/js/language.js";

const said = (line) => slip(`app T\nlist h\n${line}`)?.reason || "";

test("a slip is refused with the line that mends it", () => {
  for (const [line, mend] of [
    ['foot {if(lights & heating & alarm, "All done", "Not yet")}', /write and:/],
    ['text {if(a && b, "y", "n")}', /and, or, not/],
    ['button Check : if(answer == (a * b), score = score + 1; total = total + 1, else, total = 0)', /Put the if last/],
    ["button Check : x = 2 if a == 1 else x = 3", /no else/],
    ['button Reset : h = ""; x = 0', /clear h/],
    ['list names = ""', /only: list names/],
    ["button C : x += 1", /x = x \+ \.\.\./],
    ["button C : x++", /x = x \+ 1/],
    ["button Remove : drop h (chosen(h)) if count(h) > 0", /only: drop h/],
    ['button Join : add h "x" if count(h) < 12; say "The walk is full" if count(h) >= 12', /before the add h/],
    ["head OUR SUMMER WALK SIGN-UP SHEET AND {count(h)} PLACES LEFT", /too long/],
    ["if a = 1", /two equals/],
    ["button C : a = 1, b = 2", /not by a comma/],
    ["big {pad(a, -4)} | big {pad(b, -4)}", /row 18/],
  ]) assert.match(said(line), mend, line);
});

test("a full message that hangs on a calc is caught too", () => {
  const text = (join) => `app T\nlist h\ncalc free = 12 - count(h)\nbutton Join : ${join}`;
  assert.match(slip(text('add h "x" if free > 0; say "Full" if free == 0')).reason, /before the add/);
  assert.equal(slip(text('say "Full" if free == 0; add h "x" if free > 0')), null);
  assert.equal(slip(text('add h "x" if free > 0; say "Thank you"')), null);
});

test("a right line is left alone", () => {
  for (const line of [
    'text {if(a == 1 and b == 1, "a & b", "x" & y)}', 'button Go : says = if(a > 1, "x = 1", "b"); a = 1 if (b == "a & b")',
    'text Tea & cake: a = 1', 'if a >= 1', 'button A : x = min(1, 2); y = max(3, x)', "when a != 1 : ring", 'button A : x = a == 1',
  ]) assert.equal(said(line), "", line);
  for (const r of [...READY, ...MORE]) assert.equal(slip(r.text), null, r.kind);
});

test("the language page and the longest example fit in one answer", () => {
  assert.ok(LANGUAGE.length + Math.max(...[...READY, ...MORE].map((r) => r.text.length)) < 8000);
});
