-- name: Fuel log
-- about: Log each fill-up to see real MPG and cost per mile.
-- version: 2
-- api: 1
-- color: blue
-- kind: travel
-- author: adromero

local ASK = { { "ODOMETER", "MILES" }, { "GALLONS", "AS ON THE PUMP" }, { "YOU PAID", "TOTAL" } }
local MOST = 24
local fills, page, step, now, full, sure = {}, "main", 1, { 0, 0, 0 }, true, false

for o, g, c, f in recall("fills", ""):gmatch("(%d+),(%d+),(%d+),(%d)") do fills[#fills + 1] = { tonumber(o), tonumber(g), tonumber(c), f == "1" } end
do
  local s, a, b, c = recall("draft", ""):match("^(%d),(%d+),(%d+),(%d+)$")
  if s then page, step, now = "type", math.max(1, math.min(4, tonumber(s))), { tonumber(a), tonumber(b), tonumber(c) } end
end

local function store()
  local s = {}
  for i, f in ipairs(fills) do s[i] = f[1] .. "," .. f[2] .. "," .. f[3] .. "," .. (f[4] and 1 or 0) end
  save("fills", table.concat(s, " "))
end

local function draft() save("draft", page == "type" and step .. "," .. table.concat(now, ",") or "") end

local function trips()
  local out, start, gal, cents = {}, nil, 0, 0
  for _, f in ipairs(fills) do
    if start then
      gal, cents = gal + f[2], cents + f[3]
      if f[4] then
        if gal > 0 then out[#out + 1] = { f[1] - start, gal, cents } end
        start, gal, cents = f[1], 0, 0
      end
    elseif f[4] then
      start = f[1]
    end
  end
  return out
end

local function mpg(t) return math.min(9999.9, t[1] * 1000 / t[2]) end

local function show(i, v)
  if i == 1 then return tostring(v) end
  if i == 2 then return string.format("%d.%03d", v // 1000, v % 1000) end
  return string.format("$%d.%02d", v // 100, v % 100)
end

local function draw_main()
  local t = trips()
  local miles, gal, cents = 0, 0, 0
  for _, v in ipairs(t) do miles, gal, cents = miles + v[1], gal + v[2], cents + v[3] end
  text(205, 34, 22, "FUEL LOG", "blue")
  if #t == 0 then
    text(205, 130, 24, #fills == 0 and "NO FILL-UPS YET" or "ONE MORE TO GO", "white")
    text(205, 186, 20, "FILL THE TANK, LOG IT,", "green")
    text(205, 216, 20, "THEN DO IT AGAIN NEXT TIME.", "green")
  else
    text(205, 66, 60, string.format("%.1f", mpg({ miles, gal })), "white")
    text(205, 136, 20, "MPG AVERAGE", "green")
    text(40, 170, 22, "LAST TANK", "green", "left")
    text(370, 170, 22, string.format("%.1f MPG", mpg(t[#t])), "white", "right")
    text(40, 202, 22, "A MILE", "green", "left")
    text(370, 202, 22, string.format("%.1f CENTS", math.min(9999.9, cents / math.max(1, miles))), "white", "right")
    text(40, 234, 22, "A GALLON", "green", "left")
    text(370, 234, 22, string.format("$%.3f", math.min(9999, fills[#fills][3] * 10 / math.max(1, fills[#fills][2]))), "white", "right")
    local first, high = math.max(1, #t - 9), 1
    for i = first, #t do high = math.max(high, mpg(t[i])) end
    for i = first, #t do
      local h = math.max(3, math.floor(96 * mpg(t[i]) / high))
      box(38 + (i - first) * 34, 370 - h, 28, h, i == #t and "amber" or "blue")
    end
  end
  key(60, 386, 170, 62, "ADD FILL", 1, "green")
  key(236, 386, 114, 62, sure and "SURE?" or "UNDO", 2, #fills > 0 and "red" or "dark")
end

local function wrong()
  local last = fills[#fills]
  if last and now[1] <= last[1] then return "LAST TIME: " .. last[1] end
  return now[1] == 0 and "TYPE THE MILES" or nil
end

local function draw_type()
  if step == 4 then
    text(205, 40, 24, "CHECK IT", "blue")
    for i, a in ipairs(ASK) do
      text(40, 60 + i * 46, 22, a[1], "green", "left")
      text(370, 60 + i * 46, 24, show(i, now[i]), "white", "right")
    end
    key(50, 262, 310, 62, full and "TANK IS FULL" or "NOT FILLED UP", 20, full and "green" or "amber")
    text(205, 338, 20, full and "TAP IF YOU ADDED ONLY SOME" or "COUNTS AT NEXT FULL TANK", "white")
    key(60, 384, 142, 64, "BACK", 12, "blue")
    key(208, 384, 142, 64, "SAVE", 13, "green")
    return
  end
  local bad = step == 1 and wrong()
  text(205, 32, 22, ASK[step][1], "blue")
  text(205, 60, 38, show(step, now[step]), "white")
  text(205, 104, 20, bad or ASK[step][2], bad and "red" or "green")
  for i = 1, 12 do
    local x, y = 40 + (i - 1) % 3 * 112, 134 + (i - 1) // 3 * 62
    if i == 10 then key(x, y, 106, 57, "DEL", 10, "red") elseif i == 11 then key(x, y, 106, 57, "0", 0, "dark") elseif i < 10 then key(x, y, 106, 57, i, i, "dark") end
  end
  key(60, 390, 142, 62, "BACK", 12, "blue")
  key(208, 390, 142, 62, "NEXT", 13, not bad and now[step] > 0 and "green" or "dark")
end

function draw() if page == "main" then draw_main() else draw_type() end end

local function next_step()
  if step == 4 then
    fills[#fills + 1] = { now[1], now[2], now[3], full }
    if #fills > MOST then table.remove(fills, 1) end
    store()
    page = "main"
  elseif now[step] > 0 and not (step == 1 and wrong()) then
    step = step + 1
  end
end

function press(id)
  if page == "main" then
    if id == 1 then
      page, step, now, full, sure = "type", 1, { fills[#fills] and fills[#fills][1] // 1000 or 0, 0, 0 }, true, false
      draft()
    elseif #fills > 0 then
      if sure then
        table.remove(fills)
        store()
      end
      sure = not sure
    end
    return
  end
  if id == 20 then full = not full return end
  if id == 12 then
    if step == 1 then page = "main" else step = step - 1 end
  elseif id == 13 then
    next_step()
  elseif id == 10 then
    now[step] = now[step] // 10
  elseif now[step] < 100000 then
    now[step] = now[step] * 10 + id
  end
  draft()
end
