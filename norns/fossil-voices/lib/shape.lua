-- FOSSIL VOICES: from a shape, a number or a word to what is sung. No sound and no screen in here.
-- Everything is tuned in whole-number ratios to one tone, so whatever stands together sounds together.
local shape = {}

shape.scales = {
  {name = "warm",  1/1, 9/8, 5/4, 3/2, 5/3},
  {name = "gold",  1/1, 9/8, 5/4, 3/2, 7/4},
  {name = "open",  1/1, 9/8, 4/3, 3/2, 16/9},
  {name = "dusk",  1/1, 6/5, 4/3, 3/2, 9/5},
}
shape.TOWERS = 6
local TOP = 21                                            -- the highest step a tower can reach

local function clamp(v, a, b) return v < a and a or v > b and b or v end
shape.clamp = clamp

-- n counts steps of the scale up from the lowest tone
function shape.hz(root, scale, n)
  local s = shape.scales[scale]
  return root * s[n % 5 + 1] * 2 ^ (n // 5)
end
-- wide is low, thin is high: 48 mm across the middle to the edge is the lowest step, 2.5 mm the 18th. Not rounded
function shape.step(r) return clamp(math.log(48 / math.max(r, 1)) / math.log(48 / 2.5) * 18, 0, TOP) end

-- low tones close together only growl: down there it's the first and the fifth, a little higher everything but the second
function shape.settle(n) if n < 5 then return n < 2 and 0 or 3 elseif n == 6 then return 5 end return n end

-- ---------- the check number, the same as the Brick's ----------

local crc_t = {}
for i = 0, 255 do local c = i; for _ = 1, 8 do c = (c & 1) == 1 and (0xedb88320 ~ (c >> 1)) or (c >> 1) end; crc_t[i] = c end
function shape.check(s)
  local c = 0xffffffff
  for i = 1, #s do c = crc_t[(c ~ s:byte(i)) & 255] ~ (c >> 8) end
  return (c ~ 0xffffffff) & 0x7fffffff
end

-- ---------- reading a song file (what's in it: song.c in FOSSIL) ----------

-- nil if it isn't one, or isn't whole
function shape.read(text)
  if type(text) ~= "string" or not text:match("^fossil%-song 1\r?\n") or not text:match("\nend%s*$") then return nil end
  local s = {number = tonumber(text:match("\nnumber (%d+)")), way = text:match("\nway (%u+)") or "", height = (tonumber(text:match("\nheight (%d+)")) or 0) / 10, slices = {}}
  for line in text:gmatch("[^\r\n]+") do
    if line:match("^%d+ ") then
      local t, o, w, kind, at = {}, {}, {}, nil, 0
      for word in line:gmatch("%S+") do
        if word == "t" then w = {b = {}}; t[#t + 1] = w; kind = "t"; at = 0
        elseif word == "o" then w = {}; o[#o + 1] = w; kind = "o"; at = 0
        elseif kind then
          local v = tonumber(word)
          if not v then return nil end
          at = at + 1
          if kind == "o" then w[at] = v / 10
          elseif at == 1 then w.id = v elseif at == 2 then w.x = v / 10 elseif at == 3 then w.y = v / 10 elseif at == 4 then w.r = v / 10
          elseif at <= 12 then w.b[at - 4] = v / 99 end
        end
      end
      for i = #t, 1, -1 do if not t[i].r or #t[i].b < 8 then return nil end end
      for i = #o, 1, -1 do if not o[i][2] then return nil end end
      s.slices[#s.slices + 1] = {t = t, o = o}
    end
  end
  if #s.slices < 4 or #s.slices > 400 then return nil end
  return s
end

-- ---------- a shape made from nothing but a number: always the same one ----------

local function dice(seed)
  local x = (seed * 2654435761 + 0x9e3779b9) & 0xffffffff
  return function(a, b)
    x = (x * 1664525 + 1013904223) & 0xffffffff
    local y = (x ~ (x >> 15)) & 0xffffff
    return a + (b - a) * y / 0x1000000
  end
end
function shape.invent(number)
  local d = dice(number)
  for _ = 1, 4 do d(0, 1) end
  local n, h = 1 + math.floor(d(0, 3.4)), math.floor(d(55, 115))
  local s, foot, towers = {number = number, way = "", height = h, slices = {}, invented = true}, d(24, 36), {}
  for i = 1, n do towers[i] = {x = n == 1 and 0 or (i - (n + 1) / 2) * d(16, 22), top = h * (i == 1 and 1 or d(0.55, 0.95)), r = d(5, 13), p = d(0, 6), f = d(0.04, 0.12), a = d(0.1, 0.4), lean = d(-6, 6), b = {d(0, .5), d(0, .4), d(0, .4), d(0, .3), d(0, .2), d(0, .2), d(0, .1), d(0, .1)}} end
  for z = 1, h do
    local t, o = {}, {}
    if z < 9 then t[1] = {id = 1, x = 0, y = 0, r = foot - z * 0.5, b = towers[1].b}; o[1] = {-t[1].r, t[1].r} else
      for i, q in ipairs(towers) do
        if z <= q.top then
          local r = q.r * (1 + q.a * math.sin(z * q.f + q.p)) * (1.25 - 0.75 * z / q.top)
          local x = q.x + q.lean * (z / h) ^ 2
          t[#t + 1] = {id = i, x = x, y = 0, r = math.max(r, 1.6), b = q.b}
          o[#o + 1] = {x - r, x + r}
        end
      end
    end
    s.slices[z] = {t = t, o = o}
  end
  return s
end

-- ---------- from the shape to its voices ----------

-- s.path[slice][voice] = {n = step, x = left to right, a = how loud, b = overtones}, or false where that voice is silent
function shape.prepare(s)
  local S, seen = s.slices, {}
  s.path = {}
  for _, l in ipairs(S) do for _, t in ipairs(l.t) do seen[t.id] = (seen[t.id] or 0) + 1 end end
  local voice, free, held, since, wide, bend = {}, {}, {}, {}, {}, {}
  for v = 1, shape.TOWERS do free[v] = true end
  local reach = 1
  for _, l in ipairs(S) do for _, o in ipairs(l.o) do reach = math.max(reach, math.abs(o[1]), math.abs(o[2])) end end
  s.reach = reach
  for k, l in ipairs(S) do
    local here, row = {}, {}
    for _, t in ipairs(l.t) do if seen[t.id] >= 4 then here[t.id] = t end end       -- a sliver that's gone after three slices is not a voice
    for id, v in pairs(voice) do if not here[id] then voice[id] = nil; free[v] = true; held[v] = nil; wide[v] = nil; bend[v] = nil end end
    local ids = {}
    for id in pairs(here) do ids[#ids + 1] = id end
    table.sort(ids)
    for _, id in ipairs(ids) do
      if not voice[id] then for v = 1, shape.TOWERS do if free[v] then voice[id] = v; free[v] = false; break end end end
    end
    local taken, total = {}, 0
    for _, id in ipairs(ids) do if voice[id] then total = total + 1 end end
    for v = 1, shape.TOWERS do row[v] = false end
    for _, id in ipairs(ids) do
      local v, t = voice[id], here[id]
      if v then
        wide[v] = wide[v] and wide[v] + (t.r - wide[v]) * 0.5 or t.r                -- a tiny ledge isn't a new note
        local want = shape.step(wide[v])
        if not held[v] or (math.abs(want - held[v]) > 0.7 and k - since[v] >= 4) then held[v] = math.floor(want + 0.5); since[v] = k end
        local n = shape.settle(held[v])
        for _ = 1, 4 do if taken[n] then n = shape.settle(n + 2); if taken[n] then n = n + 1 end end end
        if n > 20 then n = n - 5 end                             -- towers just as wide make a chord, not one tone
        taken[n] = true
        local b = bend[v] or {}
        for i = 1, 6 do local e = i < 6 and t.b[i] or math.max(t.b[6], t.b[7], t.b[8]); e = clamp(e * 1.7, 0, 0.8); b[i] = b[i] and b[i] + (e - b[i]) * 0.35 or e end
        bend[v] = b
        row[v] = {n = n, x = clamp(t.x / 45, -0.9, 0.9), a = (0.55 + 0.45 * clamp(t.r / 20, 0, 1)) / math.sqrt(total), b = {b[1], b[2], b[3], b[4], b[5], b[6]}}
      end
    end
    s.path[k] = row
  end
  -- its colour all in all: for the melodies that borrow its voice, and the hum under it
  local c, m, r = {0, 0, 0, 0, 0, 0}, 0, 0
  for _, row in ipairs(s.path) do for v = 1, shape.TOWERS do local q = row[v]; if q then m = m + 1; r = r + q.n; for i = 1, 6 do c[i] = c[i] + q.b[i] end end end end
  for i = 1, 6 do c[i] = m > 0 and c[i] / m or 0 end
  s.colour, s.middle = c, m > 0 and r / m or 7
  local w = 1
  for _, l in ipairs(S) do for _, t in ipairs(l.t) do w = math.max(w, t.r) end end
  s.ground = shape.settle(math.floor(shape.step(w) + 0.5))
  return s
end

-- ---------- from a word to a melody: always the same one ----------

local vowel = {A = true, E = true, I = true, O = true, U = true, Y = true}
function shape.melody(word)
  local up, h, notes = word:upper(), shape.check(word:upper()), {}
  local lilt, start = h % 3, h // 7 % 5
  for i = 1, math.min(#up, 32) do
    local c = up:sub(i, i)
    local b, n, len = up:byte(i), nil, 1
    if c:match("%u") then n = (b - 65) * 7 % 11; len = vowel[c] and 2 or 1
    elseif c:match("%d") then n = b - 48; len = (b + i) % 3 == 0 and 2 or 1
    elseif b >= 128 then n = b % 11 end                                                 -- (letters from other alphabets sing too)
    if n then
      if lilt == 1 and i % 3 == 0 then len = len + 1 elseif lilt == 2 and i % 4 == 2 then len = len + 0.5 end
      notes[#notes + 1] = {n = n + start, len = len, at = i}
    elseif #notes > 0 then notes[#notes].len = notes[#notes].len + 1 end               -- a space or a dash is a breath
  end
  if #notes > 0 then notes[#notes].len = notes[#notes].len + 3 end
  local colour = {}
  for i = 1, 6 do colour[i] = ((h >> (i * 4)) & 15) / 15 * 0.35 / i end
  return {word = word, notes = notes, beat = 0.42 + (h >> 12) % 100 / 100 * 0.24, colour = colour, middle = 11}
end

-- ---------- what was scanned ----------

-- "sculpture", number   "example", letter   "word", text
function shape.what(code)
  code = code:gsub("%c", ""):match("^%s*(.-)%s*$")
  if code == "" then return nil end
  local up = code:upper()
  local n = up:match("^FOSSIL[^%w]?(%d+)$")
  if n and #n < 7 and tonumber(n) > 0 then return "sculpture", math.floor(tonumber(n)) end
  local e = up:match("^FOSSIL[^%w]?([AB])$")
  if e then return "example", e end
  return "word", code
end

return shape
