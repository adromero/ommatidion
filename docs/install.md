# Installing Ommatidion

You need a LilyGo T-Watch Ultra, a USB-C cable that carries data, a computer, and a microSD card (32 GB or smaller, formatted as FAT32). Apps and maps are stored on the card, so leave it in the watch afterwards.

This is an early project by one person. Anything you put on a watch this way is at your own risk.

## 1. Put Launcher on the watch
[Launcher](https://github.com/bmorcelli/Launcher) is a small menu that installs other systems from the card. If you already have it, go to step 2.

Installing Launcher replaces what is on the watch. To be able to go back, save a copy first (Python needed):

```
pip install esptool
python -m esptool --port PORT read-flash 0 0x1000000 backup.bin
```

`PORT` looks like `COM6` on Windows, `/dev/cu.usbmodem101` on a Mac and `/dev/ttyACM0` on Linux. Keep the copy private: it can hold Wi-Fi passwords. `python -m esptool --port PORT write-flash 0 backup.bin` puts it back.

Then open the [Launcher Flasher](https://bmorcelli.github.io/Launcher/) in Chrome or Edge, pick LilyGo and T-Watch Ultra, and follow it.

## 2. Install Ommatidion
1. Download `ommatidion.bin` from the [latest release](https://github.com/adromero/ommatidion/releases/latest) and copy it to the card.
2. Put the card in the watch and turn it on. Touch the screen while Launcher starts, to stay in its menu.
3. Open **SD**, choose `ommatidion.bin`, and install it. If Ommatidion is already there, choose **Update**, which keeps your settings and pairing. **New Install** needs room for a second copy.

The watch now starts Ommatidion by itself. To get back to Launcher, touch the screen while the watch starts.

## 3. Find your way around
| Do this | To get |
|---|---|
| Swipe left on the watch face | All apps. Scroll up and down, tap the one in the middle. |
| Swipe down from the top | Light, quiet, torch, saver, setup |
| Swipe up from the bottom of the face | Messages |
| Swipe right | Back |

## 4. Pair an iPhone (optional)
1. On the watch: **Settings > Phone > Pair**.
2. On the iPhone: **Settings > Bluetooth**, choose Ommatidion and confirm the code.
3. Tap the **i** next to it and turn on **Share System Notifications**.

Notifications, calls and music work now. Weather, calendar, maps and radio channels also need the [iPhone app](../README.md#iphone-app), which you build on a Mac. There is no Android app yet. The watch works without a phone.

## 5. Get apps
Open **Get apps** on the watch, choose an app, and tap **Get**. The watch needs a connection for this: the iPhone app, or Wi-Fi under **Settings > Wi-Fi**. [See all apps here](https://adromero.github.io/ommatidion/).

Without a connection, download an app's `.lua` file from [`apps`](../apps) and copy it to `ommatidion/apps` on the card. Keep its file name.

## Updating
- **Installed with Launcher:** copy the new `ommatidion.bin` to the card and choose **Update** in Launcher.
- **With two Ommatidion slots:** **Settings > Update > Look for one**. Launcher normally makes one slot, and then this cannot work.

## Without Launcher
Build it and run `idf.py -p PORT flash` in `src`. This erases Launcher and everything else, makes two slots, and so allows wireless updates. It has been tried less than the Launcher way. [Building](building.md) has the details.

## When something goes wrong
| Problem | Try |
|---|---|
| The computer does not see the watch | Use another cable: many only charge. Or hold the lower left button, press RST on the right side, then let go. The screen stays black, and installing by cable works. Press RST to leave. |
| The screen is black | Hold the upper left button for 6 seconds to turn the watch off, then for 1 second to turn it on. |
| Launcher says there is no room | Delete a system you no longer use in Launcher, or choose **Update** instead of **New Install**. |
| **No card** in Get apps | Format the card as FAT32, push it in until it clicks, and restart the watch. |
| **No Wi-Fi** in Get apps | Join a network under **Settings > Wi-Fi**, or open the iPhone app once. |
| No notifications | Check **Share System Notifications** on the iPhone. If it is missing, choose **Forget phone** on the watch, forget the watch on the iPhone, and pair again. |

Still stuck? [Open an issue](https://github.com/adromero/ommatidion/issues) with the version from **Settings > About**.
