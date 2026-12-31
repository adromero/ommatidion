local function calc(s, want)
  expr = {}
  for t in s:gmatch("%S+") do expr[#expr + 1] = t end
  local f = parse(expr)
  local got = f and show(f(0)) or "BAD"
  if got ~= want then error(s .. " = " .. got .. " not " .. want) end
end
calc("2 + 3 * 4", "14")
calc("( 2 + 3 ) * 4", "20")
calc("- 3 ^2", "-9")
calc("2 ^ 3 ^2", "512")
calc("2 ^ - 1", "0.5")
calc("1 2 . 5 / 5", "2.5")
calc("8 / 2 / 2", "2")
calc("1 0 - 4 - 3", "3")
calc("2 pi", "6.28319")
calc("2 ( 3 + 1 ) ( 2 )", "16")
calc("sqrt ( 1 6 ) + abs ( - 3 )", "7")
calc("ln ( e ) + log ( 1 0 0 0", "4")
calc("sin ( 0 ) + cos ( 0 )", "1")
calc("1 / 0", "TOO BIG")
calc("sqrt ( - 1 )", "NOT A NUMBER")
calc("2 +", "BAD")
calc("2 )", "BAD")
calc("( )", "BAD")
calc("1 . . 2", "BAD")
calc("9 ^ 9 * 9 ^ 9", "1.50095E17")
deg = true
calc("sin ( 3 0 )", "0.5")
calc("atan ( 1 )", "45")
deg = false
expr = {}
press(1) press(63)
assert(ans == 7)
press(14) press(12)
assert(show(parse(expr)(0)) == "9")
press(5)
press(18) press(61) press(44) press(61) press(15) press(6)
assert(words() == "x^2-4")
press(62)
local z = zeros(parse(expr))
assert(page == "plot" and #z == 2 and math.abs(z[1] + 2) < 1e-3 and math.abs(z[2] - 2) < 1e-3)
for _, t in ipairs({ "(", "-", "sin", "^", "2", "x", ".", "ans" }) do
  expr = {}
  for i = 1, 60 do expr[i] = t end
  local g = parse(expr)
  if g then g(1) end
end
expr = {}
for i = 1, 29 do expr[i] = "(" end
expr[30] = "x"
assert(parse(expr)(4) == 4)
expr = { "tan", "(", "x", ")" }
half = 1.6
assert(#zeros(parse(expr)) >= 1)
expr = { "1", "/", "x" }
half = 10
draw()
expr = { "x", "sin", "(", "x", ")", "/", "2", "+", "1" }
half = 10
