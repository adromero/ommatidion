# Phone link

Service `6f6d6d61-0001-4b1e-9d5c-2f7a31c08e54`. The phone writes (with response) to `-0002-`, the watch notifies on `-0003-`. Both need a paired, encrypted link.

Each piece is `kind, id, flags` and then data. Flag 1 marks the first piece, flag 2 the last. A message has up to 6144 bytes, `BODY` up to 65536. Text is UTF-8, one record per line, fields split by tabs.

| Kind | From | Content |
|---|---|---|
| `01` HI | phone | protocol version. The watch asks for nothing before this. |
| `02` WEATHER | phone | `N` HHMM, place, temperature, feels like, WMO code, wind, humidity, `F` or `C`; up to 12 `H` hour, temperature, code, rain %; up to 6 `D` weekday (0 is Sunday), high, low, code, rain % |
| `03` DAYS | phone | up to 24 `E` month, day, weekday, start and end in minutes (-1 for all day), title, place |
| `04` BODY | phone | same id as the request; status (2 bytes) and size (4 bytes), little endian, then the data |
| `05` NO | phone | the kind that failed, then 1 not allowed, 2 no internet, 3 too big, 4 no location |
| `06` LOOK | phone | `1` while its radio screen is open, else `0`. The watch then sends RADIO and POSTS, and again after every change. |
| `07` SET | phone | new radio settings, in the format of RADIO |
| `08` SAY | phone | channel number, text |
| `41` HELLO | watch | protocol version, watch version, battery % |
| `42` ASK WEATHER, `43` ASK DAYS | watch | empty |
| `44` FETCH | watch | an https address, `map:z/x/y` for a map square (z 11 or 14), or `here:` for the phone's position as `latitude longitude`. The last two need phone version 2. |
| `45` RADIO | watch | `R` network (0 Meshtastic, 1 MeshCore), on, Meshtastic preset and slot (0 for automatic), MeshCore kHz, bandwidth in 100 Hz, spreading factor, coding rate, name; up to 8 `C` per network: network, name, key in hex; `S` state, heard, broken, kHz in use |
| `46` POSTS | watch | newest first, `P` id, own, channel, state, hops, Unix time, sender, text |

`src/host/talk.txt` holds sample messages. The app's tests check that it writes them exactly; the watch's tests check that it reads them.

## Map squares
A square starts with `4f 4d 01`. Records follow, in order of kind: 0 water, 1 river, 2 rail, 3 street, 4 main road, 5 primary road, 6 motorway, 7 name. A name record has a length byte and the text after its kind. Then come the number of lines, and for each line the number of points and the points. Numbers are unsigned LEB128. Points are zigzag differences from the point before, starting at 0,0, with 4096 units to a side. Water lines are closed; holes follow the even-odd rule.
