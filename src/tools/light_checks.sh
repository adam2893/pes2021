#!/bin/sh
# The checks after EVERY merge, also when the full pass is left out (src/tools/same_inputs.py decides that, never a person).
# usage: light_checks.sh <tree> [build folder]     builds, runs the tests with the labels unit and naming, and checks names, dashboard and handoff
. "$(dirname "$0")/paths.sh"; T=$1; B=${2:-build-opt}; cd "$T" 2>/dev/null || { sed -n 3p "$0"; exit 2; }
v=0
export PES_DATA="${EXE%/*}/Data" PES_PRIVATE=$PRIVATE
part() { n=$1; shift; "$@" > "$B/light_$n.log" 2>&1 < /dev/null && echo "$n ok" || { echo "$n FAILED: $T/$B/light_$n.log"; v=1; }; }
[ -d "$B" ] || cmake -S . -B "$B" -DCMAKE_BUILD_TYPE=RelWithDebInfo > /dev/null || exit 1
part build timeout 3000 cmake --build "$B" -j2
[ $v = 0 ] || exit 1
part tests timeout 1200 ctest --test-dir "$B" -j2 -L 'unit|naming' --no-tests=error
grep -E 'tests passed|\*\*\*Failed|\(Skipped\)|Not Run' "$B/light_tests.log"
part names python3 -I src/tools/check_names.py
part dashboard python3 docs/build_data.py --check
part interface python3 -I src/tools/interface_coverage.py --check
part checkpoint python3 -I src/tools/checkpoint.py clean HEAD
part handoff python3 -I src/tools/handoff_check.py
[ $v = 0 ] && echo "LIGHT CHECKS ok" || echo "LIGHT CHECKS FAILED"; exit $v
