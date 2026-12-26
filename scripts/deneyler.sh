#!/bin/sh
# Beş deneyi sırayla çalıştırır ve sonuçları docs/sonuclar altında saklar.
set -eu
stamp=$(date +%Y%m%d-%H%M%S)
out="docs/sonuclar/sonuclar-$stamp"
mkdir -p "$out"
bin="./simulasyon"
[ ! -x "./simulasyon.exe" ] || bin="./simulasyon.exe"
for i in 1 2 3 4 5; do
    "$bin" "configs/deney$i.txt" "$out/deney$i.log" "$out/deney$i.csv" > "$out/deney$i.txt"
    if command -v gzip >/dev/null 2>&1; then gzip "$out/deney$i.log"; fi
    cat "$out/deney$i.txt"
done
