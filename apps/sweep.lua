-- name: Sweep
-- about: Tap as the beam crosses the contact. It keeps getting faster.
-- version: 1
-- api: 1
-- color: green
-- kind: games
-- author: adromero

local X, Y, R = 205, 236, 146
local best = tonumber(recall("best", "0")) or 0
local beam, spot, far, speed, score, lives, state, flash = 0, 90, 100, 4, 0, 3, "ready", 0

local function gap() return (beam - spot + 180) % 360 - 180 end

local function place()
  spot = (beam + math.random(110, 300)) % 360
  far = math.random(60, R - 16)
end

local function at(angle, r)
  local a = math.rad(angle)
  return math.floor(X + math.sin(a) * r), math.floor(Y - math.cos(a) * r)
end

local function miss()
  lives = lives - 1
  flash = 6
  if lives > 0 then
    place()
    return
  end
  state = "over"
  every(0)
  buzz()
  if score > best then
    best = score
    save("best", best)
  end
end

function draw()
  text(205, 40, 26, state == "ready" and "SWEEP" or state == "over" and "CONTACT LOST" or score, flash > 0 and "red" or "white")
  for i = 1, 3 do ring(X, Y, R * i // 3, 2, 1, flash > 0 and "red" or "dim") end
  line(X - R, Y, X + R, Y, 2, "dark")
  line(X, Y - R, X, Y + R, 2, "dark")
  if state == "play" then
    for i = 3, 0, -1 do
      local a, b = at(beam - i * 7, R)
      line(X, Y, a, b, i == 0 and 5 or 3, i == 0 and "green" or i == 1 and "dim" or "dark")
    end
    local a, b = at(spot, far)
    disc(a, b, 11, "amber")
    for i = 1, lives do disc(205 + (i - 2) * 34, 424, 9, "green") end
    text(205, 446, 20, "TAP ANYWHERE", "white")
  else
    if state == "over" then
      box(120, 196, 170, 82, "black")
      text(205, 204, 28, score .. (score == 1 and " HIT" or " HITS"), "amber")
      text(205, 246, 20, "BEST " .. best, "white")
    end
    key(110, 402, 190, 60, state == "ready" and "START" or "AGAIN", 1, "green")
  end
end

function press()
  beam, speed, score, lives, state, flash = 0, 4, 0, 3, "play", 0
  place()
  every(50)
end

function touch()
  if state ~= "play" then return end
  if math.abs(gap()) <= 9 + speed then
    score = score + 1
    speed = math.min(13, speed + 0.35)
    place()
  else
    miss()
  end
end

function tick()
  if state ~= "play" then return end
  if flash > 0 then flash = flash - 1 end
  local was = gap()
  beam = (beam + speed) % 360
  local now = gap()
  local edge = 9 + speed
  if was <= edge and now > edge and now < 90 then miss() end
end
