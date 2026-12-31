-- name: Convert
-- about: Miles, pounds, gallons, inches, feet and temperature.
-- version: 2
-- api: 1
-- color: amber
-- kind: tools
-- author: adromero

local PAIRS = {
  { "MILES", "KM", 1.609344 }, { "F", "C", 0 }, { "POUNDS", "KG", 0.45359237 },
  { "OUNCES", "GRAMS", 28.349523 }, { "GALLONS", "LITERS", 3.7854118 }, { "INCHES", "CM", 2.54 }, { "FEET", "METERS", 0.3048 },
}
local pick = math.max(1, math.min(#PAIRS, tonumber(recall("pick", "1")) or 1))
local back = recall("back", "0") == "1"
local typed, minus = "", false

local function answer()
  local v, p = tonumber(typed) or 0, PAIRS[pick]
  if minus then v = -v end
  if p[3] == 0 then
    if back then v = v * 9 / 5 + 32 else v = (v - 32) * 5 / 9 end
  elseif back then
    v = v / p[3]
  else
    v = v * p[3]
  end
  local s = string.format(math.abs(v) < 1000 and "%.2f" or "%.0f", v)
  if s:find(".", 1, true) then s = s:gsub("0+$", ""):gsub("%.$", "") end
  return s == "-0" and "0" or s
end

function draw()
  local p = PAIRS[pick]
  local from, to = back and p[2] or p[1], back and p[1] or p[2]
  key(84, 28, 242, 48, "", 20, "amber")
  text(205, 41, 22, p[1] .. " / " .. p[2], "black")
  text(44, 94, 26, (minus and "-" or "") .. (typed == "" and "0" or typed), "white", "left")
  text(366, 96, 22, from, "green", "right")
  text(44, 134, 32, answer(), "amber", "left")
  text(366, 138, 22, to, "green", "right")
  for i = 0, 9 do
    local k = i == 0 and 10 or i - 1
    key(20 + k % 3 * 94, 184 + k // 3 * 60, 88, 54, i, i, "dark")
  end
  key(20, 364, 88, 54, ".", 10, "dark")
  key(208, 364, 88, 54, "DEL", 11, "red")
  key(302, 184, 88, 114, "<>", 12, "blue")
  key(302, 304, 88, 114, "+/-", 13, p[3] == 0 and "blue" or "dark")
  key(130, 426, 150, 46, "CLEAR", 14, "red")
end

function press(id)
  if id < 10 then
    if #typed < (typed:find(".", 1, true) and 6 or 5) then typed = typed == "0" and tostring(id) or typed .. id end
  elseif id == 10 then
    if #typed < 5 and not typed:find(".", 1, true) then typed = (typed == "" and "0" or typed) .. "." end
  elseif id == 11 then
    typed = typed:sub(1, -2)
  elseif id == 12 then
    back = not back
    save("back", back and 1 or 0)
  elseif id == 13 then
    minus = PAIRS[pick][3] == 0 and not minus
  elseif id == 14 then
    typed, minus = "", false
  else
    pick = pick % #PAIRS + 1
    minus = false
    save("pick", pick)
  end
end
