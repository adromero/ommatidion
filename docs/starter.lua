-- name: Starter
-- about: Counts taps. Copy it to begin your own app.
-- version: 1
-- api: 1
-- color: green
-- kind: tools
-- author: your-github-name

local n = tonumber(recall("n", "0")) or 0

function draw()
  text(205, 60, 30, "STARTER", "green")
  text(205, 190, 90, n, "white")
  key(0, 384, 205, 74, "RESET", 2, "red")
  key(205, 384, 205, 74, "ADD", 1, "green")
end

function press(id)
  n = id == 1 and n < 999 and n + 1 or 0
  save("n", n)
end
