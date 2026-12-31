local won = 0
for game = 1, 40 do
  round = (game - 1) % 6 + 1
  set()
  state = "ready"
  press(4)
  local n = 0
  while state == "fly" do
    n = n + 1
    assert(n < 2000)
    if n % 3 == 0 then
      local off = pad * 41 + 20 - x - vx * 12
      local floor = ground[pad]
      if math.abs(off) > 8 and side == 0 and math.abs(vx) < 3.4 then press(off > 0 and 3 or 1) elseif vy > (floor - y > 90 and 1.9 or 1.1) and burn < 4 then press(2) end
    end
    tick()
    if side ~= 0 and burn == 0 then side = 0 end
  end
  if state == "down" then won = won + 1 end
end
assert(won > 15, "only " .. won .. " of 40 landings")
round = 1
set()
state = "ready"
press(4)
for _ = 1, 26 do tick() end
press(2)
