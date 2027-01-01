# App reference

New here? Start with [Your first app](first-app.md).

An app is one Lua 5.5 file, up to 64 KB, in `apps/`. The watch keeps it in `ommatidion/apps` on its SD card.

## Header
The file begins with these seven lines. Nothing may come before or between them.

| Line | Rule |
|---|---|
| `-- name: Tally` | Up to 14 characters, and not used by another app or watch screen |
| `-- about: Counts anything.` | Up to 64 characters |
| `-- version: 1` | A whole number. Raise it with every change you send in. |
| `-- api: 1` | Always 1 for now |
| `-- color: green` | `white green blue red amber` |
| `-- kind: tools` | `tools money fitness games travel radio other` |
| `-- author: your-github-name` | The GitHub account that sends it in |

File names use only a-z and 0-9, up to 16, then `.lua`. The file holds only plain ASCII characters and has LF line endings. `name` and `about` cannot contain `|`.

## Functions the watch calls
All are optional. Define them as globals.

| Function | When |
|---|---|
| `draw()` | After start, and after every call below. Draws the whole screen. |
| `press(id)` | A key was tapped |
| `touch(x, y)` | Anywhere else was tapped |
| `tick()` | At the rate set by `every` |

There is no drag, hold or swipe. Swiping right closes the app.

## Functions the app can call
Draw only inside `draw`. Whatever is drawn elsewhere is thrown away.

| Function | |
|---|---|
| `box(x, y, w, h, color)` | `x, y` is the upper left corner |
| `line(x0, y0, x1, y1, width, color)` | `width` 1 to 40 |
| `disc(x, y, radius, color)` | |
| `ring(x, y, radius, width, part, color)` | `part` from 0 to 1, clockwise from the top |
| `text(x, y, size, words, color, align)` | `y` is the top. `size` 20 to 120. `align`: `left`, `center` (normal), `right` |
| `key(x, y, w, h, label, id, color)` | At least 44 x 44. The label has size 26. |
| `every(ms)` | 50 to 60000. 0 stops it. |
| `buzz()` | One short buzz |
| `clock()` | Returns hour (0 to 23), minute, second, battery percent |
| `save(name, value)` | `name` has 1 to 16 of a-z and 0-9. `value` is one line, under 512 characters. |
| `recall(name, default)` | Comes back as text. Use `tonumber`. |

Colors: `black white green blue red amber dim dark`. Without one, text is white and everything else green.

`string`, `table` and `math` are there, and the basic functions such as `pairs`, `pcall` and `tostring`. Missing: `io`, `os`, `require`, `load`, `print`, `coroutine`, `utf8`.

## The screen
It is 410 wide and 502 high, and 0, 0 is the upper left. The corners are round, with a radius of 84:

| This far from the top or bottom | Keep this far from the sides |
|---|---|
| 10 | 44 |
| 20 | 30 |
| 40 | 12 |
| 84 or more | 0 |

Text is shown in capitals. One letter is about 0.8 x size wide, so 390 pixels fit about 24 letters at size 20, or 12 at size 40. A key's label can be 12 pixels less wide than the key. Each text has at most 63 characters. Text that is too wide is cut short with dots, and the test rejects that.

## Limits
| | |
|---|---|
| Memory | 512 KB |
| Shapes per screen | 160 |
| Text per screen | 3072 characters |
| Time to start | 1.5 seconds |
| Time per call | 0.4 seconds |
| Saved data | 4096 characters per app, names included |

Past a limit, the watch stops the app and shows why.

An app runs only while it is open. It closes when the screen goes dark, so save as you go, and work out elapsed time from `clock()`. Apps cannot use the internet, GPS, radio, sensors, date or other apps yet.

## Good habits
- Make keys 60 or more high. Fingers are bigger than they seem.
- Plan for long numbers: `text(205, 60, 60, n)` with a 9-digit `n` does not fit.
- Saved data can be old or odd. Check what `recall` gives back.
- Use `every` only while something moves. It costs battery.

## Testing
`python tools/try.py FILE` opens the app, taps at random, and reports cut, shortened or overlapping text. Every app gets the same taps on every computer. To try others, set `TAPS` to another number first.

If `src/host/play` has a file with the same name, it is added to the end of the app and run too, so it can use the app's own variables to check it.
