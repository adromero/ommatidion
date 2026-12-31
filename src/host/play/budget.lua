local function spend(k, s) press(100 + k) for c in s:gmatch(".") do press(tonumber(c)) end press(13) end
spend(1, "1250") spend(1, "899") spend(3, "4000")
assert(spent[1] == 2149 and spent[3] == 4000 and total() == 6149 and #log == 3)
press(1) press(22) press(22)
assert(#log == 2 and total() == 2149)
press(12) press(2) for _, d in ipairs({ 3, 0, 0, 11 }) do press(d) end press(13)
assert(limit == 30000 and page == "main" and money(-5) == "-$0.05")
for i = 1, 60 do spend(i % 6 + 1, "999999") end
assert(#log == 40 and #recall("log", "") < 512 and total() == 2149 + 60 * 999999)
for _ = 1, 8 do press(3) press(31) press(31) end
assert(#past == 6 and total() == 0 and #log == 0)
spend(1, "4210") spend(2, "8000") spend(3, "3550") spend(4, "1999") spend(6, "725")
