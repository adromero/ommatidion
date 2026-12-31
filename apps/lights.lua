-- name: Lights out
-- about: Turn every light off. Each tap also flips its neighbors.
-- version: 1
-- api: 1
-- color: blue
-- kind: games
-- author: adromero

local N, SIZE = 4, 68
local X0, Y0 = 205 - N * SIZE // 2, 104
local on, moves = {}, 0
local best = tonumber(recall("best", "0")) or 0

local function flip(c, r)
  for _, d in ipairs({ { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) do
    local x, y = c + d[1], r + d[2]
    if x >= 0 and x < N and y >= 0 and y < N then on[y * N + x] = not on[y * N + x] end
  end
end

local function clear()
  for i = 0, N * N - 1 do if on[i] then return false end end
  return true
end

local function new()
  moves = 0
  repeat
    for i = 0, N * N - 1 do on[i] = false end
    for _ = 1, 7 do flip(math.random(0, N - 1), math.random(0, N - 1)) end
  until not clear()
end

new()

function draw()
  if clear() then
    text(205, 58, 30, "ALL OUT", "green")
  else
    text(205, 58, 24, moves .. " MOVES", "white")
  end
  for i = 0, N * N - 1 do
    box(X0 + i % N * SIZE + 3, Y0 + i // N * SIZE + 3, SIZE - 6, SIZE - 6, on[i] and "amber" or "dark")
  end
  key(110, 392, 190, 66, "NEW", 1, "blue")
  if best > 0 then text(205, 464, 20, "BEST " .. best, "white") end
end

function press() new() end

function touch(x, y)
  local c, r = (x - X0) // SIZE, (y - Y0) // SIZE
  if clear() or c < 0 or r < 0 or c >= N or r >= N then return end
  flip(c, r)
  moves = moves + 1
  if clear() then
    buzz()
    if best == 0 or moves < best then
      best = moves
      save("best", best)
    end
  end
end
