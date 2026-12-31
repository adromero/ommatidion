-- name: Dice
-- about: Rolls one to three dice.
-- version: 1
-- api: 1
-- color: amber
-- kind: games
-- author: adromero

local PIPS = { { 5 }, { 1, 9 }, { 1, 5, 9 }, { 1, 3, 7, 9 }, { 1, 3, 5, 7, 9 }, { 1, 3, 4, 6, 7, 9 } }
local count = tonumber(recall("count", "2")) or 2
local dice, left = {}, 0

local function roll()
  for i = 1, count do dice[i] = math.random(6) end
end

roll()

function draw()
  local size, gap, sum = 100, 16, 0
  local x = 205 - (count * size + (count - 1) * gap) // 2
  for i = 1, count do
    sum = sum + dice[i]
    box(x, 126, size, size, left > 0 and "dim" or "white")
    for _, p in ipairs(PIPS[dice[i]]) do
      disc(x + 22 + (p - 1) % 3 * 28, 148 + (p - 1) // 3 * 28, 9, "black")
    end
    x = x + size + gap
  end
  text(205, 60, 30, left > 0 and "ROLLING" or "TOTAL " .. sum, "amber")
  key(40, 254, 330, 96, "ROLL", 1, "amber")
  key(100, 370, 210, 70, count == 1 and "1 DIE" or count .. " DICE", 2, "blue")
end

function press(id)
  if id == 1 then
    left = 6
    every(80)
  elseif left == 0 then
    count = count % 3 + 1
    save("count", count)
    roll()
  end
end

function tick()
  roll()
  left = left - 1
  if left <= 0 then
    left = 0
    every(0)
    buzz()
  end
end
