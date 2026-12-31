local MID = { { 100, 160 }, { 300, 160 }, { 100, 340 }, { 300, 340 } }
press(1)
for round = 1, 12 do
  local seen, last, guard = {}, 0, 0
  while mode == "show" do
    tick()
    if lit ~= 0 and last == 0 then seen[#seen + 1] = lit end
    last = lit
    guard = guard + 1
    assert(guard < 200)
  end
  assert(#seen == round and mode == "play", "showed " .. #seen .. " in round " .. round)
  for i, n in ipairs(seen) do
    touch(MID[n][1], MID[n][2])
    assert(mode ~= "over")
    if i < #seen then tick() end
  end
  for _ = 1, 4 do tick() end
end
while mode == "show" do tick() end
local wrong = MID[list[1] % 4 + 1]
touch(wrong[1], wrong[2])
assert(mode == "over" and best == 12 and recall("best") == "12")
press(1)
for _ = 1, 6 do tick() end
