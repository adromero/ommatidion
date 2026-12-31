-- name: Tip
-- about: Type the bill, pick a tip, split it between friends.
-- version: 1
-- api: 1
-- color: green
-- kind: money
-- author: adromero

local cents, people, page = 0, 1, 1
local rate = tonumber(recall("rate", "20")) or 20
local RATES = { 15, 18, 20, 25 }

local function money(c) return string.format("$%d.%02d", c // 100, c % 100) end

local function split(c) return (c + people - 1) // people end

function draw()
  if page == 1 then
    text(205, 40, 20, "THE BILL", "green")
    text(205, 70, 40, money(cents), "white")
    for i = 1, 12 do
      local n = i < 10 and i or i == 11 and 0 or nil
      local x, y = 40 + (i - 1) % 3 * 112, 124 + (i - 1) // 3 * 66
      if n then key(x, y, 106, 60, n, n, "dark") elseif i == 10 then key(x, y, 106, 60, "DEL", 10, "red") else key(x, y, 106, 60, "00", 11, "dark") end
    end
    key(110, 398, 190, 62, "NEXT", 12, cents > 0 and "green" or "dark")
    return
  end
  local tip = (cents * rate + 50) // 100
  text(205, 38, 22, "BILL " .. money(cents), "green")
  for i, r in ipairs(RATES) do key(20 + (i - 1) * 94, 78, 88, 62, r .. "%", 20 + i, r == rate and "amber" or "dark") end
  text(44, 164, 22, "TIP", "green", "left")
  text(366, 162, 26, money(tip), "white", "right")
  text(44, 206, 22, "TOTAL", "green", "left")
  text(366, 204, 26, money(cents + tip), "white", "right")
  key(36, 254, 70, 62, "-", 13, "blue")
  text(205, 272, 26, people == 1 and "JUST ME" or people .. " PEOPLE", "white")
  key(304, 254, 70, 62, "+", 14, "blue")
  text(205, 334, 44, money(split(cents + tip)), "amber")
  key(110, 404, 190, 58, "BACK", 15, "green")
end

function press(id)
  if id < 10 then
    if cents < 100000 then cents = cents * 10 + id end
  elseif id == 10 then
    cents = cents // 10
  elseif id == 11 then
    if cents < 10000 then cents = cents * 100 end
  elseif id == 12 then
    if cents > 0 then page = 2 end
  elseif id == 13 then
    people = math.max(1, people - 1)
  elseif id == 14 then
    people = math.min(20, people + 1)
  elseif id == 15 then
    page = 1
  elseif id > 20 then
    rate = RATES[id - 20]
    save("rate", rate)
  end
end
