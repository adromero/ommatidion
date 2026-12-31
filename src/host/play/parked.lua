for _ = 1, 3 do press(1) end
assert(level == -2)
press(3)
assert(letter() == "Z")
press(4) press(4) press(4)
assert(letter() == "B")
for _ = 1, 12 do press(7) end
press(6) press(5)
assert(spot == 112 and at == "14:27")
