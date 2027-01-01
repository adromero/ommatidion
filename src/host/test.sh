#!/bin/sh
export PY D
D="-DLUA_32BITS=1 -DLUAI_MAXCCALLS=60 -Icomponents/face -Icomponents/run -Icomponents/lua"
for f in components/lua/*.c; do o="$1/$(basename $f .c).o"; [ -f "$o" ] || echo "$f $o"; done | xargs -r -n 2 -P 8 sh -c '"$PY" -m ziglang cc -O1 -w $D -c "$0" -o "$1"' || exit 1
F="components/face/gfx.c components/face/ui.c components/run/run.c $1/l*.o"
"$PY" -m ziglang cc -O1 -g $D -fsanitize=undefined -fno-sanitize-trap=undefined -Wall $F host/sim.c -o "$1/sim.exe" || exit 1
"$PY" -m ziglang cc -O1 -g $D $F host/apps.c -o "$1/apps.exe" || exit 1
"$1/apps.exe" "$1" ../apps/*.lua > "$1/log-apps.txt" 2>&1
"$PY" -m ziglang cc -O1 -Wall -Icomponents/watch host/raise.c -o "$1/raise.exe" && "$1/raise.exe" > "$1/log-raise.txt" 2>&1
"$PY" -m ziglang cc -O1 -g -Wall -fsanitize=undefined -fno-sanitize-trap=undefined -Icomponents/watch host/wire.c components/watch/wire.c components/watch/nmea.c -o "$1/wire.exe" && "$1/wire.exe" > "$1/log-wire.txt" 2>&1
"$PY" -m ziglang cc -O1 -g $D -Wall -fsanitize=undefined -fno-sanitize-trap=undefined -Icomponents/watch host/talk.c components/watch/talk.c $F -o "$1/talk.exe" && "$1/talk.exe" host/talk.txt > "$1/log-talk.txt" 2>&1
"$PY" -m ziglang cc -O1 -g -Wall -fsanitize=undefined -fno-sanitize-trap=undefined -Icomponents/watch host/radio.c components/watch/radio.c components/watch/core.c -o "$1/radio.exe" && "$1/radio.exe" host/radio.txt > "$1/log-radio.txt" 2>&1
"$PY" -m ziglang cc -O1 -g -Wall -fsanitize=undefined -fno-sanitize-trap=undefined -Icomponents/face host/map.c components/face/map.c components/face/gfx.c -o "$1/map.exe" && "$1/map.exe" host/town > "$1/log-map.txt" 2>&1
"$PY" -m ziglang cc -O1 -g -Wall -fsanitize=undefined -fno-sanitize-trap=undefined -Icomponents/watch host/tag.c components/watch/tag.c -o "$1/tag.exe" && "$1/tag.exe" > "$1/log-tag.txt" 2>&1
"$PY" -m ziglang cc -O1 -g -Wall -fsanitize=undefined -fno-sanitize-trap=undefined -Icomponents/watch host/gauge.c components/watch/gauge.c -o "$1/gauge.exe" && "$1/gauge.exe" host/night.txt > "$1/log-gauge.txt" 2>&1
for a in "1" "2" "3 7" "3 8" "3 9" "3 10"; do "$1/sim.exe" main/city.bin "$1/raw" $a > "$1/log-$(echo $a|tr ' ' '-').txt" 2>&1 & done; wait
for f in "$1"/log-*.txt; do tail -15 "$f"; done
n=$(grep -l "problems: 0$" "$1"/log-*.txt | wc -l); 
"$PY" host/sheet.py "$1/raw" "$1/sheet.png"
[ "$n" -eq 14 ] || { echo "FAILED: only $n of 14 parts passed"; exit 1; }
