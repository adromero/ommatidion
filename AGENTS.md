# Notes for coding agents

Ommatidion is a watch OS for the LilyGo T-Watch Ultra (ESP32-S3, C, ESP-IDF 5.5.7). Its downloadable apps are single Lua files. First decide which job you have.

| Job | Read | Change |
|---|---|---|
| Make or fix an app | This file, then [docs/apps.md](docs/apps.md) | One file: `apps/NAME.lua` |
| Change the OS | [docs/building.md](docs/building.md), [docs/hardware-notes.md](docs/hardware-notes.md) | `src/` |
| Change the iPhone app | [docs/phone-link.md](docs/phone-link.md) | `ios/` |
| Help someone install | [docs/install.md](docs/install.md) | Nothing |

## Making an app
1. Copy `docs/starter.lua` to `apps/NAME.lua`. `NAME` is 1 to 16 of a-z and 0-9.
2. Fill in the header. `author` is the GitHub name of the person you work for. Ask for it, do not guess.
3. Write the app using only the functions below.
4. Run `pip install ziglang`, then `python tools/try.py apps/NAME.lua --user AUTHOR`. Repeat until it prints `PASSED`. The first run takes about a minute.
5. Look at the pictures in `build-try`. Passing does not mean it looks right.
6. Ask the person before you open a pull request. It is public.

```
-- name: max 14 characters        -- color: white|green|blue|red|amber
-- about: max 64 characters       -- kind: tools|money|fitness|games|travel|radio|other
-- version: 1                     -- author: github-name
-- api: 1                         (one per line, all seven, at the very top)

The watch calls:  draw()  press(id)  touch(x,y)  tick()
Drawing:          box(x,y,w,h,color)  line(x0,y0,x1,y1,width,color)  disc(x,y,r,color)
                  ring(x,y,r,width,part,color)  text(x,y,size,words,color,align)
                  key(x,y,w,h,label,id,color)
Other:            every(ms)  buzz()  clock() -> hour,minute,second,battery
                  save(name,value)  recall(name,default) -> text
Colors:           black white green blue red amber dim dark
```

What usually goes wrong:
- The screen is 410 x 502 with 84 pixel round corners. Near the top and bottom, keep text in the middle.
- A letter is about 0.8 x size wide. The smallest size is 20. Key labels are size 26 and need 12 pixels of room.
- Any text that gets cut, shortened or touches other text fails the test. Cap numbers that can grow.
- `draw` must draw everything each time. Calls to draw from anywhere else are lost.
- `recall` returns text, or your default. Use `tonumber(...) or 0`.
- `save` names are lower case letters and digits only. Values are one line, under 512 characters. 4096 in total.
- The app closes when the screen goes dark. Nothing runs in the background.
- No `io`, `os`, `require`, `load`, `print`, `coroutine` or `utf8`. No internet, GPS, sensors or date.
- ASCII and LF line endings only.
- Limits: 512 KB memory, 160 shapes and 3072 characters per screen, 0.4 seconds per call.

Do not invent functions. If an app needs something that is missing, say so, or suggest an OS change separately.

### Sending it in
The pull request must change exactly one file, `apps/NAME.lua`. Do not include `index.txt`, `list.txt` or `catalog.json`: GitHub refreshes them. Raise `version` for an update. Only the author can update an app.

```
gh repo fork adromero/ommatidion --clone && cd ommatidion
git switch -c app-NAME
git add apps/NAME.lua && git commit -m "Add NAME" && git push -u origin app-NAME
gh pr create --repo adromero/ommatidion
```

Fill in `.github/pull_request_template.md`. The rules on content are in [docs/publishing.md](docs/publishing.md).

## Changing the OS
- Layout: `src/main` start-up and events, `src/components/face` screens, `watch` drivers, `run` the Lua host, `src/host` computer tests.
- Before you are done, run in `src`: `PY=python sh host/test.sh OUTPUT_FOLDER`. It must not print `FAILED`. Then run `python tools/check.py` from the top folder. It must print nothing.
- Code has as few comments as possible. No local paths, network names, keys or personal details in any file.
- Tasks whose stack is in PSRAM must not write to flash or NVS. Only the main and app tasks may.
- Text is never smaller than 20 and stays clear of the round corners.
- Touch and swipe timing was tuned on a real wrist. Leave it alone unless that is the job.
- The radio sends a position only when the wearer starts it, only on a private channel, and stops by itself. Keep it that way. Tests must never transmit.
- Ask before you write to a watch. `python src/flash.py PORT` writes only the Ommatidion slot. Never erase the whole flash.
- Say which parts were tried on a real watch and which only on a computer.
- A new or changed app function also needs `docs/apps.md`, this file and the tests.
