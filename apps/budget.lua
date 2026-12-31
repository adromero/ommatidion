-- name: Budget
-- about: Tap a category, type what you spent, see what is left.
-- version: 1
-- api: 1
-- color: amber
-- kind: money
-- author: adromero

local KINDS = { "FOOD", "HOME", "CAR", "FUN", "SHOPPING", "OTHER" }
local MOST_LOG = 40
local limit = tonumber(recall("limit", "50000")) or 50000
local spent, log, past = { 0, 0, 0, 0, 0, 0 }, {}, {}
local page, kind, typed, top, sure = "main", 1, 0, 1, false

do
  local i = 0
  for n in recall("spent", ""):gmatch("%d+") do
    i = i + 1
    if i <= 6 then spent[i] = tonumber(n) end
  end
  for k, n in recall("log", ""):gmatch("(%d):(%d+)") do log[#log + 1] = { tonumber(k), tonumber(n) } end
  for n in recall("past", ""):gmatch("%d+") do past[#past + 1] = tonumber(n) end
end

local function total()
  local n = 0
  for _, v in ipairs(spent) do n = n + v end
  return n
end

local function money(c)
  local a = math.abs(c)
  return string.format("%s$%d.%02d", c < 0 and "-" or "", a // 100, a % 100)
end

local function round(c) return "$" .. (c + 50) // 100 end

local function store()
  local s = {}
  for i, e in ipairs(log) do s[i] = e[1] .. ":" .. e[2] end
  save("spent", table.concat(spent, " "))
  save("log", table.concat(s, " "))
end

local function draw_main()
  local all = total()
  local rest = limit - all
  text(205, 32, 20, rest < 0 and "OVER THE LIMIT" or "LEFT TO SPEND", rest < 0 and "red" or "green")
  text(205, 60, 44, money(rest), rest < 0 and "red" or "white")
  box(40, 116, 330, 14, "dark")
  local part = limit > 0 and math.min(1, all / limit) or 1
  box(40, 116, math.floor(330 * part), 14, part >= 1 and "red" or part > 0.8 and "amber" or "green")
  text(205, 138, 20, round(all) .. " OF " .. round(limit), "white")
  for i, k in ipairs(KINDS) do
    local x, y = i % 2 == 1 and 14 or 208, 168 + (i - 1) // 2 * 70
    key(x, y, 188, 65, "", 100 + i, "dark")
    text(x + 14, y + 8, 20, k, "amber", "left")
    text(x + 174, y + 34, 22, round(spent[i]), "white", "right")
  end
  key(38, 386, 108, 60, "LOG", 1, "blue")
  key(151, 386, 108, 60, "LIMIT", 2, "green")
  key(264, 386, 108, 60, "PAST", 3, "blue")
end

local function draw_type()
  text(205, 36, 22, page == "limit" and "NEW LIMIT" or KINDS[kind], "amber")
  text(205, 68, 40, money(typed), "white")
  for i = 1, 12 do
    local x, y = 40 + (i - 1) % 3 * 112, 122 + (i - 1) // 3 * 66
    if i == 10 then key(x, y, 106, 60, "DEL", 10, "red") elseif i == 11 then key(x, y, 106, 60, "0", 0, "dark") elseif i == 12 then key(x, y, 106, 60, "00", 11, "dark") else key(x, y, 106, 60, i, i, "dark") end
  end
  key(60, 396, 142, 60, "BACK", 12, "blue")
  key(208, 396, 142, 60, page == "limit" and "SET" or "ADD", 13, typed > 0 and "green" or "dark")
end

local function draw_log()
  text(205, 36, 24, "LAST SPENT", "blue")
  if #log == 0 then text(205, 200, 24, "NOTHING YET", "white") end
  for r = 0, 4 do
    local e = log[#log - (top - 1) - r]
    if e then
      local y = 76 + r * 61
      box(14, y, 382, 56, "dark")
      text(34, y + 18, 22, KINDS[e[1]], "amber", "left")
      text(376, y + 18, 22, money(e[2]), "white", "right")
    end
  end
  if top > 1 then key(28, 390, 60, 60, "<", 21, "blue") end
  key(94, 390, 108, 60, "BACK", 12, "green")
  key(208, 390, 108, 60, sure and "SURE" or "UNDO", 22, #log > 0 and "red" or "dark")
  if #log > top + 4 then key(322, 390, 60, 60, ">", 23, "blue") end
end

local function draw_past()
  text(205, 36, 24, "PAST PERIODS", "blue")
  local high = limit
  for _, n in ipairs(past) do high = math.max(high, n) end
  if #past == 0 then text(205, 170, 24, "NONE YET", "white") end
  for i, n in ipairs(past) do
    local x, h = 22 + (i - 1) * 62, math.floor(170 * n / math.max(1, high))
    box(x, 276 - h, 54, h, n > limit and "red" or "green")
    text(x + 27, 286, 20, n >= 100000 and string.format("%.1fK", n / 100000) or (n + 50) // 100, "white")
  end
  text(205, 322, 20, "START ANEW ON PAYDAY", "white")
  key(50, 350, 310, 56, sure and "SURE?" or "NEW PERIOD", 31, "red")
  key(130, 414, 150, 50, "BACK", 12, "green")
end

function draw()
  if page == "main" then draw_main() elseif page == "log" then draw_log() elseif page == "past" then draw_past() else draw_type() end
end

local function add()
  if typed == 0 then return end
  if page == "limit" then
    limit = typed
    save("limit", limit)
  else
    spent[kind] = spent[kind] + typed
    log[#log + 1] = { kind, typed }
    if #log > MOST_LOG then table.remove(log, 1) end
    store()
  end
  page = "main"
end

function press(id)
  if page == "main" then
    typed, top, sure = 0, 1, false
    if id == 1 then page = "log" elseif id == 2 then page = "limit" elseif id == 3 then page = "past" else page, kind = "add", id - 100 end
  elseif id == 12 then
    page = "main"
  elseif page == "log" then
    if id == 21 then top = math.max(1, top - 5) elseif id == 23 then top = top + 5 elseif #log > 0 then
      if sure then
        local e = table.remove(log)
        spent[e[1]] = math.max(0, spent[e[1]] - e[2])
        top = 1
        store()
      end
      sure = not sure
      return
    end
    sure = false
  elseif page == "past" then
    if not sure then sure = true return end
    past[#past + 1] = total()
    if #past > 6 then table.remove(past, 1) end
    spent, log = { 0, 0, 0, 0, 0, 0 }, {}
    save("past", table.concat(past, " "))
    store()
    page = "main"
  elseif id < 10 then
    if typed < 100000 then typed = typed * 10 + id end
  elseif id == 10 then
    typed = typed // 10
  elseif id == 11 then
    if typed < 10000 then typed = typed * 100 end
  else
    add()
  end
end
