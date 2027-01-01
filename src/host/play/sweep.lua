press(1)
local n = 0
while score < 30 do
  n = n + 1
  assert(n < 5000 and state == "play", "lost at " .. score)
  tick()
  if math.abs(gap()) <= 7 then touch(200, 200) end
end
assert(lives == 3)
for _ = 1, 1000 do tick() end
assert(state == "over" and best == 30)
press(1)
for _ = 1, 30 do tick() end
