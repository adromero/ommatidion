# Writing an app

An app is one Lua 5.5 file, up to 64 KB, in `apps/`. The watch copies it to `ommatidion/apps` on its SD card. You can also put a file there yourself.

It starts with a header:

```lua
-- name: Tally
-- about: Counts anything. Remembers the number.
-- version: 1
-- api: 1
-- color: green
-- kind: tools
-- author: your-github-name
```

The name has up to 14 characters, the description up to 64. Colors: `white green blue red amber`. Kinds: `tools money fitness games travel radio other`. File names use only a-z and 0-9.

## Functions the watch calls
All are optional.

| Function | When |
|---|---|
| `draw()` | After start, and after every call below. Draws the whole screen. |
| `press(id)` | A key was tapped |
| `touch(x, y)` | Anywhere else was tapped |
| `tick()` | At the rate set by `every` |

## Functions the app can call
The screen is 410 x 502 with rounded corners of 84 pixels. Sizes under 20 become 20. Text is shown in capitals.

| Function | |
|---|---|
| `box(x, y, w, h, color)` | |
| `line(x0, y0, x1, y1, width, color)` | |
| `disc(x, y, radius, color)` | |
| `ring(x, y, radius, width, part, color)` | `part` from 0 to 1 |
| `text(x, y, size, words, color, align)` | `align`: `left`, `center` (normal), `right` |
| `key(x, y, w, h, label, id, color)` | At least 44 x 44 |
| `every(ms)` | 50 or more. 0 stops it. |
| `buzz()` | |
| `clock()` | Returns hour, minute, second, battery percent |
| `save(name, value)`, `recall(name, default)` | Kept on the card. Comes back as text. 4 KB per app. |

Drawing colors also include `black`, `dim` and `dark`. `string`, `table` and `math` are there; files, network and `load` are not.

An app gets 512 KB of memory, 160 shapes per screen, and 0.4 seconds per call. Past that, the watch stops it and shows why. Swiping right closes it.

## Testing and publishing
`python tools/try.py FILE` opens the app, taps at random, and reports cut or overlapping text. [Sending in an app](publishing.md) explains how to share it.

If `src/host/play` has a file with the same name, it is added to the end of the app and run too, so it can use the app's own variables to check it. `python tools/apps.py` refreshes the lists in `apps`. On GitHub that happens by itself.
