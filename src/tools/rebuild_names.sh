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
echo "1/6 seed_db";            "$PY" -I src/tools/seed_db.py "$PES_EXE" "$PESRECOMP" db/functions.sqlite > logs/seed_db.log
echo "2/6 classify_relocated"; "$PY" -I src/tools/classify_relocated.py "$PES_EXE" "$PESRECOMP/tools" db/functions.sqlite db/relocated_ordinary.tsv > logs/classify_relocated.log; grep "^relocated_body" logs/classify_relocated.log
echo "3/6 signatures";         "$PY" -I src/tools/sigs.py make "$PES_EXE" "$PESRECOMP" db/functions.sqlite | tee logs/sigs.log | head -1
echo "4/6 ghidra names";       "$PY" src/tools/ghidra_apply_names.py "$PESRECOMP" > logs/ghidra_apply.log 2>&1 || { tail -5 logs/ghidra_apply.log; exit 1; }
grep '^{' logs/ghidra_apply.log
echo "5/6 coverage";           python3 -I src/tools/check_names.py
echo "port status (guide 10.5):"
sqlite3 db/functions.sqlite "select '  '||port_status||': '||count(*) from functions where name is not null group by port_status"
# 6: the enriched PS4 reference follows the seeds (user decision 2026-12-14, guide 18.13 step 8): incremental refresh, no public export.
# Reads db/seeds/ps4 and db/functions.sqlite read-only, writes only private-reference/enrichment. A failure is reported, not fatal.
if [ -x ~/Applications/enrich-venv/bin/python ] && [ -f private-reference/enrichment/ps4_work.sqlite ]; then
  echo "6/6 ps4 reference refresh"
  timeout 1800 bash src/tools/enrich/refresh.sh --no-export > logs/ps4ref_refresh.log 2>&1 && grep '^refresh:' logs/ps4ref_refresh.log \
    || echo "6/6 ps4 reference refresh FAILED (logs/ps4ref_refresh.log); names are rebuilt, the reference is stale"
else
  echo "6/6 ps4 reference refresh skipped (enrich venv or private-reference/enrichment/ps4_work.sqlite absent)"
fi
