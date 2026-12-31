-- name: Minefield
-- about: Clear the field. Numbers count the mines next to a square.
-- version: 1
-- api: 1
-- color: red
-- kind: games
-- author: adromero

local N, SIZE, MINES = 6, 56, 6
local X0, Y0 = 205 - N * SIZE // 2, 84
local TINT = { "blue", "green", "amber", "red", "red", "red", "red", "red" }
local mine, open, flag, state, flagging
local wins = tonumber(recall("wins", "0")) or 0

local function near(i, f)
  local c, r = i % N, i // N
  for dy = -1, 1 do
    for dx = -1, 1 do
      local x, y = c + dx, r + dy
      if (dx ~= 0 or dy ~= 0) and x >= 0 and y >= 0 and x < N and y < N then f(y * N + x) end
    end
  end
end

local function count(i)
  local n = 0
  near(i, function(j) if mine[j] then n = n + 1 end end)
  return n
end

local function new()
  mine, open, flag, state, flagging = {}, {}, {}, "new", false
end

local function lay(first)
  local safe = { [first] = true }
  near(first, function(j) safe[j] = true end)
  local left = MINES
  while left > 0 do
    local i = math.random(0, N * N - 1)
    if not mine[i] and not safe[i] then
      mine[i] = true
      left = left - 1
    end
  end
  state = "play"
end

local function dig(i)
  if open[i] or flag[i] then return end
  open[i] = true
  if count(i) == 0 then near(i, dig) end
end

new()

function draw()
  local flags = 0
  for _ in pairs(flag) do flags = flags + 1 end
  local say = state == "won" and "FIELD CLEAR" or state == "lost" and "BOOM" or MINES - flags .. " MINES"
  text(205, 42, 24, say, state == "won" and "green" or state == "lost" and "red" or "white")
  for i = 0, N * N - 1 do
    local x, y = X0 + i % N * SIZE, Y0 + i // N * SIZE
    if open[i] and not mine[i] then
      local n = count(i)
      if n > 0 then text(x + SIZE // 2, y + 14, 28, n, TINT[n]) end
    elseif mine[i] and (state == "lost" or state == "won") then
      box(x + 2, y + 2, SIZE - 4, SIZE - 4, state == "won" and "green" or "red")
      disc(x + SIZE // 2, y + SIZE // 2, 12, "black")
    else
      box(x + 2, y + 2, SIZE - 4, SIZE - 4, "dark")
      if flag[i] then
        line(x + 20, y + 14, x + 20, y + 44, 4, "white")
        box(x + 22, y + 14, 20, 14, "amber")
      end
    end
  end
  if state == "won" or state == "lost" then
    key(110, 426, 190, 50, "AGAIN", 1, "green")
  else
    key(110, 426, 190, 50, flagging and "FLAGGING" or "DIGGING", 2, flagging and "amber" or "blue")
  end
end

function press(id)
  if id == 1 then new() else flagging = not flagging end
end

function touch(x, y)
  local c, r = (x - X0) // SIZE, (y - Y0) // SIZE
  if state == "won" or state == "lost" or c < 0 or r < 0 or c >= N or r >= N then return end
  local i = r * N + c
  if open[i] then return end
  if flagging then
    flag[i] = not flag[i] or nil
    return
  end
  if flag[i] then return end
  if state == "new" then lay(i) end
  if mine[i] then
    state = "lost"
    buzz()
    return
  end
  dig(i)
  for j = 0, N * N - 1 do if not open[j] and not mine[j] then return end end
  state = "won"
  wins = wins + 1
  save("wins", wins)
  buzz()
end
