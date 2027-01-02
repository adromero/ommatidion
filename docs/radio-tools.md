# Tap to do, Pack, Tripwire, Dead drop

## Tap to do
Open Tap to do and hold a sticker to the watch. Pick what it does. From then on, touch it while the watch face or Tap to do is lit, and it does that right away. To remove a sticker, tap its name in the list.

Any ISO 14443A tag works, such as NTAG213, 215 or 216. The watch reads only the tag's number and never writes to it. Phones and some bank cards give a new number each time, so they cannot be used. The reader is on only while the watch face or a Tap to do screen is lit.

## A private channel first
The other three work on Meshtastic and only on private channels. Make one in the iPhone app under Radio, then share it with your friends and give it to your sensors. Everyone on the channel needs the same radio settings.

## Pack
Shows everyone heard on your private channels, and how far away they are. Friends can carry any Meshtastic radio with GPS. Tap a name for an arrow that points to them while you walk.

Share my spot sends your position when you move, at most every 90 seconds, and every 10 minutes while you stay put. It stops after 4 hours, or when you turn GPS or the radio off.

## Tripwire
Any Meshtastic radio with a switch or motion sensor can be the sensor:

1. In the Meshtastic app, open the radio's module settings and turn on Detection Sensor. Choose the pin the switch is wired to, and a name.
2. Put your private channel first in its channel list.

The watch buzzes and shows the name when it trips. Quiet keeps it silent, but it still shows. A radio message can get lost, so do not use it as your only alarm.

## Dead drop
Leaves a note at the place where you stand. Notes for yourself open when you come back after going more than about 120 meters away. Notes for a channel appear locked on other Ommatidion watches and open within about 45 meters. GPS must be on.

The lock is a game, not security: the note travels encrypted with the channel's key, and anyone who has that key could read it with other software.
