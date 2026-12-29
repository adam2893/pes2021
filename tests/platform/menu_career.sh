#!/bin/sh
# Weeks of a new career by the buttons of the original's screens, then the same weeks by typed commands; every fingerprint must agree.
# usage: menu_career.sh <pes_host> <menu_career_test> <empty working folder>
[ -n "$PES_DATA" ] || exit 77
HOST=$1; PLAY=$2; W=$3; rm -rf "$W"; mkdir -p "$W" || exit 1
play() { "$HOST" --data "$PES_DATA" --career --saves "$W/$1" --script "$W/$2.txt" > "$W/$2.out" 2>&1; }
printf 'new 174 seed=5 seed2=6\nsave 1\nquit\n' > "$W/new.txt"
play buttons new || { echo "the career was not made"; tail -5 "$W/new.out"; exit 1; }
cp -R "$W/buttons" "$W/typed" || exit 1
"$PLAY" "$W/buttons" "$W/typed.txt" 2020-09-20 || exit 1
play typed typed; code=$?
grep -iE 'refused|differ|fail' "$W/typed.out" | head -5
echo "stops compared: $(grep -c '^check' "$W/typed.txt")"
exit $code
