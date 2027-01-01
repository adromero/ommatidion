-- name: Bench
-- about: Ohms law, resistor bands, dBm, antennas and subnets.
-- version: 2
-- api: 1
-- color: blue
-- kind: tools
-- author: adromero

local TOOLS = { "OHMS LAW", "RESISTOR", "DBM", "ANTENNA", "SUBNET" }
local BANDS = { [0] = "BLACK", "BROWN", "RED", "ORANGE", "YELLOW", "GREEN", "BLUE", "VIOLET", "GRAY", "WHITE", "GOLD", "SILVER" }
local TINT = { [0] = "white", "amber", "red", "amber", "amber", "green", "blue", "blue", "white", "white", "amber", "white" }
local CLOSE = { [1] = "1%", [2] = "2%", [5] = "0.5%", [6] = "0.25%", [7] = "0.1%", [10] = "5%", [11] = "10%" }
local NEXT = { [1] = 2, [2] = 5, [5] = 6, [6] = 7, [7] = 10, [10] = 11, [11] = 1 }
local PRESET = { "906.875", "910.525", "433", "2450" }
local page = tonumber(recall("page", "0")) or 0
if page < 0 or page > #TOOLS then page = 0 end

local ohm = { "", "", "", "" }
local order = { 1, 3 }
local pick = 1
local band = { 1, 0, 2, 10 }
local dbm = tonumber(recall("dbm", "20")) or 20
local mhz = recall("mhz", "906.875")
local ip, bits, part, fresh = { 192, 168, 1, 10 }, 24, 4, true
do
  local a, b, c, d, n = recall("ip", ""):match("^(%d+)%.(%d+)%.(%d+)%.(%d+)/(%d+)$")
  if a then ip, bits = { tonumber(a), tonumber(b), tonumber(c), tonumber(d) }, tonumber(n) end
  local s = {}
  for n in recall("band", ""):gmatch("%d+") do s[#s + 1] = tonumber(n) end
  if #s == 4 then band = s end
end

local function short(v)
  if v >= 1e7 then return (string.format("%.1e", v):upper()) end
  local s = string.format(v >= 1000 and "%.0f" or v >= 100 and "%.1f" or v >= 1 and "%.2f" or "%.4f", v)
  if s:find(".", 1, true) then s = s:gsub("0+$", "") s = s:gsub("%.$", "") end
  return s
end

local function ohms(v)
  if v >= 1e9 then return short(v / 1e9) .. " G" end
  if v >= 1e6 then return short(v / 1e6) .. " MEG" end
  if v >= 1000 then return short(v / 1000) .. " K" end
  return short(v) .. " OHM"
end

local function solve()
  local a, b = math.min(order[1], order[2]), math.max(order[1], order[2])
  local x, y = tonumber(ohm[a]) or 0, tonumber(ohm[b]) or 0
  if x <= 0 or y <= 0 then return nil end
  local v, i, r, p
  if a == 1 and b == 2 then v, i = x, y / 1000 elseif a == 1 and b == 3 then v, i = x, x / y elseif a == 1 then v, i = x, y / x elseif a == 2 and b == 3 then i = x / 1000 v = i * y elseif a == 2 then i = x / 1000 v = y / i else i = (y / x) ^ 0.5 v = i * x end
  r, p = v / i, v * i
  return { v, i * 1000, r, p }
end

local function pad(y, h, dot, last)
  for i = 1, 12 do
    local x, ky = 24 + (i - 1) % 4 * 92, y + (i - 1) // 4 * h
    local t = ({ "1", "2", "3", "DEL", "4", "5", "6", "0", "7", "8", "9", dot })[i]
    if t then key(x, ky, 87, h - 5, t, t == "DEL" and 10 or t == "." and 11 or t == last and 12 or tonumber(t), t == "DEL" and "red" or t == last and "amber" or "dark") end
  end
end

local function draw_ohm()
  local s = solve()
  for i, n in ipairs({ "VOLTS", "MA", "OHMS", "WATTS" }) do
    local x, y = i % 2 == 1 and 14 or 208, 72 + (i - 1) // 2 * 76
    local own = order[1] == i or order[2] == i
    key(x, y, 188, 71, "", 20 + i, "dark")
    if pick == i then box(x, y, 6, 71, "amber") end
    text(x + 18, y + 8, 20, n, own and "amber" or "green", "left")
    local t = own and (ohm[i] == "" and "?" or ohm[i]) or s and (i == 3 and ohms(s[3]) or short(s[i])) or "-"
    text(x + 174, y + 36, #t > 8 and 20 or 26, t, own and "white" or "amber", "right")
  end
  pad(230, 56, ".")
end

local function draw_bands()
  local n = (band[1] * 10 + band[2]) * 10 ^ (band[3] == 10 and -1 or band[3] == 11 and -2 or band[3])
  text(205, 80, 44, ohms(n), "white")
  text(205, 134, 22, "WITHIN " .. (CLOSE[band[4]] or "20%"), "green")
  for i = 1, 4 do
    local y = 170 + (i - 1) * 58
    key(24, y, 62, 53, "-", 20 + i, "blue")
    key(324, y, 62, 53, "+", 30 + i, "blue")
    text(205, y + 14, 26, BANDS[band[i]], TINT[band[i]])
  end
end

local function draw_dbm()
  local mw = 10 ^ (dbm / 10)
  text(205, 84, 60, dbm, "white")
  text(205, 156, 22, "DBM", "green")
  text(205, 200, 36, mw >= 1000 and short(mw / 1000) .. " WATTS" or mw >= 0.001 and short(mw * 1000) .. " UW" or string.format("%.3g UW", mw * 1000), "amber")
  if mw >= 0.1 and mw < 1000 then text(205, 248, 22, short(mw) .. " MILLIWATTS", "white") else text(205, 248, 22, "1 WATT IS 30 DBM", "white") end
  text(205, 282, 22, short((mw / 1000 * 50) ^ 0.5) .. " V INTO 50 OHM", "white")
  for i, d in ipairs({ -10, -1, 1, 10 }) do key(24 + (i - 1) * 92, 324, 87, 70, (d > 0 and "+" or "") .. d, 20 + i, "blue") end
end

local function brief(v) return string.format(v >= 1000 and "%.0f" or v >= 100 and "%.1f" or "%.2f", v) end

local function draw_antenna()
  local f = tonumber(mhz) or 0
  text(205, 70, 34, (mhz == "" and "0" or mhz) .. " MHZ", "white")
  if f > 0 then
    local cm = 29979.246 / f
    for i, r in ipairs({ { "WAVE", 1 }, { "1/2", 0.475 }, { "1/4", 0.2375 } }) do
      local y = 114 + (i - 1) * 32
      text(40, y, 22, r[1], "green", "left")
      text(370, y, 22, brief(cm * r[2] / 2.54) .. " IN  " .. brief(cm * r[2]) .. " CM", "amber", "right")
    end
  end
  pad(216, 50, ".")
  for i, p in ipairs(PRESET) do
    key(24 + (i - 1) * 92, 366, 87, 46, "", 20 + i, "blue")
    text(67 + (i - 1) * 92, 380, 20, p:match("^%d+"), "black")
  end
end

local function mask(i) return 256 - (1 << (8 - math.max(0, math.min(8, bits - (i - 1) * 8)))) end

local function net()
  local low, high = {}, {}
  for i = 1, 4 do
    low[i] = ip[i] & mask(i)
    high[i] = low[i] | (255 - mask(i))
  end
  return low, high
end

local function hosts()
  if bits == 32 then return "1 HOST" end
  if bits == 31 then return "2 HOSTS" end
  local n = 2.0 ^ (32 - bits) - 2
  return string.format(n >= 1e6 and "%.1f MILLION" or "%.0f HOSTS", n >= 1e6 and n / 1e6 or n)
end

local function draw_subnet()
  for i = 1, 4 do
    key(14 + (i - 1) * 74, 66, 70, 48, "", 20 + i, part == i and "amber" or "dark")
    text(49 + (i - 1) * 74, 79, 22, ip[i], part == i and "black" or "white")
  end
  key(310, 66, 86, 48, "", 25, part == 5 and "amber" or "dark")
  text(353, 79, 22, "/" .. bits, part == 5 and "black" or "white")
  local low, high = net()
  local m = {}
  for i = 1, 4 do m[i] = mask(i) end
  local function at(y, n, v, c)
    text(34, y, 20, n, "green", "left")
    text(376, y, 20, v, c or "white", "right")
  end
  at(124, "NETWORK", table.concat(low, "."))
  at(150, "LAST", table.concat(high, "."))
  at(176, "MASK", table.concat(m, "."))
  at(202, "ROOM FOR", hosts(), "amber")
  pad(230, 56, nil)
end

function draw()
  if page == 0 then
    text(205, 36, 26, "BENCH", "blue")
    for i, t in ipairs(TOOLS) do key(40, 76 + (i - 1) * 72, 330, 66, t, 100 + i, i % 2 == 1 and "blue" or "green") end
    return
  end
  text(205, 32, 22, TOOLS[page], "blue")
  if page == 1 then draw_ohm() elseif page == 2 then draw_bands() elseif page == 3 then draw_dbm() elseif page == 4 then draw_antenna() else draw_subnet() end
  key(120, 418, 170, 48, "TOOLS", 99, "green")
end

local function type_on(s, id)
  if id == 10 then return s:sub(1, -2) end
  if id == 11 then return s:find(".", 1, true) and s or (s == "" and "0" or s) .. "." end
  if #s >= 7 then return s end
  return s == "0" and tostring(id) or s .. id
end

local function press_ohm(id)
  if id > 20 then
    pick = id - 20
    local other = order[2] == pick and order[1] or order[2]
    if order[1] ~= pick and order[2] ~= pick then ohm[pick] = "" end
    order = { other, pick }
    return
  end
  ohm[pick] = type_on(ohm[pick], id)
end

local function press_band(id)
  local i = id % 10
  local up = id > 30
  if i == 4 then
    if up then band[4] = NEXT[band[4]] or 10 else for a, b in pairs(NEXT) do if b == band[4] then band[4] = a break end end end
  else
    local n = i == 3 and 12 or 10
    band[i] = (band[i] + (up and 1 or n - 1)) % n
  end
  save("band", table.concat(band, " "))
end

local function press_subnet(id)
  if id > 20 then
    part, fresh = id - 20, true
    return
  end
  local now = part == 5 and bits or ip[part]
  if id == 10 then now = now // 10 else now = fresh and id or now * 10 + id end
  fresh = false
  if part == 5 then
    if now > 32 then now = id end
    bits = now
  else
    if now > 255 then now = id end
    ip[part] = now
  end
  save("ip", table.concat(ip, ".") .. "/" .. bits)
end

function press(id)
  if id >= 99 then
    page = id - 99
    if id > 99 then page = id - 100 end
    save("page", page)
    return
  end
  if page == 1 then press_ohm(id) end
  if page == 2 then press_band(id) end
  if page == 3 then
    dbm = math.max(-120, math.min(60, dbm + ({ -10, -1, 1, 10 })[id - 20]))
    save("dbm", dbm)
  end
  if page == 4 then
    if id > 20 then mhz = PRESET[id - 20] else mhz = type_on(mhz, id) end
    save("mhz", mhz)
  end
  if page == 5 then press_subnet(id) end
end
