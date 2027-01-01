# Ommatidion

A watch OS for the LilyGo T-Watch Ultra. The name is Greek for "little eye": one facet of a compound eye.

It looks like a shipboard terminal from a 1980s science fiction film. Lettering is drawn as strokes, text is large, and every screen keeps clear of the panel's rounded corners.

## Start here
| I want to | Go to |
|---|---|
| Put it on my watch | [Installing](docs/install.md) |
| See the apps | [App page](https://adromero.github.io/ommatidion/) |
| Make an app | [Your first app](docs/first-app.md), then the [reference](docs/apps.md) |
| Share my app | [Sending in an app](docs/publishing.md) |
| Let a coding agent do it | [AGENTS.md](AGENTS.md) |
| Change the OS itself | [Building](docs/building.md) |

## What works
- Watch face, app wheel, control center, settings
- iPhone link: notifications, calls, music control
- Touch, button and raise to wake
- Steps, stopwatch, timer, calculator, torch
- Wi-Fi, with up to 6 saved networks
- Apps from this repository, kept on the SD card ([see them all](https://adromero.github.io/ommatidion/), [send in your own](docs/publishing.md))
- GPS: position, speed, height, and walks saved to the SD card as GPX files
- Map: roads, water and your trail, turning as you drive. Seen areas stay on the SD card and work without the phone
- LoRa: text channels with nearby Meshtastic and MeshCore radios, no phone or Wi-Fi needed
- With the iPhone app: weather, calendar, radio channels and texts, and app downloads without Wi-Fi
- Wireless updates, with a return to the old version if the new one does not start

In the source but not in a release yet, and not fully tried on a watch:
- Tap to do: touch an NFC sticker to open an app, start a timer, log a time, save where you parked, or show a note
- Pack, Tripwire and Dead drop: friends, sensors and notes over long-range radio ([how](docs/radio-tools.md))

Not there yet: sound, an Android companion.

## Install
Copy `ommatidion.bin` from the [latest release](https://github.com/adromero/ommatidion/releases/latest) to an SD card and install it with [Launcher](https://github.com/bmorcelli/Launcher). [Installing](docs/install.md) goes through every step, with pairing, apps and fixes for common problems.

## Update over Wi-Fi
This needs two Ommatidion slots. Launcher normally makes one: then install new versions through Launcher.

1. Settings > Wi-Fi: pick a network and enter its password.
2. Settings > Update > Look for one.

The watch downloads from this repository's latest release over HTTPS and checks the file before using it. Wi-Fi is on only while it is needed. Saved passwords are stored on the watch without encryption.

## Radio
The radio is off until you turn it on. There is one radio chip, so it hears one network at a time: [Meshtastic](https://meshtastic.org) or [MeshCore](https://meshcore.io). Each keeps up to 8 channels. Add, share and remove channels in the iPhone app.

- Meshtastic starts on the public LongFast channel at 906.875 MHz. MeshCore starts on the Public channel with the USA and Canada settings, 910.525 MHz.
- The watch only uses 902 to 928 MHz. Use it only where that band is allowed.
- Anyone can read an open channel. Private channels are encrypted with a key that you share.
- The watch sends its texts and a name. It sends its position only while you share it in Pack, or inside a note you leave for others in Dead drop, and only on a private channel. It does not pass on other people's messages.
- Private messages between two people are not supported yet on either network.

## iPhone app
The app in `ios` gives the watch weather, your next 7 days of calendar, and downloads over Bluetooth. It also shows the radio's texts and sets up its channels. It needs iOS 26 and watch version 0.5.0, 0.6.0 for the radio, and 0.7.0 with app 0.3.0 for the map. Pair the watch in iPhone Settings first, then open the app once and allow what you want to use. After that iOS wakes it when the watch asks. Swiping the app away in the app switcher stops that until you open it again.

Your location is rounded to about 10 km before it goes to [Open-Meteo](https://open-meteo.com), and Apple turns it into a place name. Calendar entries go only to the watch.

The map screen turns GPS on. The phone downloads the map squares around you from [OpenFreeMap](https://openfreemap.org), so that service can see which area of about 2 km you are in. Your exact position goes only from the phone to the watch. Map data is © OpenMapTiles and [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors.

Install it with `ios/install.sh` on a Mac with Xcode, [XcodeGen](https://github.com/yonaskolb/XcodeGen) and a developer account. The messages are described in [docs/phone-link.md](docs/phone-link.md).

## Build
See [docs/building.md](docs/building.md). Board details are in [docs/hardware-notes.md](docs/hardware-notes.md).

## Credits
- [twatch-ultra](https://github.com/armSeb/twatch-ultra) by armSeb and contributors (MIT): the hardware drivers and iPhone link started from this project. License: `src/components/watch/LICENSE-twatch-ultra.txt`
- [BHY2 SensorAPI](https://github.com/boschsensortec/BHY2_SensorAPI) and motion sensor firmware by Bosch Sensortec (BSD-3-Clause): `src/components/bhy2`
- [Lua](https://www.lua.org) 5.5 by PUC-Rio (MIT): `src/components/lua`
- [ESP-IDF](https://github.com/espressif/esp-idf) by Espressif (Apache-2.0)
- Pin assignments: [LilyGoLib](https://github.com/Xinyuan-LilyGO/LilyGoLib) (MIT)

MIT licensed. Not affiliated with LilyGo, Apple, Meshtastic or MeshCore.
