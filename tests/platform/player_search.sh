#!/bin/sh
# "Advanced Search", the training rules or the money pages, on the first day of a new career.
# usage: player_search.sh <pes_host> <player_search_test, training_test or money_test> <empty working folder>
[ -n "$PES_DATA" ] || exit 77
HOST=$1; TEST=$2; W=$3; rm -rf "$W"; mkdir -p "$W" || exit 1
printf 'new 174 seed=5 seed2=6\nsave 1\nquit\n' > "$W/new.txt"
"$HOST" --data "$PES_DATA" --career --saves "$W/saves" --script "$W/new.txt" > "$W/new.out" 2>&1 || { echo "the career was not made"; tail -5 "$W/new.out"; exit 1; }
"$TEST" "$W/saves"
