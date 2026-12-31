-- name: Tally
-- about: Counts anything. Remembers the number.
-- version: 1
-- api: 1
-- color: green
-- kind: tools
-- author: adromero

local n = tonumber(recall("n", "0")) or 0

function draw()
  text(205, 64, 24, "TALLY", "green")
  text(205, 118, n > 9999 and 60 or 90, n, "white")
  key(40, 250, 330, 96, "ADD ONE", 1, "green")
  key(60, 366, 138, 72, "LESS", 2, "blue")
  key(212, 366, 138, 72, "ZERO", 3, "red")
end

function press(id)
  if id == 1 then n = n + 1 elseif id == 2 then n = math.max(0, n - 1) else n = 0 end
  save("n", n)
end
