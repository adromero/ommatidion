-- name: Score
-- about: Keeps score for two. Tap a side to add a point.
-- version: 1
-- api: 1
-- color: amber
-- kind: games
-- author: adromero

local a = tonumber(recall("a", "0")) or 0
local b = tonumber(recall("b", "0")) or 0
local sure = false

local function keep()
  save("a", a)
  save("b", b)
end

function draw()
  text(205, 40, 22, a == b and "LEVEL" or "AHEAD BY " .. math.abs(a - b), "green")
  key(8, 84, 194, 220, "", 1, a > b and "amber" or "dark")
  key(208, 84, 194, 220, "", 2, b > a and "amber" or "dark")
  local big = math.max(a, b) > 99 and 60 or 90
  text(105, 194 - big // 2, big, a, a > b and "black" or "white")
  text(305, 194 - big // 2, big, b, b > a and "black" or "white")
  key(50, 316, 110, 62, "-1", 3, "blue")
  key(250, 316, 110, 62, "-1", 4, "blue")
  key(100, 396, 210, 64, sure and "SURE?" or "NEW GAME", 5, "red")
end

function press(id)
  if id == 5 then
    if sure then
      a, b = 0, 0
      keep()
    end
    sure = not sure
    return
  end
  sure = false
  if id == 1 then a = math.min(999, a + 1) end
  if id == 2 then b = math.min(999, b + 1) end
  if id == 3 then a = math.max(0, a - 1) end
  if id == 4 then b = math.max(0, b - 1) end
  keep()
end
