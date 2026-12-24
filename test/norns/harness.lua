-- runs the real fossil-voices script in plain Lua (5.3), with the norns' own lua files: NORNS=<monome/norns> texlua harness.lua
-- Each line that comes in is run; what the script does to the sound (ENG), the screen (SCR) and the network (OSC) is printed.
io.stdout:setvbuf("line")
math.pow = math.pow or function(a, b) return a ^ b end
local N, HERE = os.getenv("NORNS") .. "/lua/", os.getenv("SCRIPTS")
local DATA = os.getenv("DATA") or "/tmp/fossil-voices-data/"
package.path = N .. "?.lua;" .. N .. "lib/?.lua;" .. N .. "core/?.lua;" .. package.path
T = 0
local function out(s) io.write(s, "\n") end
local nothing = function() end
_norns = setmetatable({screen = {}, osc = {}}, {__index = function() return nothing end})
_norns.execute = function(c) os.execute(c) return "" end
norns = {version = {}, state = {data = DATA}, pmap = {data = {}}, none = nothing, blank = nothing}
_path = {data = DATA, dust = "/tmp/", code = HERE, keyboard_layout = "/dev/null"}
util = require "util"; tab = require "tabutil"
util.time = function() return T end
controlspec = require "core/controlspec"
hook = {}
params = require("core/paramset").new("x", "x")
local ARGS = {tower = "iifffffffff", fade = "if", note = "fffffffffff", level = "f", room = "f"}
engine = setmetatable({}, {__index = function(_, k) assert(ARGS[k], "no engine command " .. k) return function(...)
  local a = {...}
  assert(select("#", ...) == #ARGS[k], k .. " has " .. select("#", ...) .. " numbers")
  for i = 1, #a do assert(type(a[i]) == "number" and a[i] == a[i] and math.abs(a[i]) < 1e6, k .. " number " .. i .. ": " .. tostring(a[i])); a[i] = string.format("%.5f", a[i]) end
  out("ENG " .. string.format("%.4f", T) .. " " .. k .. " " .. table.concat(a, " ")) end end, __newindex = function(t, k, v) rawset(t, k, v) end})
osc = {send = function(to, path, args) local a = {}; for i, v in ipairs(args or {}) do a[i] = (type(v) == "number" and "f" or "s") .. v end; out("OSC " .. to[1] .. " " .. to[2] .. " " .. path .. " " .. table.concat(a, " ")) end}
hid = {devices = {}}
_menu = {mode = false}
local cap = false
local arity = {text = 1, text_center = 1, move = 2, rect = 4, level = 1, clear = 0, update = 0, fill = 0, ping = 0}
screen = setmetatable({}, {__index = function(_, k) assert(arity[k], "screen." .. k) return function(...)
  assert(select("#", ...) == arity[k], k); local a = {...}
  if k == "level" then assert(math.type(a[1]) == "integer" and a[1] >= 0 and a[1] <= 15, "level " .. tostring(a[1])) end
  if k == "rect" or k == "move" then for i = 1, #a do assert(type(a[i]) == "number" and a[i] == a[i] and math.abs(a[i]) < 1000, k .. " " .. tostring(a[i])) end end
  if cap then for i = 1, #a do a[i] = tostring(a[i]) end; out("SCR " .. k .. "\t" .. table.concat(a, "\t")) end end end})
package.loaded["lib/textentry_kbd"] = {}
keyboard = nil; require "core/keyboard"
local th = {}
clock = {run = function(f, ...) local c = coroutine.create(f); local ok, w = coroutine.resume(c, ...); assert(ok, w); if coroutine.status(c) ~= "dead" then th[c] = T + w end; return c end, sleep = function(s) coroutine.yield(s) end}
include = function(p) return dofile(HERE .. p .. ".lua") end
dofile(HERE .. "fossil-voices/fossil-voices.lua")
init()
function tick(t) T = t; local l = {}; for c, w in pairs(th) do if w <= T then l[#l + 1] = c end end
  for _, c in ipairs(l) do local ok, w = coroutine.resume(c); if not ok then error(debug.traceback(c, w)) end; if coroutine.status(c) == "dead" then th[c] = nil else th[c] = T + w end end end
function go(sec) local e = T + sec; while T < e do tick(T + 1 / 60) end end
-- a scanner: key by key, 4 ms each, with Shift for capitals. how: "enter", "none" or "slow"
local key_of = {}; for m = 0, 1 do for name, ch in pairs(keyboard.keymap.us[m == 0 and 0 or require("core/keymap/char_modifier").SHIFT]) do key_of[ch] = key_of[ch] or {name, m == 1} end end
local num = {}; for c, name in pairs(keyboard.codes) do num[name] = c end
function scan(text, how)
  local gap = how == "slow" and 0.03 or 0.004
  for ch in text:gmatch(".") do
    local k = assert(key_of[ch], ch)
    if k[2] then keyboard.process(1, num.LEFTSHIFT, 1) end
    keyboard.process(1, num[k[1]], 1); tick(T + gap); keyboard.process(1, num[k[1]], 0)
    if k[2] then keyboard.process(1, num.LEFTSHIFT, 0) end
  end
  if how ~= "none" then keyboard.process(1, num.ENTER, 1); keyboard.process(1, num.ENTER, 0) end
end
function shot(n) cap = true; out("SCR begin\t" .. n); redraw(); out("SCR end"); cap = false end
out("READY")
for l in io.lines() do local ok, e = pcall(assert(load(l))); if not ok then out("ERR " .. tostring(e)) end; out("."); io.flush() end
