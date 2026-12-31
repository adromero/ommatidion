-- name: Grapher
-- about: Scientific calculator. Use X to plot a curve and find zeros.
-- version: 1
-- api: 1
-- color: green
-- kind: tools
-- author: adromero

local MAIN = { "7", "8", "9", "DEL", "AC", "4", "5", "6", "*", "/", "1", "2", "3", "+", "-", "0", ".", "x", "(", ")" }
local MORE = { "sin", "cos", "tan", "DEL", "AC", "ln", "log", "sqrt", "abs", "^", "pi", "e", "ans", "^2", "DEG", "asin", "acos", "atan", "(", ")" }
local FUNCS = { sin = 1, cos = 1, tan = 1, asin = 1, acos = 1, atan = 1, ln = 1, log = 1, sqrt = 1, abs = 1 }
local LEFT, WIDE, TOP, TALL, STEPS = 20, 370, 86, 256, 74
local expr, fn, page, mid, half, trace = {}, false, "keys", 0, 10, nil
local ans = tonumber(recall("ans", "0")) or 0
local deg = recall("deg", "0") == "1"
for t in recall("expr", ""):gmatch("%S+") do expr[#expr + 1] = t end

local function show(v)
  if v ~= v then return "NOT A NUMBER" end
  if v == math.huge or v == -math.huge then return "TOO BIG" end
  if math.abs(v) < 1e-6 then return "0" end
  return (string.format("%.6g", v):gsub("e%+?(%-?)0*(%d+)", "E%1%2"))
end

local function parse(list)
  local tok, i = {}, 1
  for _, t in ipairs(list) do
    if t:match("^[%d.]$") and #tok > 0 and tok[#tok]:match("^[%d.]+$") then tok[#tok] = tok[#tok] .. t elseif t == "^2" then tok[#tok + 1] = "^" tok[#tok + 1] = "2" else tok[#tok + 1] = t end
  end
  local sum
  local function atom()
    local t = tok[i]
    if not t then return nil end
    i = i + 1
    if t:match("^[%d.]") then
      local v = tonumber(t)
      return v and function() return v end
    end
    if t == "x" then return function(x) return x end end
    if t == "pi" then return function() return math.pi end end
    if t == "e" then return function() return 2.7182818 end end
    if t == "ans" then local v = ans return function() return v end end
    if t == "(" then
      local f = sum()
      if tok[i] == ")" then i = i + 1 elseif tok[i] then return nil end
      return f
    end
    if FUNCS[t] then
      local f = atom()
      if not f then return nil end
      local k = deg and math.pi / 180 or 1
      if t == "sin" then return function(x) return math.sin(f(x) * k) end end
      if t == "cos" then return function(x) return math.cos(f(x) * k) end end
      if t == "tan" then return function(x) return math.tan(f(x) * k) end end
      if t == "asin" then return function(x) return math.asin(f(x)) / k end end
      if t == "acos" then return function(x) return math.acos(f(x)) / k end end
      if t == "atan" then return function(x) return math.atan(f(x)) / k end end
      if t == "ln" then return function(x) return math.log(f(x)) end end
      if t == "log" then return function(x) return math.log(f(x)) / math.log(10) end end
      if t == "sqrt" then return function(x) return f(x) ^ 0.5 end end
      return function(x) return math.abs(f(x)) end
    end
    return nil
  end
  local function power()
    local minus = 0
    while tok[i] == "-" do
      minus = minus + 1
      i = i + 1
    end
    local a = atom()
    if not a then return nil end
    if tok[i] == "^" then
      i = i + 1
      local b, base = power(), a
      if not b then return nil end
      a = function(x) return base(x) ^ b(x) end
    end
    if minus % 2 == 0 then return a end
    return function(x) return -a(x) end
  end
  local function product()
    local a = power()
    while a and tok[i] and tok[i] ~= "+" and tok[i] ~= "-" and tok[i] ~= ")" do
      local op = tok[i]
      if op == "*" or op == "/" then i = i + 1 end
      local b, l = power(), a
      if not b then return nil end
      if op == "/" then a = function(x) return l(x) / b(x) end else a = function(x) return l(x) * b(x) end end
    end
    return a
  end
  sum = function()
    local a = product()
    while a and (tok[i] == "+" or tok[i] == "-") do
      local op = tok[i]
      i = i + 1
      local b, l = product(), a
      if not b then return nil end
      if op == "+" then a = function(x) return l(x) + b(x) end else a = function(x) return l(x) - b(x) end end
    end
    return a
  end
  local f = sum()
  return i > #tok and f or nil
end

local function has_x() for _, t in ipairs(expr) do if t == "x" then return true end end return false end

local function words()
  local s = table.concat(expr)
  return s
end

local function draw_keys()
  local s, f = words(), #expr > 0 and parse(expr)
  local h = #s > 14 and 20 or 28
  if #s > 20 then s = ".." .. s:sub(-18) end
  text(205, 48, h, s == "" and "TYPE A SUM" or s, s == "" and "green" or "white")
  local out = ""
  if f then out = has_x() and "PLOT IT" or show(f(0)) end
  text(205, 92, #out > 9 and 26 or 38, out, "amber")
  for i, t in ipairs(fn and MORE or MAIN) do
    local x, y = 20 + (i - 1) % 5 * 75, 146 + (i - 1) // 5 * 63
    local c = (t == "DEL" or t == "AC") and "red" or t:match("^[%d.]$") and "dark" or t == "x" and "green" or "blue"
    if t == "DEG" and not deg then t = "RAD" end
    key(x, y, 71, 59, "", (fn and 30 or 0) + i, c)
    text(x + 35, y + (#t > 3 and 20 or 17), #t > 3 and 20 or 24, t, c == "dark" and "white" or "black")
  end
  key(44, 404, 90, 56, fn and "123" or "FN", 61, "amber")
  key(140, 404, 130, 56, "PLOT", 62, f and has_x() and "green" or "dark")
  key(276, 404, 90, 56, "", 63, f and not has_x() and "amber" or "dark")
  text(321, 422, 20, "KEEP", f and not has_x() and "black" or "white")
end

local function good(v) return v == v and v ~= math.huge and v ~= -math.huge end

local function zeros(f)
  local out, last, lx = {}, nil, 0
  for i = 0, STEPS do
    if #out > 2 then break end
    local x = mid - half + 2 * half * i / STEPS
    local v = f(x)
    if good(v) then
      if v == 0 then out[#out + 1] = x elseif last and last ~= 0 and (last < 0) ~= (v < 0) then
        local a, b, fa = lx, x, last
        for _ = 1, 24 do
          local m = (a + b) / 2
          local fm = f(m)
          if (fm < 0) == (fa < 0) then a, fa = m, fm else b = m end
        end
        if math.abs(f(a)) <= math.max(math.abs(last), math.abs(v)) then out[#out + 1] = (a + b) / 2 end
      end
      last, lx = v, x
    else
      last = nil
    end
  end
  return out
end

local function draw_plot()
  local f = parse(expr)
  local ys, sorted = {}, {}
  for i = 0, STEPS do
    ys[i] = f(mid - half + 2 * half * i / STEPS)
    if good(ys[i]) then sorted[#sorted + 1] = ys[i] end
  end
  table.sort(sorted)
  local s = words()
  text(205, 32, 20, #s > 16 and ".." .. s:sub(-14) or s, "white")
  box(LEFT, TOP, WIDE, TALL, "dark")
  if #sorted < 2 then
    text(205, 200, 24, "NOTHING TO DRAW", "red")
  else
    local n = #sorted
    local lo, hi = sorted[math.max(1, n // 20)], sorted[n - n // 20]
    if hi - lo < 1e-4 then lo, hi = lo - 1, hi + 1 end
    lo, hi = lo - (hi - lo) * 0.08, hi + (hi - lo) * 0.08
    local function py(v) return math.floor(TOP + TALL - (v - lo) / (hi - lo) * TALL) end
    if lo < 0 and hi > 0 then line(LEFT, py(0), LEFT + WIDE, py(0), 2, "dim") end
    if math.abs(mid) < half then
      local x = math.floor(LEFT + (half - mid) / (2 * half) * WIDE)
      line(x, TOP, x, TOP + TALL, 2, "dim")
    end
    for i = 1, STEPS do
      local a, b = ys[i - 1], ys[i]
      if good(a) and good(b) and not ((a > hi and b > hi) or (a < lo and b < lo) or (a > hi and b < lo) or (a < lo and b > hi)) then
        a, b = math.max(lo, math.min(hi, a)), math.max(lo, math.min(hi, b))
        line(LEFT + (i - 1) * WIDE // STEPS, py(a), LEFT + i * WIDE // STEPS, py(b), 3, "green")
      end
    end
    local note
    if trace then
      local v = ys[trace]
      note = "X " .. string.format("%.4g", mid - half + 2 * half * trace / STEPS) .. "  Y " .. (good(v) and string.format("%.4g", v) or "NONE")
      if good(v) and v >= lo and v <= hi then disc(LEFT + trace * WIDE // STEPS, py(v), 8, "amber") end
    else
      local z = zeros(f)
      note = #z == 0 and "NO ZEROS HERE" or "ZERO " .. string.format("%.4g", math.abs(z[1]) < 1e-4 and 0 or z[1]) .. (z[2] and "  " .. string.format("%.4g", math.abs(z[2]) < 1e-4 and 0 or z[2]) or "") .. (#z > 2 and " .." or "")
    end
    text(205, 58, 20, note, "amber")
  end
  key(26, 348, 84, 56, "<", 71, "blue")
  key(116, 348, 84, 56, "-", 72, "blue")
  key(210, 348, 84, 56, "+", 73, "blue")
  key(300, 348, 84, 56, ">", 74, "blue")
  key(120, 412, 170, 52, "BACK", 75, "green")
end

function draw() if page == "plot" then draw_plot() else draw_keys() end end

local function store() save("expr", table.concat(expr, " ")) end

local function press_plot(id)
  if id == 71 then mid = mid - half / 2 end
  if id == 72 then half = math.min(1e5, half * 2) end
  if id == 73 then half = math.max(0.01, half / 2) end
  if id == 74 then mid = mid + half / 2 end
  if id == 75 then page = "keys" end
  trace = nil
end

function press(id)
  if page == "plot" then press_plot(id) return end
  if id == 61 then fn = not fn return end
  if id == 62 then
    if has_x() and parse(expr) then page, mid, half, trace = "plot", 0, deg and 360 or 10, nil end
    return
  end
  if id == 63 then
    local f = not has_x() and #expr > 0 and parse(expr)
    local v = f and f(0)
    if v and good(v) then
      ans = v
      save("ans", string.format("%.9g", ans))
      expr = { "ans" }
      store()
    end
    return
  end
  local t = id > 30 and MORE[id - 30] or MAIN[id]
  if t == "DEL" then
    table.remove(expr)
    if FUNCS[expr[#expr] or ""] then table.remove(expr) end
  elseif t == "AC" then
    expr = {}
  elseif t == "DEG" then
    deg = not deg
    save("deg", deg and 1 or 0)
  elseif #expr < 60 then
    expr[#expr + 1] = t
    if FUNCS[t] then expr[#expr + 1] = "(" end
  end
  store()
end

function touch(x, y)
  if page == "plot" and y >= TOP and y <= TOP + TALL then trace = math.max(0, math.min(STEPS, math.floor((x - LEFT) * STEPS / WIDE + 0.5))) end
end
