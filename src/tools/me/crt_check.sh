#!/bin/sh
# Compares the maths port with the original library code (docs/me/f1-math-criteria.md). Needs an Apple Silicon Mac with Rosetta and the
# saved images. usage: crt_check.sh <ucrtbase.img> <out dir> [item...]     default: every item below; game_math.img (the game's
# ordinary code and constants from RVA 0xA92000 to 0x2657000) is looked for next to the library image
#   sinf               one argument: all 2^32 inputs
#   atan2f             two arguments: MILLIONS (default 1000) million pairs with SEED (default 1), and all pairs of special values; sampled
#   powf:2:3c888889    argument 2 fixed at the value with these bits, all 2^32 values of the other
#   PORT_FLAGS (default -O2) builds the port another way, for example "-O0" or "-arch x86_64 -O0". Results of the original are kept and
#   reused; AGAIN=1 computes them again. STORE=<file> also writes the original's fingerprints for the regression test.
set -eu
root=$(cd "$(dirname "$0")/../../.." && pwd); image=$1; out=$2; shift 2; mkdir -p "$out"
src="$root/src/tools/me/crt_check.cpp $root/src/engine/math/crt_math.cpp $root/src/game/math/angle.cpp"
clang++ -std=c++20 ${PORT_FLAGS:--O2} -ffp-contract=off -I"$root/src/game" -I"$root/src/engine" $src -o "$out/port"
clang++ -arch x86_64 -std=c++20 -O2 -ffp-contract=off -I"$root/src/game" -I"$root/src/engine" $src -o "$out/orig"
# The slices are the constant arguments of the calls that the match code reaches.
[ $# -gt 0 ] || set -- sinf cosf tanf asinf acosf atanf expf logf sqrtf floorf ceilf atan2f powf fmodf \
  powf:2:3c888889 powf:2:40400000 powf:2:40200000 powf:2:3fa66666 powf:2:bed58106 fmodf:2:42c80000 fmodf:2:40c90fdb fmodf:2:43b40000 \
  table_sine rough_atan2 table_sine:2:3f800000 rough_atan2:2:3f800000 rough_atan2:2:bf800000
millions=${MILLIONS:-1000}; seed=${SEED:-1}; bad=0
[ -z "${STORE:-}" ] || echo "# Fingerprints of the original ucrtbase.dll 10.0.19041.3636 maths functions; made by src/tools/me/crt_check.sh, read by crt_check verify" > "$STORE"
for item in "$@"; do
  f=${item%%:*}; key=$item
  case $f in table_sine|rough_atan2) from=$(dirname "$image")/game_math.img;; *) from=$image;; esac
  case $item in
    *:*) rest=${item#*:}; mode=slice; args="${rest%%:*} ${rest#*:}"; what="exhaustive over the slice"; head="slice $f $args"; keep=256;;
    atan2f|powf|fmodf|table_sine|rough_atan2) mode=pairs; args="$millions $seed"; key=$f.$millions.$seed; what="sampled, $millions million pairs"; head="pairs $f $seed"; keep=65;;
    *) mode=fp; args=; what="exhaustive, 2^32 inputs"; head="fp $f"; keep=256;;
  esac
  [ -s "$out/$key.orig" ] && [ -z "${AGAIN:-}" ] || { "$out/orig" $mode orig $f $args "$from" > "$out/$key.tmp" && mv "$out/$key.tmp" "$out/$key.orig"; }
  "$out/port" $mode port $f $args > "$out/$key.port"
  n=$(diff "$out/$key.orig" "$out/$key.port" | grep -c '^<' || true)
  echo "$item: $n of $(wc -l < "$out/$key.orig" | tr -d ' ') blocks differ ($what)"; [ "$n" = 0 ] || bad=1
  [ -z "${STORE:-}" ] || echo "$head $(head -n $keep "$out/$key.orig" | tr '\n' ' ')" >> "$STORE"
done
exit $bad
