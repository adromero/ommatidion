-- name: Lander
-- about: Set the ship down on the pad. Slow and level wins.
-- version: 1
-- api: 1
-- color: amber
-- kind: games
-- author: adromero

local FLOOR = 372
local best = tonumber(recall("best", "0")) or 0
local round, state, ground, pad = 1, "ready", {}, 0
local x, y, vx, vy, fuel, burn, side

local function set()
  ground = {}
  pad = math.random(2, 8)
  for i = 0, 10 do ground[i] = FLOOR - math.random(6, 70) end
  ground[pad] = FLOOR - 14
  ground[pad + 1] = FLOOR - 14
  x, y = math.random(90, 320), 96
  vx, vy = math.random() * 2 - 1, 0
  fuel, burn, side = math.max(40, 100 - round * 5), 0, 0
end

local function height(px)
  local i = math.max(0, math.min(9, math.floor(px / 41)))
  local t = (px - i * 41) / 41
  return ground[i] + (ground[i + 1] - ground[i]) * t
end

local function finish(won)
  state = won and "down" or "lost"
  every(0)
  buzz()
  if won and round > best then
    best = round
    save("best", best)
  end
end

set()

function draw()
  local slow = vy < 2.2
  if state == "ready" then
    text(205, 40, 24, "LANDING " .. round, "white")
  elseif state == "down" then
    text(205, 40, 26, "SAFE", "green")
  elseif state == "lost" then
    text(205, 40, 26, "SHIP LOST", "red")
  else
    text(100, 44, 20, "FUEL " .. fuel, fuel > 20 and "green" or "red", "left")
    text(316, 44, 20, slow and "OK" or "FAST", slow and "green" or "red", "right")
  end
  for i = 0, 9 do line(i * 41, ground[i], i * 41 + 41, ground[i + 1], i == pad and 7 or 3, i == pad and "green" or "amber") end
  local a, b = math.floor(x), math.floor(y)
  local c = state == "lost" and "red" or "white"
  line(a - 9, b - 10, a + 9, b - 10, 3, c)
  line(a - 9, b - 10, a - 11, b + 2, 3, c)
  line(a + 9, b - 10, a + 11, b + 2, 3, c)
  line(a - 11, b + 2, a + 11, b + 2, 3, c)
  line(a - 9, b + 2, a - 15, b + 12, 3, c)
  line(a + 9, b + 2, a + 15, b + 12, 3, c)
  if state == "fly" and burn > 0 then line(a, b + 5, a, b + 22, 5, "amber") end
  if state == "fly" and side ~= 0 then line(a - side * 14, b - 4, a - side * 24, b - 4, 4, "amber") end
  if state == "fly" then
    key(22, 390, 110, 64, "<", 1, "blue")
    key(138, 390, 134, 90, "BURN", 2, "amber")
    key(278, 390, 110, 64, ">", 3, "blue")
  else
    key(110, 396, 190, 60, state == "ready" and "START" or state == "down" and "NEXT" or "AGAIN", 4, "green")
    if best > 0 and state ~= "ready" then text(205, 84, 20, "BEST " .. best, "white") end
  end
end

function press(id)
  if id == 4 then
    if state == "ready" then
      state = "fly"
      every(70)
      return
    end
    round = state == "down" and round + 1 or 1
    set()
    state = "ready"
    return
  end
  if state ~= "fly" or fuel <= 0 then return end
  if id == 2 then
    burn = math.min(12, burn + 6)
    fuel = math.max(0, fuel - 4)
  else
    side = id == 1 and -1 or 1
    vx = vx + side * 0.7
    fuel = math.max(0, fuel - 1)
  end
end

function tick()
  if state ~= "fly" then return end
  vy = vy + 0.09 + round * 0.01
  if burn > 0 then
    burn = burn - 1
    vy = vy - 0.26
  else
    side = 0
  end
  x, y = x + vx, y + vy
  if x < 18 or x > 392 then
    x = math.max(18, math.min(392, x))
    vx = 0
  end
  if y < 82 then y, vy = 82, 0 end
  local low = math.min(height(x - 15), height(x), height(x + 15))
  if y + 13 >= low then
    y = low - 13
    finish(x - 13 >= pad * 41 and x + 13 <= pad * 41 + 41 and vy < 2.2 and math.abs(vx) < 1.3)
  end
end
