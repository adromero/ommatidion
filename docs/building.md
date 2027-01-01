# Building

Needs ESP-IDF 5.5.7.

```
cd src
idf.py build
```

On Windows, `build.ps1 build` does the same from any PowerShell window. Set `IDF_PATH` first, or put it in `src/local.ps1`, which git ignores.

## Layout
- `src/components/face`: screens, lettering and gestures. Plain C, no hardware.
- `src/components/watch`: drivers, iPhone link, Wi-Fi, updates.
- `src/components/bhy2`: Bosch motion sensor library.
- `src/components/run`: runs Lua apps. `src/components/lua` is Lua itself.
- `apps`: the downloadable apps and their list.
- `src/main`: start-up, buttons, sleep, notifications.
- `src/host`: tests that run on a computer.

## Tests
From `src`, with a Python that has `ziglang` installed:

```
PY=python sh host/test.sh OUTPUT_FOLDER
```

The last line must not say `FAILED`. They check corners, text sizes, overlaps, gestures and raise to wake, then run random touches. Screens end up in `OUTPUT_FOLDER/sheet.png`.

## Installing a build by cable
`python flash.py PORT` finds the Ommatidion slot in use and writes only that. It needs `esptool`. `python host/listen.py PORT SECONDS FILE` saves the log (needs `pyserial`).

## Releasing
1. Raise `PROJECT_VER` in `src/CMakeLists.txt` and build.
2. `python tools/release.py` writes `dist/ommatidion.bin` and `dist/latest.txt`.
3. Publish both as assets of a new GitHub release marked as latest.

`latest.txt` holds the version, size and SHA-256. The watch needs two app slots named `ommati` and `ommatib`.

## Overnight battery test
`idf.py -B build-night -DNIGHT_TEST=1 build` makes a version that switches parts off in turn while the watch lies still in the dark, and prints the readings over USB. Never release that one.

## Style
Keep comments to the few that code cannot express. Run `python tools/check.py` before pushing: it stops on comments, local paths and secrets.
