assert(side(45) == "JUST THE BAR" and side(135) == "SIDE 45" and side(225) == "SIDE 2x45" and side(190) == "SIDE 45 25 2.5" and side(40) == "BAR IS 45")
assert(most(100, 1) == 100 and most(135, 8) == 171 and most(200, 10) == 267)
press(102)
press(14) press(14) press(14) press(13) press(13) press(13)
assert(list[2].w == 135)
press(17) press(17) press(16) press(17)
assert(#list[2].today == 3 and list[2].best == most(135, 9) and pack(list[2].today) == "135x8 135x8 135x9")
press(18)
assert(#list[2].today == 2)
for _ = 1, 20 do press(17) end
assert(#list[2].today == 15 and #recall("e2", "") < 200)
press(19) press(3) press(3)
assert(#list[2].today == 0 and #list[2].last == 15)
for i = 1, 12 do press(100 + i) for _ = 1, 15 do press(17) end press(19) end
press(3) press(3)
for i = 1, 12 do press(100 + i) for _ = 1, 15 do press(17) end press(19) end
press(102)
for _ = 1, 12 do press(18) end
press(14) press(12)
