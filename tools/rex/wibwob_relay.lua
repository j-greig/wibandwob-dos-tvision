-- wibwob_relay.lua: the person's whole Rex workspace as a sense for the WibWob-DOS residents.
--
--   rex do tools/rex/wibwob_relay.lua --all                       # desk at /tmp/wwdos.sock
--   rex do tools/rex/wibwob_relay.lua --all sock=/tmp/wibwob_pan.sock board=<deck dir>
--
-- Every program status report (OSC 7501), program exit, bell and block/session change in any
-- tab goes to the desk as `rex_event` (app/rex_sense.cpp): the Feed shows it, a blocked or failed
-- program wakes the residents, and Scramble remarks on it. With board=<dir>, it also writes the
-- Switchboard deck's data files there (switch.board, switch.feed, switch.data): see
-- modules-private/works/screens/switchboard. The desk's own reports (app=wibwob) are skipped.
-- Docs: docs/rex.md.

local repo = rex.args.repo or os.getenv("WWDOS_REPO") or "."
local sock = rex.args.sock or os.getenv("WWDOS_SOCKET") or "/tmp/wwdos.sock"
local board = rex.args.board
local send = repo .. "/tools/rex/desk_send.py"

local labels = {}     -- block id -> label
local sessions = {}   -- session id -> label
local blocks = {}     -- block id -> {session, label, state, app, msg, kind, exit}
local feed = {}       -- newest last: {who, text}
local counts = {bells = 0, exits = 0, failures = 0, reports = 0}

local function short(id) return (id or ""):sub(-6) end

local function sessionLabel(sid)
  if sid and not sessions[sid] then
    local v = rex.session.view{ session_id = sid }
    sessions[sid] = (v and v.label) or short(sid)
  end
  return sessions[sid] or ""
end

local function blockLabel(sid, bid)
  if bid and not labels[bid] then
    local r = rex.session.list_blocks{ session_id = sid }
    for _, b in ipairs((r and r.blocks) or {}) do labels[b.block_id] = b.label or short(b.block_id) end
    labels[bid] = labels[bid] or short(bid)
  end
  return labels[bid] or ""
end

local function tell(fields)
  local argv = { "python3", send, sock, "rex_event" }
  for k, v in pairs(fields) do
    if v ~= nil and v ~= "" then argv[#argv + 1] = k .. "=" .. tostring(v) end
  end
  local r, err = rex.exec(argv)
  if r == nil then print("relay: " .. tostring(err)) elseif not r.ok then print("relay: " .. r.stderr) end
end

-- ---------------------------------------------------------------- the Switchboard's files

local function oneLine(s) return (tostring(s or ""):gsub("[%c]", " ")) end

local function writeFile(name, text)
  local tmp = board .. "/" .. name .. ".tmp"
  local f = io.open(tmp, "w")
  if not f then return end
  f:write(text)
  f:close()
  os.rename(tmp, board .. "/" .. name)   -- the deck never reads half a file
end

local function writeBoard()
  if not board then return end
  local cols = { { "Working", "working" }, { "Waiting on you", "blocked" }, { "Done", "done" }, { "Failed", "error" } }
  local out = {}
  local n = { working = 0, blocked = 0, done = 0, error = 0 }
  for _, c in ipairs(cols) do
    out[#out + 1] = "column " .. c[1]
    for _, b in pairs(blocks) do
      if b.state == c[2] then
        n[c[2]] = n[c[2]] + 1
        out[#out + 1] = "card " .. oneLine((b.app ~= "" and b.app or b.label) .. ": " .. (b.msg ~= "" and b.msg or b.state)) ..
                        " #" .. oneLine(b.session):gsub("%s", "-")
      end
    end
  end
  writeFile("switch.board", table.concat(out, "\n") .. "\n")
  -- per-session activity for the vu meter, the latest waiting message for the ticker
  local data = { "working " .. n.working, "blocked " .. n.blocked, "done " .. n.done, "failed " .. n.error,
                 "bells " .. counts.bells, "exits " .. counts.exits, "reports " .. counts.reports }
  local waiting = "nothing is waiting on you"
  for _, b in pairs(blocks) do
    if b.state == "blocked" then waiting = (b.app ~= "" and b.app or b.label) .. " in " .. b.session .. ": " .. b.msg end
  end
  data[#data + 1] = "waiting " .. oneLine(waiting)
  local per, i = {}, 0
  for sid, label in pairs(sessions) do
    local busy = 0
    for _, b in pairs(blocks) do
      if b.sid == sid then
        if b.state == "working" then busy = busy + 60 elseif b.state == "blocked" then busy = busy + 100
        elseif b.state == "done" then busy = busy + 20 end
      end
    end
    i = i + 1
    if i <= 8 then data[#data + 1] = "s" .. i .. " " .. math.min(100, busy); per[#per + 1] = oneLine(label):sub(1, 3) end
  end
  data[#data + 1] = "sessions " .. table.concat(per, "|")
  writeFile("switch.data", table.concat(data, "\n") .. "\n")
end

local function writeFeed(who, text)
  if not board then return end
  feed[#feed + 1] = { who = who, text = text }
  if #feed > 40 then table.remove(feed, 1) end
  local out = { "me @james" }
  for _, p in ipairs(feed) do
    out[#out + 1] = "post @" .. oneLine(p.who == "" and "rex" or p.who):gsub("%s", "-") .. " now"
    out[#out + 1] = oneLine(p.text)
  end
  writeFile("switch.feed", table.concat(out, "\n") .. "\n")
end

-- ---------------------------------------------------------------- events

local function where(ctx)
  local sid, bid = ctx.session_id, ctx.block_id
  local b = blocks[bid] or { sid = sid, state = "", app = "", msg = "", kind = "" }
  b.sid = sid
  b.session = sessionLabel(sid)
  b.label = blockLabel(sid, bid)
  blocks[bid] = b
  return b
end

local function report(ctx, r)
  if (r.effective_app or r.app) == "wibwob" then return end
  local b = where(ctx)
  if r.updated_at and b.updated == r.updated_at then return end
  b.updated = r.updated_at
  b.state, b.app, b.msg, b.kind = r.state or "", r.effective_app or r.app or "", r.msg or "", r.kind or ""
  counts.reports = counts.reports + 1
  tell{ kind = "status", block = ctx.block_id, session = b.session, label = b.label, state = b.state,
        status_kind = b.kind, app = b.app, msg = b.msg, progress = r.progress }
  writeFeed(b.app ~= "" and b.app or b.label, b.state .. (b.msg ~= "" and (": " .. b.msg) or "") .. " (" .. b.label .. ")")
  writeBoard()
end

rex.on("terminal.program_status_changed", function(ctx, ev)
  if (ev.id or "") == "" then report(ctx, ev.record or {}) end
end)

rex.on("terminal.program_status_removed", function(ctx, ev)
  local b = blocks[ctx.block_id]
  if not b or b.state == "" then return end
  for _, id in ipairs(ev.ids or {}) do
    if id == "" then
      b.state, b.msg, b.kind, b.updated = "", "", "", nil
      tell{ kind = "status", block = ctx.block_id, session = b.session, label = b.label, state = "clear" }
      writeBoard()
      return
    end
  end
end)

-- Rex attaches the event stream after loading this script. Only then can it
-- read the blocks of sessions that were already running.
local function catchUp()
  local list = rex.call("session.list")
  for _, s in ipairs((list and list.sessions) or {}) do
    local sid = s.session_id
    local result = rex.session.list_blocks{session_id = sid}
    if result then sessions[sid] = s.label or short(sid) end
    for _, block in ipairs((result and result.blocks) or {}) do
      if block.creator_name == "com.superlogical.terminal" then
        local bid = block.block_id
        labels[bid] = block.label or short(bid)
        local status = rex.call("com.superlogical.terminal.program_status",
                                {session_id = sid, block_id = bid, args = {}})
        for _, r in ipairs((status and status.records) or {}) do
          if (r.id or "") == "" then report({session_id = sid, block_id = bid}, r) end
        end
      end
    end
  end
  writeBoard()
  if board and rex.args.ready then writeFile("switch.ready", tostring(rex.args.ready)) end
end

rex.after(0.2, catchUp)

rex.on("terminal.child_exited", function(ctx, ev)
  local b = where(ctx)
  counts.exits = counts.exits + 1
  local code = ev.exit_code or 0
  if code ~= 0 then
    counts.failures = counts.failures + 1
    b.state, b.msg = "error", "exit " .. code
  end
  tell{ kind = "exit", block = ctx.block_id, session = b.session, label = b.label, exit = code }
  writeFeed(b.label, code == 0 and "exited" or ("stopped with exit " .. code))
  writeBoard()
end)

rex.on("terminal.bell", function(ctx, ev)
  local b = where(ctx)
  counts.bells = counts.bells + 1
  tell{ kind = "bell", block = ctx.block_id, session = b.session, label = b.label }
  writeFeed(b.label, "ding")
  writeBoard()
end)

rex.on("block_closed", function(ctx, ev)
  local bid = ev.block_id or (ev.payload and ev.payload.block_id)
  local b = blocks[bid]
  if b then
    tell{ kind = "block", what = "closed", block = bid, session = b.session, label = b.label }
    blocks[bid] = nil
    writeBoard()
  end
end)

rex.on("session_created", function(ctx, ev)
  local s = (ev.payload and ev.payload.session) or ev.session or {}
  if s.session_id then sessions[s.session_id] = s.label or short(s.session_id) end
  tell{ kind = "session", what = "created", session = s.label }
  writeBoard()
end)

rex.on("session_destroyed", function(ctx, ev)
  local sid = ev.session_id or (ev.payload and ev.payload.session_id)
  tell{ kind = "session", what = "destroyed", session = sessions[sid] or short(sid) }
  sessions[sid] = nil
  for bid, b in pairs(blocks) do if b.sid == sid then blocks[bid] = nil end end
  writeBoard()
end)

writeBoard()
