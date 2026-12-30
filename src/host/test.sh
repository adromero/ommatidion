#!/bin/sh
"$PY" -m ziglang cc -O1 -g -fsanitize=undefined -fno-sanitize-trap=undefined -Wall -Icomponents/face components/face/gfx.c components/face/ui.c host/sim.c -o "$1/sim.exe" || exit 1
"$PY" -m ziglang cc -O1 -Wall -Icomponents/watch host/raise.c -o "$1/raise.exe" && "$1/raise.exe" > "$1/log-raise.txt" 2>&1
for a in "1" "2" "3 7" "3 8" "3 9" "3 10"; do "$1/sim.exe" main/city.bin "$1/raw" $a > "$1/log-$(echo $a|tr ' ' '-').txt" 2>&1 & done; wait
for f in "$1"/log-*.txt; do tail -15 "$f"; done
n=$(grep -l "problems: 0$" "$1"/log-*.txt | wc -l); 
"$PY" host/sheet.py "$1/raw" "$1/sheet.png"
[ "$n" -eq 7 ] || { echo "FAILED: only $n of 7 parts passed"; exit 1; }
