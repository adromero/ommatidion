# Your first app

In about 15 minutes you will have a breathing guide: a ring that fills for 4 seconds, empties for 4 seconds, and counts your breaths. You need a text editor. You do not need the watch.

## 1. Make the file
Create `breathe.lua` and begin with the header. The watch shows it in its app list.

```lua
-- name: Breathe
-- about: Breathe with the ring. Counts every breath you take.
-- version: 1
-- api: 1
-- color: blue
-- kind: fitness
-- author: your-github-name
```

## 2. Remember something
`recall` reads what the app saved last time. It gives back text, so turn it into a number.

```lua
local total = tonumber(recall("total", "0")) or 0
local running, step = false, 0
```

## 3. Draw the screen
The watch calls `draw` when the app opens and after every tap. Draw everything, every time. The middle of the screen is 205 across and 251 down.

```lua
function draw()
  local part = step < 40 and step / 40 or (80 - step) / 40
  text(205, 40, 26, "BREATHE", "blue")
  ring(205, 220, 110, 16, 1, "dark")
  ring(205, 220, 110, 16, part, "blue")
  text(205, 205, 32, not running and "READY" or step < 40 and "IN" or "OUT")
  text(205, 350, 22, total .. " BREATHS", "green")
  key(105, 390, 200, 64, running and "STOP" or "START", 1, running and "red" or "green")
end
```

## 4. React to the key
The key above has the number 1. When it is tapped, the watch calls `press(1)`. `every(100)` asks for ten ticks a second, and `every(0)` stops them.

```lua
function press(id)
  running, step = not running, 0
  every(running and 100 or 0)
end
```

## 5. Move with time
```lua
function tick()
  step = step + 1
  if step == 40 then buzz() end
  if step == 80 then
    step, total = 0, total + 1
    save("total", total)
    buzz()
  end
end
```

That is the whole app. Put the five pieces in one file, in this order.

## 6. Test it on your computer
You need [Python](https://www.python.org/downloads/) and a [copy of this repository](https://github.com/adromero/ommatidion/archive/refs/heads/main.zip). In its folder:

```
pip install ziglang
python tools/try.py breathe.lua
```

On a Mac or Linux the command may be `python3`. The test takes about a minute the first time. It taps 500 times at random and ends with `PASSED`, or tells you what to fix. Look at the pictures in `build-try`.

| It says | It means |
|---|---|
| `CUT` | Text runs off the edge or into a rounded corner. Move it in, or make it smaller. |
| `OVERLAP` | Two texts touch. |
| `SHORTENED` | The text was too long and ends in dots. Use fewer words, or a wider key. |
| `took too long` | A loop runs too long. The limit is 0.4 seconds. |
| `too much on screen` | More than 160 shapes. |

## 7. Try it on the watch
Copy `breathe.lua` to `ommatidion/apps` on the SD card. It shows up with your other apps when the watch starts again.

## 8. Share it
[Send it in](publishing.md). You can do it all in the browser.

## Next
- [Everything an app can do](apps.md)
- Apps to learn from: [tally](../apps/tally.lua) (short), [tip](../apps/tip.lua) (number keys), [signals](../apps/signals.lua) (a game), [lists](../apps/lists.lua) (several screens), [grapher](../apps/grapher.lua) (heavy drawing)
- Using a coding agent? Point it at [AGENTS.md](../AGENTS.md) and describe the app you want.
