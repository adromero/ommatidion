# Ommatidion

A watch OS for the LilyGo T-Watch Ultra. The name is Greek for "little eye": one facet of a compound eye.

It looks like a shipboard terminal from a 1980s science fiction film. Lettering is drawn as strokes, text is large, and every screen keeps clear of the panel's rounded corners.

## What works
- Watch face, app wheel, control center, settings
- iPhone link: notifications, calls, music control
- Touch, button and raise to wake
- Steps, stopwatch, timer, calculator, torch
- Wi-Fi, with up to 6 saved networks
- Apps from this repository, kept on the SD card ([write one](docs/apps.md))
- GPS: position, speed, height, and walks saved to the SD card as GPX files
- LoRa: public text messages with nearby [Meshtastic](https://meshtastic.org) radios, no phone or Wi-Fi needed
- With the iPhone app: weather, calendar, and app downloads without Wi-Fi
- Wireless updates, with a return to the old version if the new one does not start

Not there yet: sound, maps, an Android companion.

## Install
**With [Launcher](https://github.com/bmorcelli/Launcher):** copy `ommatidion.bin` from the latest release to an SD card and install it from there. Launcher makes one slot, and wireless updates need two, so install new versions through Launcher too.

**On its own:** build it and run `idf.py -p PORT flash` in `src`. This replaces everything on the watch. Make a full backup first.

## Update over Wi-Fi
1. Settings > Wi-Fi: pick a network and enter its password.
2. Settings > Update > Look for one.

The watch downloads from this repository's latest release over HTTPS and checks the file before using it. Wi-Fi is on only while it is needed. Saved passwords are stored on the watch without encryption.

## Radio
The radio is off until you turn it on. It uses Meshtastic's default public channel, LongFast, on the US frequency 906.875 MHz. Use it only where that band is allowed. Anyone nearby can read what you send. The watch sends its texts and a generated name, never its position. It does not pass on other people's messages, and private Meshtastic messages are not supported.

## iPhone app
The app in `ios` gives the watch weather, your next 7 days of calendar, and downloads over Bluetooth. It needs iOS 26 and watch version 0.5.0. Pair the watch in iPhone Settings first, then open the app once and allow what you want to use. After that iOS wakes it when the watch asks. Swiping the app away in the app switcher stops that until you open it again.

Your location is rounded to about 10 km before it goes to [Open-Meteo](https://open-meteo.com), and Apple turns it into a place name. Calendar entries go only to the watch.

Install it with `ios/install.sh` on a Mac with Xcode, [XcodeGen](https://github.com/yonaskolb/XcodeGen) and a developer account. The messages are described in [docs/phone-link.md](docs/phone-link.md).

## Build
See [docs/building.md](docs/building.md). Board details are in [docs/hardware-notes.md](docs/hardware-notes.md).

## Credits
- [twatch-ultra](https://github.com/armSeb/twatch-ultra) by armSeb and contributors (MIT): the hardware drivers and iPhone link started from this project. License: `src/components/watch/LICENSE-twatch-ultra.txt`
- [BHY2 SensorAPI](https://github.com/boschsensortec/BHY2_SensorAPI) and motion sensor firmware by Bosch Sensortec (BSD-3-Clause): `src/components/bhy2`
- [Lua](https://www.lua.org) 5.5 by PUC-Rio (MIT): `src/components/lua`
- [ESP-IDF](https://github.com/espressif/esp-idf) by Espressif (Apache-2.0)
- Pin assignments: [LilyGoLib](https://github.com/Xinyuan-LilyGO/LilyGoLib) (MIT)

MIT licensed. Not affiliated with LilyGo, Apple or Meshtastic.
