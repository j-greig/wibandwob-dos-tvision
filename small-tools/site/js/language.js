// How a tool is written, on one short page. The whole language is longer; this is the part a
// small model gets right. The desk's own checker names the line when something is wrong.
import { READY, MORE } from "./ready.js";

export const LANGUAGE = `A tool is lines of text. Each line starts with one of these words. No other language works.

app NAME                 first line, always
about ONE SENTENCE       second line
colours white on blue    letters on ground. Grounds: blue red green brown cyan magenta black
size 40                  always 40
can sound                only if it rings
let x = 0                a value that starts again each time
keep x = 0               a value that is remembered
calc total = a * 2       follows other values by itself. Never set it in an action
list jobs                a remembered list, empty. list jobs = "one", "two" starts with two lines.
                         A line may have cells: "Ann | 2"
head WORDS   foot WORDS  bars at the top and bottom, one each
text WORDS   centre WORDS   gap   line
big WORDS                large digits, one thing a line, at most 9 letters. pad(x, -7) stands still
row 18 *  ...  end       the lines between go side by side: the first on the left, the next on the right
button LABEL : ACTIONS   buttons side by side. Short labels, all different
field NAME LABEL         a line to type in. First: let NAME = ""
check NAME LABEL         a tick box. First: let NAME = 0
meter A of B             a bar
show jobs 6              a list to choose from, 6 rows
table jobs 6 Name, Score the same with columns and headings
chart nums 6             upright bars of the last numbers in a list
every 1 if CONDITION : ACTIONS     each second
when CONDITION : ACTIONS           once, each time it becomes true
start : ACTIONS                    when it opens
if CONDITION ... else ... end      on lines of their own: seen only while true

ACTIONS are parted by ; and done in order. An action may end in: if CONDITION
  The if stands last and is for that one action only, so repeat it where it is needed:
    say "It is full" if count(names) >= 12; add names "{who}" if count(names) < 12
  Ask before you change: with the add first, the 12th person would be told it is full
  if(c, a, b) is for values, never round an action. Use count(names), never a second number that counts too
  Several things on one if go in a do line of your own. Change or clear what the if asks about only there:
    button Add : do join if who != "" and count(names) < 12
    do join : add names "{who} | {cups}"; who = ""; cups = 1      every box is emptied after adding
  x = x + 1    ring    say "Words {x}"    add jobs "{who} | 0"    drop jobs 1 (the oldest)
  drop jobs (the line a person chose, or the newest)
  clear jobs (never jobs = "")   put jobs, 2, 1, "new" (line 2, cell 1)    sort jobs    after 2 x = 0
WORDS may hold {expressions}: text {count(jobs)} jobs
EXPRESSIONS: + - * / %  == != < > <= >=  and or not (never & in a condition)  & joins words  if(c, a, b)  min max abs floor
  round(x, 2) random(1, 6) pick(jobs) pad money(x) mmss(seconds) count(l) item(l, n) cell(l, n, 2)
  find(l, "Ann") is its line, or 0, and finds Anna too: is it there = item(l, find(l, x)) == x
   chosen(l) at(l) sum(l, 2) has(text, part) clock() date() day()

A number a person already knows, such as a bill or a score, is typed in a field and works in sums: calc total = bill * 1.1
Never let a number go past its end: say what happens at 0, at the last one and when a press is refused.
A surprise, such as when the music stops: left = random(10, 40) when Start is pressed, and never show left.
There are no loops, functions, files, web pages or pictures. A name must be made with let, keep, calc or list before it is used.`;

export function lesson(kind) {
  const near = [...READY, ...MORE].find((r) => r.kind === kind) || READY[0];
  return { language: LANGUAGE, example: near.text };
}
