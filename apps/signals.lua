-- name: Signals
-- about: Watch the lamps, then repeat them. One more each round.
-- version: 1
-- api: 1
-- color: green
-- kind: games
-- author: adromero

local LAMP = { { 8, 84, "green" }, { 208, 84, "red" }, { 8, 256, "amber" }, { 208, 256, "blue" } }
local best = tonumber(recall("best", "0")) or 0
local list, at, lit, count, mode = {}, 0, 0, 0, "idle"

local function show()
  mode, at, count, lit = "show", 0, 0, 0
  every(120)
end

local function more()
  list[#list + 1] = math.random(1, 4)
  show()
end

function draw()
  local say = mode == "idle" and "SIGNALS" or mode == "show" and "WATCH" or mode == "play" and "REPEAT" or "WRONG"
  text(205, 42, 24, say, mode == "over" and "red" or "white")
  for i, l in ipairs(LAMP) do
    box(l[1], l[2], 194, 166, lit == i and l[3] or "dark")
    if lit ~= i then
      line(l[1] + 40, l[2] + 83, l[1] + 154, l[2] + 83, 5, l[3])
      line(l[1] + 97, l[2] + 26, l[1] + 97, l[2] + 140, 5, l[3])
    end
  end
  if mode == "idle" or mode == "over" then
    key(110, 430, 190, 50, "START", 1, "green")
    if best > 0 then
      box(135, 232, 140, 42, "black")
      text(205, 242, 22, "BEST " .. best, "amber")
    end
  else
    text(205, 440, 30, #list, "white")
  end
end

function press()
  list = {}
  more()
end

function tick()
  count = count + 1
  if mode == "show" then
    if count < 5 then return end
    local slot = #list > 8 and 4 or 5
    local n = count - 5
    at = n // slot + 1
    if at > #list then
      mode, at, lit = "play", 1, 0
      every(0)
    else
      lit = n % slot < slot - 2 and list[at] or 0
    end
  elseif mode == "play" then
    lit = 0
    every(0)
  elseif mode == "next" then
    lit = 0
    if count > 3 then more() end
  end
end

function touch(x, y)
  if mode ~= "play" or y < 84 or y > 422 then return end
  local i = (x < 205 and 1 or 2) + (y < 253 and 0 or 2)
  lit, count = i, 0
  if list[at] ~= i then
    mode = "over"
    every(0)
    buzz()
    if #list - 1 > best then
      best = #list - 1
      save("best", best)
    end
    return
  end
  at = at + 1
  if at > #list then mode = "next" end
  every(250)
end
