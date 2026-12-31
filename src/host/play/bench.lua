local function near(a, b) return math.abs(a - b) <= math.abs(b) * 1e-3 end
local function put(i, s) press(20 + i) ohm[i] = "" for c in s:gmatch(".") do press(c == "." and 11 or tonumber(c)) end end
press(101)
put(1, "5") put(3, "220")
local s = solve()
assert(near(s[2], 22.727) and near(s[4], 0.11364))
put(2, "20") put(1, "3.3")
assert(near(solve()[3], 165))
put(2, "100") put(3, "47")
assert(near(solve()[1], 4.7) and near(solve()[4], 0.47))
put(3, "50") put(4, "2")
assert(near(solve()[1], 10))
put(1, "12") put(4, "60")
assert(near(solve()[2], 5000) and near(solve()[3], 2.4))
put(2, "500") put(4, "6")
assert(near(solve()[1], 12))
assert(ohms(4700) == "4.7 K" and ohms(1e6) == "1 MEG" and ohms(220) == "220 OHM" and short(100) == "100")
press(99) press(102)
band = { 4, 7, 2, 10 }
for _ = 1, 9 do press(34) end
for _ = 1, 9 do press(24) end
assert(band[4] == 10)
press(99) press(103)
dbm = 30
press(22)
assert(dbm == 29)
press(99) press(104) press(21)
assert(mhz == "906.875" and near(29979.246 / 906.875 * 0.2375, 7.851))
press(99) press(105)
local function sub(a, n, low, high, room)
  ip, bits = a, n
  local l, h = net()
  assert(table.concat(l, ".") == low and table.concat(h, ".") == high and hosts() == room, table.concat(l, ".") .. " " .. table.concat(h, ".") .. " " .. hosts())
end
sub({ 192, 168, 1, 10 }, 24, "192.168.1.0", "192.168.1.255", "254 HOSTS")
sub({ 10, 20, 30, 40 }, 13, "10.16.0.0", "10.23.255.255", "524286 HOSTS")
sub({ 172, 16, 5, 200 }, 27, "172.16.5.192", "172.16.5.223", "30 HOSTS")
sub({ 8, 8, 8, 8 }, 32, "8.8.8.8", "8.8.8.8", "1 HOST")
sub({ 200, 1, 2, 3 }, 0, "0.0.0.0", "255.255.255.255", "4295.0 MILLION")
ip, bits = { 192, 168, 1, 10 }, 24
press(24) press(2) press(5) press(5)
assert(ip[4] == 255)
press(25) press(2) press(6)
assert(bits == 26)
