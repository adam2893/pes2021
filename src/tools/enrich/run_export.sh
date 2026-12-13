#!/bin/bash
# Resumable driver for ps4_export.py (docs/enrichment/README.md). Runs the inventory if missing, then decompile runs
# of at most 50 minutes each until every function has a dec row. A crash or hang (per-run timeout) is recorded by the
# next run through the .inflight file. Before each run it waits while system free memory is under 35 % (CLAUDE.md:
# second heavy job only at >= 40 %, stop below 25 %) and stops when free disk falls under 5 GB.
# usage: src/tools/enrich/run_export.sh [inventory|decompile|all|retry]
set -u
REPO=$(cd "$(dirname "$0")/../../.." && pwd)
E=${ENRICH_DIR:-/Users/Adam/Documents/pes2021/private-reference/enrichment}
export IDADIR="/Applications/IDA Professional 9.5.app/Contents/MacOS" IDAUSR="$E/idausr"
PY=~/Applications/ida-mcp/venv/bin/python
DB="${ENRICH_DB:-$E/db/eboot_work.i64}"; REF="${ENRICH_REF:-$E/ps4_ref.sqlite}"; LOG="${ENRICH_LOG:-$E/export.log}"
mode=${1:-all}
# retry: one more attempt for fail/timeout/crash rows, WATCHDOG seconds per function (default 600; normal runs 150)
EXTRA=""
if [ "$mode" = retry ]; then EXTRA="--retry-failed 2"; WATCHDOG=${WATCHDOG:-600}; export ENRICH_FUNC_TIMEOUT=$WATCHDOG; mode=decompile; fi

free_pct() { memory_pressure | awk -F': ' '/free percentage/ {gsub("%","",$2); print $2}'; }
free_gb() { df -g / | awk 'NR==2 {print $4}'; }
# A killed IDA process leaves the unpacked components (.id0 .id1 .id2 .nam .til) next to the .i64; the next open
# would resume from them. Remove them so every run starts from the packed copy (whose hash stays canonical).
clean() { for x in id0 id1 id2 nam til; do rm -f "${DB%.i64}.$x"; done; }
gate() {
  for _ in $(seq 1 120); do
    [ "$(free_gb)" -lt 5 ] && { echo "$(date +%T) stop: disk under 5 GB" >>"$LOG"; exit 2; }
    [ "$(free_pct)" -ge 35 ] && return 0
    echo "$(date +%T) waiting: memory free $(free_pct)%" >>"$LOG"; sleep 60
  done
  echo "$(date +%T) stop: memory stayed low for 2 h" >>"$LOG"; exit 2
}

if [ "$mode" != decompile ]; then
  gate; clean
  echo "$(date +%T) inventory start" >>"$LOG"
  timeout 10800 "$PY" "$REPO/src/tools/enrich/ps4_export.py" inventory "$DB" "$REF" >>"$LOG" 2>&1
  echo "$(date +%T) inventory exit $?" >>"$LOG"
fi
[ "$mode" = inventory ] && exit 0
for run in $(seq 1 300); do
  gate; clean
  timeout 3300 "$PY" "$REPO/src/tools/enrich/ps4_export.py" decompile "$DB" "$REF" --max-seconds 3000 $EXTRA >>"$LOG" 2>&1 &
  pid=$!
  # External watchdog: the exporter's own one needs the GIL, which a long Hex-Rays call may hold.
  while kill -0 $pid 2>/dev/null; do
    sleep 10
    f="$REF.inflight"
    if [ -f "$f" ] && [ $(( $(date +%s) - $(stat -f %m "$f") )) -gt "${WATCHDOG:-150}" ] && ! grep -q timeout "$f"; then
      echo "$(cat "$f") timeout" >"$f"
      pkill -9 -P $pid; kill -9 $pid 2>/dev/null
      echo "$(date +%T) watchdog killed run at $(cut -d' ' -f1 "$f")" >>"$LOG"
    fi
  done
  wait $pid
  rc=$?
  echo "$(date +%T) decompile run $run exit $rc" >>"$LOG"
  [ $rc -eq 0 ] && exit 0
  [ $rc -eq 1 ] && { echo "$(date +%T) stop: exporter refused or failed to start" >>"$LOG"; exit 1; }
done
echo "$(date +%T) stop: 300 runs without finishing" >>"$LOG"; exit 1
