-- name: Gym log
-- about: Logs sets, times your rest, and works out the plates.
-- version: 1
-- api: 1
-- color: red
-- kind: fitness
-- author: adromero

local NAMES = { "SQUAT", "BENCH PRESS", "DEADLIFT", "SHOULDER PRESS", "BARBELL ROW", "PULL UP", "CURL", "LEG PRESS", "LUNGE", "DIP", "LAT PULLDOWN", "LEG CURL" }
local BAR = { [1] = true, [2] = true, [3] = true, [4] = true, [5] = true }
local PLATES = { 45, 35, 25, 10, 5, 2.5 }
local list, page, cur, top, sure = {}, "home", 1, 1, false
local rest = tonumber(recall("rest", "-1")) or -1

local function sets(s)
  local out = {}
  for w, r in (s or ""):gmatch("(%d+)x(%d+)") do out[#out + 1] = { tonumber(w), tonumber(r) } end
  return out
end

local function pack(s)
  local out = {}
  for i, v in ipairs(s) do out[i] = v[1] .. "x" .. v[2] end
  return table.concat(out, " ")
end

for i = 1, #NAMES do
  local w, r, best, today, last = recall("e" .. i, ""):match("^(%d+),(%d+),(%d+),([^,]*),([^,]*)$")
  list[i] = { w = tonumber(w) or (BAR[i] and 45 or i == 6 and 0 or i == 10 and 0 or 20), r = tonumber(r) or 8, best = tonumber(best) or 0, today = sets(today), last = sets(last) }
end

local function store(i)
  local e = list[i]
  save("e" .. i, table.concat({ e.w, e.r, e.best, pack(e.today), pack(e.last) }, ","))
end

local function seconds()
  local h, m, s = clock()
  return h * 3600 + m * 60 + s
end

local function most(w, r) return r == 1 and w or math.floor(w * (1 + r / 30) + 0.5) end

local function side(w)
  local each, out = (w - 45) / 2, {}
  if each < 0 then return "BAR IS 45" end
  for _, p in ipairs(PLATES) do
    local n = math.floor(each / p + 0.001)
    if n > 0 then
      out[#out + 1] = (n > 1 and n .. "x" or "") .. (p == 2.5 and "2.5" or math.floor(p))
      each = each - n * p
    end
  end
  return #out == 0 and "JUST THE BAR" or "SIDE " .. table.concat(out, " ")
end

local function tail(s, n)
  local out = {}
  for i = math.max(1, #s - n + 1), #s do out[#out + 1] = s[i][1] .. "x" .. s[i][2] end
  return table.concat(out, " ")
end

local function open(i)
  cur, page = i, "set"
  save("at", i)
  every(rest >= 0 and 1000 or 0)
end

do
  local at = tonumber(recall("at", "0")) or 0
  if list[at] then open(at) end
end

local function draw_home()
  local n, lbs = 0, 0
  for _, e in ipairs(list) do for _, s in ipairs(e.today) do n, lbs = n + 1, lbs + s[1] * s[2] end end
  text(205, 34, 24, "GYM LOG", "red")
  text(205, 64, 20, n == 0 and "NO SETS YET" or n .. " SETS  " .. lbs .. " LB", "white")
  for i = top, math.min(#NAMES, top + 3) do
    local y, e = 92 + (i - top) * 72, list[i]
    key(14, y, 382, 66, "", 100 + i, "dark")
    text(34, y + 22, 22, NAMES[i], "white", "left")
    if #e.today > 0 then text(376, y + 22, 22, #e.today, "green", "right") end
  end
  if top > 1 then key(34, 392, 66, 60, "<", 1, "blue") end
  if top + 3 < #NAMES then key(310, 392, 66, 60, ">", 2, "blue") end
  key(108, 392, 194, 60, sure and "SURE?" or "FINISH", 3, n > 0 and "green" or "dark")
end

local function draw_set()
  local e = list[cur]
  text(205, 32, 24, NAMES[cur], "red")
  text(205, 64, 20, #e.last > 0 and "LAST " .. tail(e.last, 3) or "FIRST TIME", "green")
  key(14, 94, 62, 62, "", 11, "blue")
  key(80, 94, 62, 62, "-5", 12, "blue")
  key(268, 94, 62, 62, "+5", 13, "blue")
  key(334, 94, 62, 62, "", 14, "blue")
  text(45, 115, 20, "-25", "black")
  text(365, 115, 20, "+25", "black")
  text(205, 104, 40, e.w, "white")
  text(205, 164, 20, BAR[cur] and side(e.w) or e.w == 0 and "BODY WEIGHT" or "POUNDS", "amber")
  key(80, 192, 62, 62, "-", 15, "blue")
  key(268, 192, 62, 62, "+", 16, "blue")
  text(205, 204, 38, e.r, "white")
  text(205, 262, 20, #e.today > 0 and "TODAY " .. #e.today .. ":  " .. tail(e.today, 2) or "NO SETS TODAY", "green")
  local gone = rest >= 0 and (seconds() - rest) % 86400 or -1
  if gone >= 0 and gone < 3600 then text(30, 294, 26, string.format("REST %d:%02d", gone // 60, gone % 60), "amber", "left") end
  if e.best > 0 then text(380, 296, 22, "MAX " .. e.best, "white", "right") end
  key(50, 334, 310, 64, "SET DONE", 17, "green")
  key(60, 404, 142, 56, "UNDO", 18, #e.today > 0 and "red" or "dark")
  key(208, 404, 142, 56, "BACK", 19, "blue")
end

function draw() if page == "home" then draw_home() else draw_set() end end

function tick() end

local function finish()
  if not sure then sure = true return end
  sure = false
  for i, e in ipairs(list) do
    if #e.today > 0 then
      e.last, e.today = e.today, {}
      store(i)
    end
  end
  rest = -1
  save("rest", rest)
end

function press(id)
  if page == "home" then
    if id == 3 then finish() return end
    sure = false
    if id == 1 then top = math.max(1, top - 4) elseif id == 2 then top = top + 4 else open(id - 100) end
    return
  end
  local e = list[cur]
  if id == 11 then e.w = math.max(0, e.w - 25) end
  if id == 12 then e.w = math.max(0, e.w - 5) end
  if id == 13 then e.w = math.min(995, e.w + 5) end
  if id == 14 then e.w = math.min(995, e.w + 25) end
  if id == 15 then e.r = math.max(1, e.r - 1) end
  if id == 16 then e.r = math.min(99, e.r + 1) end
  if id == 17 then
    if #e.today == 15 then table.remove(e.today, 1) end
    e.today[#e.today + 1] = { e.w, e.r }
    e.best = math.max(e.best, most(e.w, e.r))
    rest = seconds()
    save("rest", rest)
    every(1000)
  end
  if id == 18 then table.remove(e.today) end
  if id == 19 then
    page = "home"
    save("at", 0)
    every(0)
    return
  end
  store(cur)
end
