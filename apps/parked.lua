-- name: Parked
-- about: Remembers the level, row and spot where you parked.
-- version: 1
-- api: 1
-- color: blue
-- kind: travel
-- author: adromero

local level = tonumber(recall("level", "1")) or 1
local row = tonumber(recall("row", "0")) or 0
local spot = tonumber(recall("spot", "0")) or 0
local at = recall("at", "")

local function letter() return row == 0 and "-" or string.char(64 + row) end

function draw()
  text(205, 38, 24, "PARKED", "blue")
  text(205, 76, 20, at == "" and "SET WHERE YOU ARE" or "SET AT " .. at, "white")
  text(205, 112, 20, "LEVEL", "green")
  key(30, 112, 90, 76, "-", 1, "blue")
  text(205, 142, 44, level < 1 and "B" .. 1 - level or level, "white")
  key(290, 112, 90, 76, "+", 2, "blue")
  text(205, 206, 20, "ROW", "green")
  key(30, 206, 90, 76, "-", 3, "blue")
  text(205, 236, 44, letter(), "white")
  key(290, 206, 90, 76, "+", 4, "blue")
  text(205, 298, 20, "SPOT: TAP A NUMBER", "green")
  key(62, 328, 90, 80, spot // 100, 5, "dark")
  key(160, 328, 90, 80, spot // 10 % 10, 6, "dark")
  key(258, 328, 90, 80, spot % 10, 7, "dark")
  key(130, 420, 150, 48, "CLEAR", 8, "red")
end

local function turn(unit)
  local d = spot // unit % 10
  spot = spot - d * unit + (d + 1) % 10 * unit
end

function press(id)
  if id == 1 then level = math.max(-8, level - 1) end
  if id == 2 then level = math.min(40, level + 1) end
  if id == 3 then row = (row - 1) % 27 end
  if id == 4 then row = (row + 1) % 27 end
  if id == 5 then turn(100) end
  if id == 6 then turn(10) end
  if id == 7 then turn(1) end
  if id == 8 then
    level, row, spot, at = 1, 0, 0, ""
  else
    local h, m = clock()
    at = string.format("%d:%02d", h, m)
  end
  save("level", level)
  save("row", row)
  save("spot", spot)
  save("at", at)
end
