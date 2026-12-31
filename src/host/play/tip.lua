for _, d in ipairs({ 4, 8, 6, 0 }) do press(d) end
assert(cents == 4860)
press(12) press(23) press(14) press(14)
assert(page == 2 and rate == 20 and people == 3 and (cents * rate + 50) // 100 == 972 and split(5832) == 1944)
press(24)
assert((cents * rate + 50) // 100 == 1215 and split(6075) == 2025 and money(5) == "$0.05")
