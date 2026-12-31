local function at(i) return X0 + i % N * SIZE + 20, Y0 + i // N * SIZE + 20 end
for game = 1, 40 do
  new()
  local first = math.random(0, N * N - 1)
  touch(at(first))
  assert(state ~= "lost" and not mine[first] and open[first])
  local n = 0
  for _ in pairs(mine) do n = n + 1 end
  assert(n == MINES)
  for i = 0, N * N - 1 do if not mine[i] and state == "play" then touch(at(i)) end end
  assert(state == "won" and wins == game)
end
new()
touch(at(14))
press(2)
for i = 0, N * N - 1 do if mine[i] and i % 2 == 0 then touch(at(i)) end end
press(2)
assert(state == "play" or state == "won")
