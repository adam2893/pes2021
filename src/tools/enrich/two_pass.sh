#!/bin/bash
# Two-pass export (README section 10, reproducibility): pass 1 settles prototypes in a saved DERIVED copy
# (ps4_export.py settle, resumable through <copy>.settle), pass 2 exports every function from it into a separate
# reference (default ps4_settled.sqlite) with the normal resumable driver. The work copy and canonical database
# are not touched. Create the derived copy first: cp -c db/eboot_work.i64 db/derived_settled.i64
# usage: src/tools/enrich/two_pass.sh
set -u
E=/Users/Adam/Documents/pes2021/private-reference/enrichment
W=$(cd "$(dirname "$0")" && pwd)
export IDADIR="/Applications/IDA Professional 9.5.app/Contents/MacOS" IDAUSR="$E/idausr"
D=$E/db/derived_settled.i64
OUT=${ENRICH_REF:-$E/ps4_settled.sqlite}
for run in 1 2 3 4 5 6 7 8; do
  f=$(memory_pressure | awk -F': ' '/free percentage/ {gsub("%","",$2); print $2}')
  if [ "$f" -lt 35 ]; then echo "$(date +%T) low memory $f%, stop" >>"$E/settle.log"; exit 2; fi
  timeout 3600 ~/Applications/ida-mcp/venv/bin/python "$W/ps4_export.py" settle "$D" "$E/ps4_ref.sqlite" \
    --max-seconds 3000 >>"$E/settle.log" 2>&1
  rc=$?
  echo "$(date +%T) settle run $run exit $rc" >>"$E/settle.log"
  [ $rc -eq 0 ] && break
done
ENRICH_DB=$D ENRICH_REF=$OUT ENRICH_LOG=$E/export_settled.log timeout 14400 "$W/run_export.sh" decompile
echo "$(date +%T) two-pass done" >>"$E/settle.log"
