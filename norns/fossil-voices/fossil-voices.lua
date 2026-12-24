-- fossil-voices
-- v0.1 @waxfangs
--
-- scan a FOSSIL sculpture
-- and it sings its shape.
--
-- wide is low, thin is high,
-- every tower has a voice.
--
-- scan more: they join in
-- scan one again: it fades
-- scan anything else:
-- it becomes a melody, in
-- the last sculpture's voice
--
-- E1 : which sculpture
-- E2 : how fast it climbs
-- E3 : room
-- K2 : let it fade
-- K3 : an example
--
-- songs live in
-- data/fossil-voices/songs

engine.name = "FossilVoices"

local shape = include("fossil-voices/lib/shape")
local clamp = shape.clamp

local STAGE, V = 4, shape.TOWERS
local stage = {}                  -- slot -> a sculpture that's singing
local tunes = {}                  -- melodies on their way
local bells = {}                  -- single notes waiting for their moment
local shown = 1
local last_code, last_at = "", -100
local toast, toast_at = "", -100
local typed, typed_at, repeated = "", 0, false
local arriving = {}
local alive, next_example = true, 0
local songs_dir, own_dir, clocks = "", "", {}

local now = util.time
local function say(s) toast, toast_at = s, now() end
local function count() local n = 0; for i = 1, STAGE do if stage[i] then n = n + 1 end end; return n end
local function hz(n) return shape.hz(params:get("fv_root"), params:get("fv_scale"), n) end
local function luck(p) return math.random() < p * params:get("fv_luck") / 100 end

-- ---------- the song files ----------

local function read_file(path)
  local f = io.open(path, "r")
  if not f then return nil end
  local t = f:read("a"); f:close()
  return t
end
-- wherever it was put: sent by the Brick, dropped into either songs folder, or still in its sculpture's own folder
local function find_song(name)
  for _, d in ipairs({songs_dir, own_dir}) do
    for _, p in ipairs({d .. name .. "-song.txt", d .. name .. "/" .. name .. "-song.txt"}) do
      local t = read_file(p)
      if t then local s = shape.read(t); if s then return s end; print("fossil-voices: can't read " .. p) end
    end
  end
end
local function file_name(id) return string.format("FOSSIL-%03d", id) end

-- ---------- sculptures ----------

-- more voices together, each a little quieter
local function company() return 1 / math.sqrt(math.max(count(), 1)) end

local function sing(slot)
  local g = stage[slot]
  local k = clamp(math.floor(g.at), 1, #g.song.path)
  if g.resting then return end
  local row, c = g.song.path[k], company()
  for v = 1, V do
    local q, was = row[v], g.sung[v]
    if q then
      local key = q.n * 1000 + math.floor(c * 100)
      if not was or was.key ~= key or k - was.k >= 2 or k < was.k then
        engine.tower(slot - 1, v - 1, hz(q.n), q.a * c, q.x, q.b[1], q.b[2], q.b[3], q.b[4], q.b[5], q.b[6])
        if not was or was.n ~= q.n then                                       -- a new note rings a little, now and then with an answer
          local bell = params:get("fv_bells")
          if bell > 0 and #bells < 24 and now() - (g.rang or 0) > 1.1 then
            g.rang = now()
            bells[#bells + 1] = {at = now(), n = q.n + 10, amp = 0.32 * bell * c, x = q.x, b = q.b}
            if luck(0.35) then bells[#bells + 1] = {at = now() + 0.5 + math.random() * 1.6, n = q.n + ({13, 15, 12, 18})[math.random(4)], amp = 0.2 * bell * c, x = -q.x, b = q.b} end
          end
        end
        g.sung[v] = {n = q.n, k = k, key = key}
      end
    elseif was then engine.tower(slot - 1, v - 1, 100, 0, 0, 0, 0, 0, 0, 0, 0); g.sung[v] = nil end
  end
end
local function retune() for i = 1, STAGE do if stage[i] then stage[i].sung = {}; sing(i) end end end

local function let_go(slot, quick)
  local g = stage[slot]
  if not g then return end
  local s = quick or params:get("fv_fade")
  engine.fade(slot - 1, s)
  g.going, g.gone = now(), now() + s
end

-- its outline as rows of dots, so many wide at most; worked out once
local function rows_of(s, wide)
  s.rows = s.rows or {}
  if s.rows[wide] then return s.rows[wide] end
  local h = 46
  local mm = math.max(s.height / h, s.reach * 2 / wide, 1.15)                  -- small ones stay small next to tall ones
  local r, n = {}, #s.slices
  h = clamp(math.floor(s.height / mm + 0.5), 6, 46)
  for y = 1, h do
    local l, seen = s.slices[clamp(math.ceil(y / h * n), 1, n)], {}
    for _, o in ipairs(l.o) do local a, b = math.floor(o[1] / mm + 0.5), math.floor(o[2] / mm + 0.5); seen[#seen + 1] = {a, math.max(b - a, 1)} end
    r[y] = seen
  end
  s.rows[wide] = r
  return r
end

local function find(key) for i = 1, STAGE do if stage[i] and stage[i].key == key then return i end end end

local function wake(key, label, song)
  local slot
  for i = 1, STAGE do if not stage[i] then slot = i; break end end
  if not slot then                                                                  -- the table is full: one that's leaving, or the oldest, makes room
    slot = 1
    for i = 2, STAGE do local a, b = stage[i], stage[slot]; if (a.going and not b.going) or ((a.going ~= nil) == (b.going ~= nil) and a.born < b.born) then slot = i end end
    engine.fade(slot - 1, 6)
  end
  shape.prepare(song)
  stage[slot] = {key = key, label = label, song = song, at = 1, sung = {}, born = now(), wait = 0}
  shown = slot
  sing(slot)
end

local function sculpture(key, label, song)
  local i = find(key)
  if i then
    shown = i
    if stage[i].going then stage[i].going, stage[i].gone, stage[i].sung = nil, nil, {}; sing(i); say(stage[i].name .. " stays")
    else let_go(i); say(stage[i].name .. " fades") end
    return
  end
  wake(key, label, song())
  stage[shown].name = type(key) == "number" and label or "example " .. label
  if stage[shown].song.invented then say("no song file: from its number") else say(stage[shown].name) end
end
local function by_number(id) sculpture(id, file_name(id), function() return find_song(file_name(id)) or shape.invent(id) end) end
local function example(e) sculpture("example " .. e, e, function() return find_song("FOSSIL-" .. e) or shape.invent(e:byte()) end) end

-- ---------- words ----------

local function word(text)
  local m = shape.melody(text)
  if #m.notes == 0 then say("nothing to sing in that"); return end
  for i = #tunes, 1, -1 do if tunes[i].word == text then table.remove(tunes, i) end end        -- scanned again: from the start
  while #tunes >= 3 do table.remove(tunes, 1) end
  -- the voice of the sculpture that was scanned last, if one is singing
  local who
  for i = 1, STAGE do local g = stage[i]; if g and not g.going and (not who or g.born > who.born) then who = g end end
  m.i, m.round, m.next, m.lit = 1, 1, now() + 0.3, 0
  if who then m.colour = who.song.colour; m.shift = math.floor(clamp(who.song.middle - 7, -3, 4) + 0.5); m.of = who.label else m.shift = 0 end
  tunes[#tunes + 1] = m
end

local function play_tunes(t)
  for i = #tunes, 1, -1 do
    local m = tunes[i]
    if t >= m.next then
      local q = m.notes[m.i]
      if not q then
        m.round, m.i = m.round + 1, 1
        if m.round > params:get("fv_rounds") then table.remove(tunes, i) else m.next = t + m.beat * 2 end
      else
        local quiet = 0.8 ^ (m.round - 1)
        local b, f = m.colour, hz(q.n + 7 + m.shift)
        while f > 1400 do f = f / 2 end
        engine.note(f, 0.75 * quiet / math.sqrt(#tunes), ((m.i % 5) - 2) * 0.22, 0.03 + m.round * 0.03, 1.6 + q.len * m.beat * 2.2, b[1], b[2], b[3], b[4], b[5], b[6])
        if m.round > 1 and luck(0.3) and #bells < 24 then bells[#bells + 1] = {at = t + m.beat * 1.5, n = q.n + 10 + m.shift, amp = 0.2 * quiet, x = 0, b = b} end
        m.lit, m.i, m.next = q.at, m.i + 1, m.next + q.len * m.beat
        if m.next < t then m.next = t + 0.05 end
      end
    end
  end
  for i = #bells, 1, -1 do
    local q = bells[i]
    if t >= q.at then
      local f = hz(q.n)
      while f > 1800 do f = f / 2 end
      engine.note(f, q.amp, q.x, 0.02, 3.5, q.b[1], q.b[2], q.b[3], q.b[4], q.b[5], q.b[6])
      table.remove(bells, i)
    end
  end
end

-- ---------- the line climbs ----------

local function climb(dt, t)
  local gone = false
  for i = 1, STAGE do
    local g = stage[i]
    if g then
      if g.gone and t >= g.gone then stage[i] = nil; gone = true
      elseif not g.going then
        if t < g.wait then                                                           -- it lingers, or rests before the next climb
        elseif g.resting then
          g.resting = nil; g.at = 1; g.sung = {}
          if type(g.key) == "number" and g.song.invented then local s = find_song(file_name(g.key)); if s then shape.prepare(s); g.song = s; say(g.label .. ": its song is here") end end
          sing(i)
        else
          local before = math.floor(g.at)
          g.at = g.at + dt * #g.song.path / (params:get("fv_climb") * clamp(g.song.height / 100, 0.4, 1.4))
          if g.at >= #g.song.path + 1 then
            -- at the top everything lets go but one low tone, then it begins again
            g.at, g.resting, g.wait, g.sung = #g.song.path, true, t + 5 + math.random() * 3 * params:get("fv_luck") / 100, {}
            engine.fade(i - 1, 7)
            local b = g.song.colour
            engine.tower(i - 1, 0, hz(g.song.ground), 0.5 * company(), 0, b[1], b[2], b[3], b[4], b[5], b[6])
          elseif math.floor(g.at) ~= before then
            sing(i)
            if luck(0.02) then g.wait = t + 1.5 + math.random() * 4 end                 -- an accident: it likes it here
          end
        end
      end
    end
  end
  if gone then
    if not stage[shown] then for k = 1, STAGE do if stage[k] then shown = k; break end end end
    retune()
  end
end

-- ---------- the scanner ----------

local function scanned(code)
  local t = now()
  if code == last_code and t - last_at < 1.5 then last_at = t; return end               -- held in front of it a little too long
  last_code, last_at = code, t
  print("fossil-voices: scanned " .. code)
  local what, x = shape.what(code)
  if what == "sculpture" then by_number(x) elseif what == "example" then example(x) elseif what == "word" then word(x) end
end
local function finish(enter)
  local code = typed
  typed = ""
  if #code >= 2 or (enter and #code == 1) then scanned(code) end
end
-- with an Enter at the end, or a Tab, or nothing: then a short silence is the end
local function on_code(c, z)
  repeated = z == 2
  if z == 1 and (c == "ENTER" or c == "KPENTER" or c == "TAB") then finish(true) end
end
local function on_char(c)
  if repeated or #typed > 300 then return end
  typed = typed .. c; typed_at = now()
end
-- some scanners don't look enough like a keyboard for the norns: those are listened to all the same
local scanner_here = false
local function look_for_scanner()
  scanner_here = false
  for _, d in pairs(hid.devices) do
    local keys = {}
    for _, c in pairs(d.codes and d.codes[1] or {}) do keys[c] = true end           -- 1: keys
    if d.is_ascii_keyboard then scanner_here = true
    elseif keys[2] and keys[30] and keys[44] then scanner_here = true; d.event = function(typ, c, v) if typ == 1 then keyboard.process(typ, c, v) end end end
  end
end

-- ---------- from the Brick (link.c in FOSSIL) ----------

local function whole(id, check, text)
  if shape.check(text) ~= check then return false end
  local s = shape.read(text)
  if not s or s.number ~= id then return false end
  local p = songs_dir .. file_name(id) .. "-song.txt"
  local f = io.open(p .. ".new", "w")
  if not f then return false end
  local ok = f:write(text); f:close()
  return ok and os.rename(p .. ".new", p) and true or false
end
local function on_osc(path, a, from)
  if path == "/fossil/hello" then osc.send(from, "/fossil/here", {1}); return end
  if path ~= "/fossil/song" or #a < 5 or type(a[5]) ~= "string" then return end
  local id, check, part, parts = a[1], a[2], a[3], a[4]
  for i = 1, 4 do if math.type(a[i]) ~= "integer" then return end end
  if id < 1 or id > 99999 or parts < 1 or parts > 200 or part < 1 or part > parts then return end
  local got = function() osc.send(from, "/fossil/got", {tostring(id), tostring(check)}) end
  local p = arriving[id]
  if p and p.check == check and p.done then got(); return end
  if not p or p.check ~= check then
    local old = read_file(songs_dir .. file_name(id) .. "-song.txt")
    p = {check = check, n = 0, parts = {}, at = now(), done = old ~= nil and shape.check(old) == check}
    arriving[id] = p
    if p.done then got(); return end
  end
  p.at = now()
  if not p.parts[part] then p.parts[part] = a[5]; p.n = p.n + 1 end
  if p.n < parts then return end
  if whole(id, check, table.concat(p.parts)) then p.done, p.parts = true, {}; got(); say("song of " .. file_name(id) .. " is here")
  else arriving[id] = nil end
end

-- ---------- screen ----------

function redraw()
  screen.clear()
  local t, n = now(), count()
  if n == 0 then
    -- an empty plate, and the line going up and down over it
    local y = 34 - math.floor(16 * math.sin(t * 0.6) + 0.5)
    screen.level(2); screen.rect(44, 55, 40, 1); screen.fill()
    screen.level(6); screen.rect(50, y, 28, 1); screen.fill()
    screen.level(10); screen.move(64, 8); screen.text_center(scanner_here and "scan a sculpture" or "plug in the scanner")
    screen.level(3); screen.move(64, 63); screen.text_center("K3 example")
  else
    local w, x = 128 / n, 0
    for i = 1, STAGE do
      local g = stage[i]
      if g then
        local s, cx, own = g.song, math.floor(x + w / 2), i == shown
        local rows = rows_of(s, n > 2 and 28 or 46)
        local dim = g.going and clamp(1 - (t - g.going) / math.max(g.gone - g.going, 0.1), 0, 1) or clamp((t - g.born) / 1.2, 0, 1)
        local h = #rows
        local line = clamp(math.ceil(g.at / #s.path * h), 1, h)
        if g.resting then line = 0 end
        -- inside: faint, and brighter where the line has been
        for part = 1, 2 do
          local lv = math.floor((part == 1 and 1 or 3) * dim + 0.5)
          if lv > 0 then
            local any = false
            screen.level(lv)
            for y = 1, h do if (part == 2) == (y <= line) then for _, o in ipairs(rows[y]) do screen.rect(cx + o[1], 56 - y, o[2], 1); any = true end end end
            if any then screen.fill() end
          end
        end
        -- its edge
        screen.level(math.floor((own and 10 or 6) * dim + 0.5))
        for y = 1, h do for _, o in ipairs(rows[y]) do screen.rect(cx + o[1], 56 - y, 1, 1); if o[2] > 1 then screen.rect(cx + o[1] + o[2] - 1, 56 - y, 1, 1) end end end
        screen.fill()
        if line > 0 and not g.going then
          screen.level(15)
          for _, o in ipairs(rows[line]) do screen.rect(cx + o[1] - 2, 56 - line, o[2] + 4, 1) end
          screen.fill()
        end
        if t - toast_at >= 3 or n > 2 then
          screen.level(own and 7 or 3); screen.move(cx, 63)
          screen.text_center(type(g.key) == "number" and string.format("%03d", g.key) .. (s.invented and "?" or "") or n < 3 and g.name or g.label)
        end
        x = x + w
      end
    end
  end
  -- the word that's singing, letter by letter
  local m = tunes[#tunes]
  if m then
    local from = clamp(m.lit - 9, 1, math.max(#m.word - 19, 1))
    local part = m.word:sub(from, from + 19)
    screen.level(0); screen.rect(0, 0, 128, 10); screen.fill()
    local wide = #part * 6
    for i = 1, #part do
      local c = part:sub(i, i)
      if c:byte() < 128 and c:byte() > 31 then screen.level(from + i - 1 == m.lit and 15 or 4); screen.move(64 - wide / 2 + (i - 1) * 6 + 3, 8); screen.text_center(c) end
    end
  end
  if t - toast_at < 3 and n > 0 then
    if n > 2 then screen.level(0); screen.rect(0, 56, 128, 8); screen.fill() end
    screen.level(9); screen.move(64, 63); screen.text_center(toast)
  elseif t - toast_at < 3 and n == 0 then
    screen.level(0); screen.rect(0, 56, 128, 8); screen.fill()
    screen.level(9); screen.move(64, 63); screen.text_center(toast)
  end
  screen.update()
end

-- ---------- hands on ----------

function enc(n, d)
  if n == 1 then for _ = 1, STAGE do shown = (shown - 1 + (d > 0 and 1 or -1)) % STAGE + 1; if stage[shown] or count() == 0 then break end end
  elseif n == 2 then params:delta("fv_climb", -d); say("climbs in " .. params:string("fv_climb"))
  elseif n == 3 then params:delta("fv_room", d); say("room " .. params:string("fv_room")) end
end
function key(n, z)
  if z == 0 then return end
  if n == 2 then if stage[shown] and not stage[shown].going then say(stage[shown].name .. " fades"); let_go(shown) end
  elseif n == 3 then
    local e = ({"A", "B"})[next_example % 2 + 1]
    next_example = next_example + 1
    example(e)
  end
end

local function heartbeat()
  local last, cleaned, looked, trouble = now(), 0, 0, -100
  while alive do
    clock.sleep(1 / 30)
    local t = now()
    local dt = clamp(t - last, 0, 0.25)
    last = t
    -- whatever goes wrong with one thing, the show goes on
    local ok, err = pcall(function()
      if #typed > 0 and t - typed_at > 0.3 then finish(false) end
      climb(dt, t)
      play_tunes(t)
      if t - looked > 2 then looked = t; look_for_scanner() end
      if t - cleaned > 60 then cleaned = t; for id, p in pairs(arriving) do if t - p.at > 60 then arriving[id] = nil end end end
    end)
    if not ok and t - trouble > 5 then trouble = t; print("fossil-voices: " .. tostring(err)) end
  end
end

function init()
  math.randomseed(os.time())
  songs_dir = norns.state.data .. "songs/"
  own_dir = _path.code .. "fossil-voices/songs/"
  util.make_dir(songs_dir)

  params:add_separator("fv_head", "fossil-voices")
  params:add_control("fv_level", "level", controlspec.new(0, 1, "lin", 0.01, 0.8))
  params:set_action("fv_level", function(v) engine.level(v) end)
  params:add_control("fv_climb", "one climb", controlspec.new(15, 300, "exp", 1, 75, "s"))
  params:add_control("fv_room", "room", controlspec.new(0, 1, "lin", 0.01, 0.5))
  params:set_action("fv_room", function(v) engine.room(v) end)
  params:add_control("fv_bells", "bells", controlspec.new(0, 1, "lin", 0.01, 0.6))
  params:add_number("fv_luck", "accidents", 0, 100, 35, function(p) return p:get() .. "%" end)
  params:add_control("fv_fade", "fades in", controlspec.new(2, 60, "exp", 1, 14, "s"))
  params:add_number("fv_rounds", "a word is sung", 1, 12, 3, function(p) return p:get() .. "x" end)
  params:add_control("fv_root", "lowest tone", controlspec.new(41, 82, "exp", 0.01, 55, "hz"))
  params:set_action("fv_root", function() retune() end)
  local names = {}
  for i, s in ipairs(shape.scales) do names[i] = s.name end
  params:add_option("fv_scale", "scale", names, 1)
  params:set_action("fv_scale", function() retune() end)
  params:add_trigger("fv_hush", "everything fades")
  params:set_action("fv_hush", function() tunes, bells = {}, {}; for i = 1, STAGE do if stage[i] and not stage[i].going then let_go(i, 6) end end end)
  engine.level(params:get("fv_level"))
  engine.room(params:get("fv_room"))

  keyboard.code, keyboard.char = on_code, on_char
  osc.event = on_osc
  look_for_scanner()
  clocks[1] = clock.run(heartbeat)
  clocks[2] = clock.run(function() while alive do clock.sleep(1 / 15); local ok, e = pcall(redraw); if not ok then print("fossil-voices: " .. tostring(e)); clock.sleep(1) end end end)
end

function cleanup()
  alive = false
  for i = 1, STAGE do if stage[i] then engine.fade(i - 1, 1) end end
end
