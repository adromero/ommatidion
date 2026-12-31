local function try(p, b, s, neg, want)
  pick, back, typed, minus = p, b, s, neg
  if answer() ~= want then error(p .. " " .. s .. " gave " .. answer() .. " not " .. want) end
end
try(2, false, "212", false, "100")
try(2, false, "40", true, "-40")
try(2, true, "37", false, "98.6")
try(2, false, "32", false, "0")
try(1, false, "26.2", false, "42.16")
try(1, true, "10", false, "6.21")
try(3, false, "150", false, "68.04")
try(5, true, "20", false, "5.28")
try(6, false, "99999", false, "253997")
try(7, true, "100", false, "328.08")
try(1, false, "100", false, "160.93")
pick, back, typed, minus = 1, false, "", false
for _, k in ipairs({ 0, 5, 10, 10, 5 }) do press(k) end
assert(typed == "5.5")
press(11) press(11)
assert(typed == "5")
press(13)
assert(not minus)
press(2)
