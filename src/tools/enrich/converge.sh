#!/bin/bash
# Convergence of the two-pass export (README section 12): (1) reproducibility of the settled text by re-decompiling
# a sample from a clean open of derived_settled.i64; (2) a third pass: clone the settled copy, settle again (saved),
# re-decompile the same sample and compare with the pass-2 text. Results: table repro in a scratch copy of the
# settled reference (repro_settled.sqlite / repro_pass3.sqlite) and converge.log.
set -u
E=/Users/Adam/Documents/pes2021/private-reference/enrichment
W=$(cd "$(dirname "$0")" && pwd)
PY=~/Applications/ida-mcp/venv/bin/python
export IDADIR="/Applications/IDA Professional 9.5.app/Contents/MacOS" IDAUSR="$E/idausr"
clean() { for x in id0 id1 id2 nam til; do rm -f "${1%.i64}.$x"; done; }
cp -c "$E/ps4_settled.sqlite" "$E/repro_settled.sqlite"
sqlite3 "$E/repro_settled.sqlite" "attach '$E/ps4_ref.sqlite' as r; drop table if exists func; create table func as select * from r.func"
clean "$E/db/derived_settled.i64"
timeout 3600 "$PY" "$W/repro_check.py" "$E/db/derived_settled.i64" "$E/repro_settled.sqlite" --n 400 >>"$E/converge.log" 2>&1
echo "$(date +%T) repro vs settled done" >>"$E/converge.log"
cp -c "$E/db/derived_settled.i64" "$E/db/derived_pass3.i64"; rm -f "$E/db/derived_pass3.i64.settle"
for run in 1 2 3; do
  timeout 3600 "$PY" "$W/ps4_export.py" settle "$E/db/derived_pass3.i64" "$E/ps4_settled.sqlite" --max-seconds 3000 >>"$E/converge.log" 2>&1
  rc=$?; [ $rc -eq 0 ] && break
done
cp -c "$E/repro_settled.sqlite" "$E/repro_pass3.sqlite"
clean "$E/db/derived_pass3.i64"
timeout 3600 "$PY" "$W/repro_check.py" "$E/db/derived_pass3.i64" "$E/repro_pass3.sqlite" --n 400 >>"$E/converge.log" 2>&1
echo "$(date +%T) pass-3 convergence done" >>"$E/converge.log"
