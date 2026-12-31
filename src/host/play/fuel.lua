local function put(o, g, c, part)
  press(1)
  now[1] = 0
  for d in o:gmatch(".") do press(tonumber(d)) end press(13)
  for d in g:gmatch(".") do press(tonumber(d)) end press(13)
  for d in c:gmatch(".") do press(tonumber(d)) end press(13)
  if part then press(20) end
  press(13)
end
put("10000", "10000", "3500")
assert(#fills == 1 and #trips() == 0 and page == "main")
put("10300", "10000", "3400")
assert(#trips() == 1 and mpg(trips()[1]) == 30)
put("10450", "5000", "1700", true)
assert(#trips() == 1)
put("10600", "7000", "2400")
assert(#trips() == 2 and mpg(trips()[2]) == 25 and trips()[2][3] == 4100)
press(1)
assert(now[1] == 10)
for _ = 1, 3 do press(1) end
assert(now[1] == 10111 and wrong() == "LAST TIME: 10600")
press(13)
assert(step == 1)
press(12)
press(2) press(2)
assert(#fills == 3)
for i = 1, 40 do put(tostring(110000 + i * 310), tostring(10000 + i * 97 % 2500), "3999") end
assert(#fills == 24 and #recall("fills", "") < 512)
