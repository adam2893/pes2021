#!/bin/sh
# Rebuild everything derived from the name seeds, in order. Run after editing db/seeds/.
# usage: src/tools/rebuild_names.sh            (env PESRECOMP and PES_EXE override the defaults)
# Heavy steps (signature scan ~45 s, Ghidra JVM 5g) run one after another, never in parallel.
set -eu
cd "$(dirname "$0")/../.."
# A gate run holds this lock (private-reference/remediation/gates.sh): rebuilding the db mid-run makes names_cover_findings read a different
# db than the run started with (session 120, user decision 2026-12-12). Wait for the gate run to end; never delete the lock of a live run.
LOCK=/Users/Adam/Documents/pes2021/private-reference/remediation/.gate_lock
if [ -f "$LOCK" ]; then echo "rebuild_names: gate run in progress ($(cat "$LOCK")); refused"; exit 4; fi
PESRECOMP="${PESRECOMP:-/Users/Adam/Documents/deepseek-harness/default-workspace/pesrecomp}"
PES_EXE="${PES_EXE:-eFootball-PES-2021/eFootball PES 2021/PES2021.exe}"
PY="$PESRECOMP/.venv/bin/python"
mkdir -p logs
echo "1/5 seed_db";            "$PY" -I src/tools/seed_db.py "$PES_EXE" "$PESRECOMP" db/functions.sqlite > logs/seed_db.log
echo "2/5 classify_relocated"; "$PY" -I src/tools/classify_relocated.py "$PES_EXE" "$PESRECOMP/tools" db/functions.sqlite db/relocated_ordinary.tsv > logs/classify_relocated.log; grep "^relocated_body" logs/classify_relocated.log
echo "3/5 signatures";         "$PY" -I src/tools/sigs.py make "$PES_EXE" "$PESRECOMP" db/functions.sqlite | tee logs/sigs.log | head -1
echo "4/5 ghidra names";       "$PY" src/tools/ghidra_apply_names.py "$PESRECOMP" > logs/ghidra_apply.log 2>&1 || { tail -5 logs/ghidra_apply.log; exit 1; }
grep '^{' logs/ghidra_apply.log
echo "5/5 coverage";           python3 -I src/tools/check_names.py
echo "port status (guide 10.5):"
sqlite3 db/functions.sqlite "select '  '||port_status||': '||count(*) from functions where name is not null group by port_status"
