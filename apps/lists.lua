-- name: Lists
-- about: Shopping and to-do lists. Suggests words while you type.
-- version: 1
-- api: 1
-- color: green
-- kind: tools
-- author: adromero

local WORDS = {}
for w in ([[APPLES AVOCADOS BACON BAGELS BANANAS BATTERIES BEANS BEEF BEER BERRIES BLEACH BREAD BROCCOLI BUTTER CABBAGE CAKE
CARROTS CAT FOOD CELERY CEREAL CHEESE CHICKEN CHIPS CHOCOLATE COFFEE COOKIES CORN CRACKERS CREAM CUCUMBER DETERGENT DIAPERS DISH SOAP
DOG FOOD EGGS FISH FLOSS FLOUR FOIL FRUIT GARLIC GINGER GRAPES GROUND BEEF HAM HONEY ICE ICE CREAM JAM JUICE KETCHUP LEMONS LETTUCE
LIGHT BULBS LIMES MAYO MEAT MILK MUSHROOMS MUSTARD NAPKINS NUTS OATMEAL OIL ONIONS ORANGES PAPER TOWELS PASTA PEANUT BUTTER PEARS PEAS
PEPPER PEPPERS PICKLES PIZZA POTATOES RAZORS RICE SALAD SALMON SALSA SALT SAUSAGE SHAMPOO SHRIMP SNACKS SOAP SODA SOUP SOUR CREAM SPICES
SPINACH SPONGES STEAK SUGAR SUNSCREEN TEA TISSUES TOFU TOILET PAPER TOMATOES TOOTHPASTE TORTILLAS TRASH BAGS TUNA TURKEY VEGETABLES
VINEGAR WATER WINE YOGURT BOOK CALL CANCEL CHARGE CLEAN DEPOSIT DOCTOR DENTIST EMAIL FIX GAS HAIRCUT LAUNDRY MAIL MEDICINE MOW OIL CHANGE
PACK PAY PAY RENT PICK UP PRINT RENEW RETURN SCHEDULE SHIP TEXT VACUUM VET WASH CAR WORKOUT]]):gsub("\n", " "):gmatch("%S+") do WORDS[#WORDS + 1] = w end
local PAIRS = { CAT = "FOOD", DOG = "FOOD", DISH = "SOAP", GROUND = "BEEF", ICE = "CREAM", LIGHT = "BULBS", PAPER = "TOWELS", PEANUT = "BUTTER", SOUR = "CREAM",
  TOILET = "PAPER", TRASH = "BAGS", OIL = "CHANGE", PAY = "RENT", PICK = "UP", WASH = "CAR" }
local GROUPS = { "ABC", "DEF", "GHI", "JKL", "MNO", "PQRS", "TUV", "WXYZ", "1234567890" }
local MOST_LISTS, MOST_ITEMS, LONG = 8, 16, 18

local lists, page, cur, top, word, what, group, sure = {}, "home", 1, 1, "", "item", 0, false

local function store(i)
  local l = lists[i]
  if not l then save("l" .. i, "") return end
  local s = { l.name }
  for _, t in ipairs(l) do s[#s + 1] = (t.done and "1" or "0") .. t.text end
  save("l" .. i, table.concat(s, "|"))
end

local function store_all() for i = 1, MOST_LISTS do store(i) end end

for i = 1, MOST_LISTS do
  local l
  for part in recall("l" .. i, ""):gmatch("[^|]+") do
    if l then l[#l + 1] = { done = part:sub(1, 1) == "1", text = part:sub(2) } else l = { name = part } end
  end
  if l then lists[#lists + 1] = l end
end
if #lists == 0 and recall("used", "") == "" then
  lists = { { name = "SHOPPING" }, { name = "TO DO" } }
  save("used", 1)
  store_all()
end

local function go(to)
  page, sure, group = to, false, 0
  save("at", page == "type" and what .. cur .. word or page == "list" and "list" .. cur or "")
end

do
  local kind, n, rest = recall("at", ""):match("^(%l+)(%d)(.*)$")
  n = tonumber(n)
  if kind and (lists[n] or kind == "new") then
    cur = n
    if kind == "list" then page = "list" else page, what, word = "type", kind, rest end
  end
end

local function left(l)
  local n = 0
  for _, t in ipairs(l) do if not t.done then n = n + 1 end end
  return n
end

local function guess()
  local out, last = {}, word:match("(%S*)$")
  local before = word:sub(1, #word - #last)
  if last == "" then
    local pair = PAIRS[before:match("(%S+) $") or ""]
    if pair and #before + #pair <= LONG then out[1] = before .. pair end
    return out
  end
  if PAIRS[last] and #word + #PAIRS[last] < LONG then out[1] = word .. " " .. PAIRS[last] end
  for _, w in ipairs(WORDS) do
    if #out >= 2 then break end
    if w:sub(1, #last) == last and #w > #last and #before + #w <= LONG and out[1] ~= before .. w then out[#out + 1] = before .. w end
  end
  return out
end

local function row(y, h, t, side, id, color)
  key(14, y, 382, h, "", id, "dark")
  text(36, y + h // 2 - 12, #t > 12 and 20 or 26, t, color or "white", "left")
  if side then text(374, y + h // 2 - 9, 20, side, "green", "right") end
end

local function draw_home()
  text(205, 38, 26, "LISTS", "green")
  if #lists == 0 then text(205, 200, 24, "NO LISTS YET", "white") end
  for i = top, math.min(#lists, top + 3) do
    local n = left(lists[i])
    row(82 + (i - top) * 74, 68, lists[i].name, n == 0 and "DONE" or tostring(n), 100 + i)
  end
  if top > 1 then key(34, 392, 66, 60, "<", 1, "blue") end
  if #lists > top + 3 then key(310, 392, 66, 60, ">", 2, "blue") end
  if #lists < MOST_LISTS then key(108, 392, 194, 60, "NEW LIST", 3, "green") end
end

local function draw_list()
  local l = lists[cur]
  text(205, 32, #l.name > 10 and 20 or 24, "< " .. l.name, "green")
  if #l == 0 then text(205, 200, 24, "NOTHING HERE", "white") end
  for i = top, math.min(#l, top + 4) do
    local y, t = 70 + (i - top) * 63, l[i]
    key(14, y, 382, 58, "", 100 + i, "dark")
    box(34, y + 16, 26, 26, "green")
    if not t.done then box(38, y + 20, 18, 18, "dark") end
    local h = #t.text > 13 and 20 or 26
    text(76, y + 29 - h // 2, h, t.text, t.done and "green" or "white", "left")
  end
  if top > 1 then key(28, 392, 60, 60, "<", 1, "blue") end
  if #l < MOST_ITEMS then key(94, 392, 104, 60, "ADD", 3, "green") end
  key(204, 392, 112, 60, "MORE", 4, "amber")
  if #l > top + 4 then key(322, 392, 60, 60, ">", 2, "blue") end
end

local function draw_more()
  text(205, 38, 24, "CHANGE LIST", "amber")
  row(80, 58, "CLEAR FINISHED", nil, 11)
  row(142, 58, "UNCHECK ALL", nil, 12)
  row(204, 58, "SORT A TO Z", nil, 13)
  row(266, 58, "RENAME", nil, 14)
  row(328, 58, sure and "SURE? TAP AGAIN" or "DELETE LIST", nil, 15, "red")
  key(110, 398, 190, 58, "BACK", 16, "green")
end

local function draw_type()
  local shown = word:gsub(" ", "_")
  text(205, 38, #word > 11 and 20 or 28, shown == "" and (what == "item" and "NEW ITEM" or "LIST NAME") or shown, shown == "" and "green" or "white")
  for i, g in ipairs(guess()) do
    local x = i == 1 and 16 or 208
    key(x, 80, 186, 50, "", 40 + i, "dark")
    text(x + 93, 95, 20, #g > 10 and ".." .. g:sub(-9) or g, "amber")
  end
  if group == 0 then
    for i, g in ipairs(GROUPS) do key(16 + (i - 1) % 3 * 127, 138 + (i - 1) // 3 * 66, 123, 62, i == 9 and "123" or g, 50 + i, "dark") end
  else
    local g = GROUPS[group]
    local c = #g > 4 and 4 or 2
    local w, h = 378 // c, 198 // ((#g + c - 1) // c)
    for i = 1, #g do key(16 + (i - 1) % c * w, 138 + (i - 1) // c * h, w - 4, h - 4, g:sub(i, i), 60 + i, "dark") end
  end
  key(40, 340, 104, 54, "DEL", 71, "red")
  key(150, 340, 220, 54, "SPACE", 72, "dark")
  key(60, 402, 142, 58, "BACK", 73, "blue")
  key(208, 402, 142, 58, "SAVE", 74, word:find("%S") and "green" or "dark")
end

function draw()
  if page == "home" then draw_home() elseif page == "list" then draw_list() elseif page == "more" then draw_more() else draw_type() end
end

local function typing(kind, start)
  what, word = kind, start
  go("type")
end

local function finish()
  local t = word:match("^%s*(.-)%s*$")
  if t == "" then return end
  if what == "item" then
    table.insert(lists[cur], { done = false, text = t })
    top = math.max(1, #lists[cur] - 4)
  elseif what == "new" then
    lists[#lists + 1] = { name = t }
    cur, top = #lists, 1
  else
    lists[cur].name = t
  end
  store(cur)
  word = ""
  go("list")
end

local function press_type(id)
  if id == 71 then
    if group > 0 then group = 0 else word = word:sub(1, -2) end
  elseif id == 72 then
    if #word < LONG and word:find("%S$") then word = word .. " " end
  elseif id == 73 then
    if group > 0 then group = 0 else go(what == "new" and "home" or "list") end
    return
  elseif id == 74 then
    finish()
    return
  elseif id > 60 then
    if #word < LONG then word = word .. GROUPS[group]:sub(id - 60, id - 60) end
    group = 0
  elseif id > 50 then
    group = id - 50
    return
  else
    word = guess()[id - 40] or word
  end
  save("at", what .. cur .. word)
end

local function press_more(id)
  local l = lists[cur]
  if id == 15 then
    if not sure then sure = true return end
    table.remove(lists, cur)
    store_all()
    top, cur = 1, 1
    go("home")
    return
  end
  if id == 14 then typing("name", l.name) return end
  if id == 11 then for i = #l, 1, -1 do if l[i].done then table.remove(l, i) end end end
  if id == 12 then for _, t in ipairs(l) do t.done = false end end
  if id == 13 then table.sort(l, function(a, b) return a.text < b.text end) end
  store(cur)
  top = 1
  go("list")
end

function press(id)
  if page == "type" then press_type(id) return end
  if page == "more" then press_more(id) return end
  local step = page == "home" and 4 or 5
  if id == 1 then top = math.max(1, top - step) return end
  if id == 2 then top = top + step return end
  if page == "home" then
    if id == 3 then typing("new", "") return end
    cur, top = id - 100, 1
    go("list")
    return
  end
  if id == 3 then typing("item", "") elseif id == 4 then go("more") else
    local t = lists[cur][id - 100]
    t.done = not t.done
    store(cur)
  end
end

function touch(x, y)
  if page == "list" and y < 66 then
    top = 1
    go("home")
  end
end
