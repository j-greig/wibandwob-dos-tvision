# Small Tools

Describe a simple app, such as a sign-up sheet or a score board. AI builds it in about a minute, and you use it straight away.

- For people who run clubs, stalls, food banks and classrooms, whose jobs are too small for anybody to build software for.
- You ask in one sentence: "a sign-up sheet for our walk with 12 places".
- **Wib** writes the tool in the WibWob-DOS app language. The page opens it on a desktop in the browser and presses every button once.
- **Wob** is told only what you asked for, never how the tool is written. Wob uses it and says whether it did the job.
- You keep it in your browser or send it as a link.
- Another site's assistant can ask for a tool too. `club/` is one: a made-up walking club that asks for a sign-up sheet.

Our entry to the Cognizant Open Agentic Web Challenge.

## What is new and what is not

- New for the challenge: everything in this folder.
- Older, and ours: the WibWob-DOS desktop the tools run on (the rest of this repository). Its app language is from December 2026.
- Not ours: the agent runtime, from [cognizant-ai-labs/agentic-web](https://github.com/cognizant-ai-labs/agentic-web) (Apache-2.0), fetched by `tools/fetch.sh`. The font is Atkinson Hyperlegible Next (licence beside it).

## Run it

```
npm install && npm run fetch      # the desktop and the agent runtime; needs gh
npm run dev                       # both sites, with a scripted stand-in for the model
npm test                          # in another terminal
```

- Tools site: http://localhost:8787. Club: http://127.0.0.1:8787.
- `npm run dev:real` uses the real model through your Cloudflare account. `node tests/bench.mjs` then asks it for 24 tools and counts how many pass; it was never tuned on the last 12. Read the tools yourself too: `bench-out/`.
- `node tests/film.mjs tools|ready|club FOLDER` films the real sites for the video: pictures with their times.
- `python3 tests/cut.py FOLDER OUT.mp4` cuts those pictures into the video, with the words to say along the bottom.
- `node tests/club.mjs` asks the club for apps with the real model and opens the links it gives.
- After changing a `.hocon`: `KIT=<checkout of agentic-web> npm run build`.

## How it is made

| part | file |
|---|---|
| the two agents | `site/tool_bench.hocon` |
| what they can do on the page | `site/site-actions.js` |
| the page | `site/js/page.js` |
| the desktop, its limits, pressing the buttons | `site/js/desk.js` |
| a model's usual slips, each with its mend | `site/js/slips.js` |
| the language, as the model is taught it | `site/js/language.js`, `site/js/ready.js` |
| what other sites' assistants can do | `site/bridge/bridge-actions.js`, `site/js/pack.js` |
| both sites, the free model, links | `worker/index.js`, `worker/cost.js` |

## Safety and privacy

- A tool runs in a sandboxed frame. The page refuses any tool that asks for more than sound, and a person must allow the sound.
- What you type into a tool stays in your browser, unless you copy its link. "Copy link" puts the whole tool in the part of the address that no server sees.
- A tool that another site asked for is kept on our server under a short name, with the sentence that asked for it.
- The free chats have a ceiling for each day, in calls and in cost (`NEURONS_PER_DAY`: 90,000 is about one dollar).
- Your own model key goes straight to the provider you choose. Our server refuses a request that carries one.
- Throwing a tool away asks you first. So does contacting another site.

## Does it work?

- 27 December 2026, DeepSeek V4.1 Flash, 24 everyday wishes, one try each: 22 tools right, 1 partly, 1 wrong. About half a cent and 45 seconds a tool.
- Each tool was read and pressed by a second Claude session, not by the page's tester. The page's tester passed 20 and was right each time.
- The lesson was improved between rounds from what went wrong, so fresh wishes may do a little worse.

## Limits

- Tools can be wrong. Try one before you count money with it.
- A tool lives in one browser. Two people do not share its contents.
- No messages, payments, web pages or cameras: the language has no words for them.
