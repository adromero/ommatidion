assert(#lists == 2 and lists[1].name == "SHOPPING")
press(101)
local function spell(s)
  for c in s:gmatch(".") do
    if c == " " then press(72) else
      for g, letters in ipairs(GROUPS) do
        local i = letters:find(c, 1, true)
        if i then press(50 + g) press(60 + i) end
      end
    end
  end
end
press(3) spell("MI")
assert(guess()[1] == "MILK")
press(41) press(74)
assert(page == "list" and lists[1][1].text == "MILK")
press(3) spell("PEANUT")
assert(guess()[1] == "PEANUT BUTTER")
press(41) press(74)
press(3) spell("AAA X9 LONG NAME THAT GOES ON") press(74)
assert(#lists[1][3].text == LONG or #lists[1][3].text == LONG - 1)
for i = 1, 20 do if #lists[1] < MOST_ITEMS then press(3) spell("ZQ" .. i) press(74) end end
assert(#lists[1] == 16 and #recall("l1", "") < 400)
press(101) press(102)
assert(recall("l1", ""):find("1MILK", 1, true))
press(4) press(11)
assert(#lists[1] == 14 and page == "list")
press(4) press(13)
assert(lists[1][1].text < lists[1][2].text)
touch(205, 40)
press(3) spell("TRIP") press(74)
assert(#lists == 3 and cur == 3)
press(4) press(15) assert(#lists == 3) press(15)
assert(#lists == 2 and page == "home" and recall("l3", "?") == "")
for n = 1, 6 do press(3) spell("LIST" .. n) press(74) for i = 1, 16 do press(3) spell("ABCDEFGHIJKLMNOPQR") press(74) end touch(1, 1) end
assert(#lists == 8)
cur, top = 1, 1
lists[1][2].done = true
page = "list"
