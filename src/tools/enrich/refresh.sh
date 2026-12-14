#!/bin/bash
# Stage J: incremental refresh of the PS4 reference after the main project changes (new seeds, names, notes).
# Cheap steps only (no IDA): re-import db/seeds/ps4 and notes pairs, re-index new pseudocode rows, and re-run the
# matcher and clusters when the anchor inputs changed (hash of db/seeds/ps4, the names db and known_notes).
# The matcher seeds itself from project pairs, so a new confirmed/probable mapping propagates to its neighbours on
# the next run. New types or functions in IDA need a re-export of the affected functions (ps4_export.py on the
# derived copy) first; that is a heavy step and is not done here.
# usage: src/tools/enrich/refresh.sh [--force] [--no-export]
#   --no-export: skip the public dashboard export (docs/ps4-eboot.json, a tracked file); rebuild_names.sh uses it so the
#   reference follows new seeds automatically while the export stays a deliberate step of the enrichment branch.
set -eu
FORCE=; EXPORT=1
for a in "$@"; do case "$a" in --force) FORCE=1 ;; --no-export) EXPORT= ;; *) echo "refresh: unknown option $a" >&2; exit 2 ;; esac; done
WT=$(cd "$(dirname "$0")/../../.." && pwd)
E=/Users/Adam/Documents/pes2021/private-reference/enrichment
REF=$E/ps4_work.sqlite; WIN=$E/win_ref.sqlite  # writers use the work db; readers get publish.py snapshots
PY=~/Applications/enrich-venv/bin/python
STAMP=$E/refresh.stamp
"$PY" "$WT/src/tools/enrich/build_index.py" "$REF" --only-new
python3 "$WT/src/tools/enrich/mapscan.py" "$REF" --write
h=$( { cat /Users/Adam/Documents/pes2021/db/seeds/ps4/*.tsv; sqlite3 -readonly "$REF" "select * from known_notes order by 1,2"; sqlite3 -readonly "$REF" "select win_ea, ps4_ea, verdict from anchor_reviewed order by 1,2,3" 2>/dev/null;
       sqlite3 -readonly /Users/Adam/Documents/pes2021/db/functions.sqlite "select pc_addr, name from functions where name is not null order by 1"; } | shasum -a 256 | cut -c1-16)
if [ -n "$FORCE" ] || [ ! -f "$STAMP" ] || [ "$(cat "$STAMP")" != "$h" ]; then
  "$PY" "$WT/src/tools/enrich/match.py" "$REF" "$WIN" --write --rounds 10 | tail -3
  "$PY" "$WT/src/tools/enrich/clusters.py" "$REF" "$E/clusters"
  "$PY" "$WT/src/tools/enrich/subsystems.py" "$REF" "$E/subsystems"
  echo "$h" >"$STAMP"
  echo "refresh: anchors changed, matcher and clusters re-run ($h)"
else
  echo "refresh: anchor inputs unchanged ($h), matcher not re-run"
fi
# Curated findings, RTTI class map and vslot pairs: every run (seconds; vslot rows must follow the matcher, which
# rewrites xmatch).
EXE="/Users/Adam/Documents/pes2021/eFootball-PES-2021/eFootball PES 2021/PES2021.exe"
RTTI=/Users/Adam/Documents/pes2021/private-reference/rtti/vtables.tsv
python3 -I "$WT/src/tools/enrich/findings.py" "$REF" "$E/findings"
python3 -I "$WT/src/tools/enrich/rtti_map.py" "$REF" "$WIN" "$EXE" "$RTTI"
python3 -I "$WT/src/tools/enrich/vslot.py" "$REF" "$WIN" "$EXE" "$RTTI" | head -1
python3 -I "$WT/src/tools/enrich/class_struct.py" "$REF" "$EXE" "$RTTI"
python3 -I "$WT/src/tools/enrich/class_layout.py" "$REF" "$WIN" "$E/bench/b4_v1/b4_pairs.tsv"
python3 -I "$WT/src/tools/enrich/bench_eval.py" "$REF" "$WIN" "$EXE" "$RTTI" "$E/bench"
python3 "$WT/src/tools/enrich/publish.py" "$REF" "$E/ps4_ref.sqlite"
# derived outputs from the published snapshot: constructor leads and the public dashboard export (commit the latter)
MAIN_DB=/Users/Adam/Documents/pes2021/db/functions.sqlite
python3 -I "$WT/src/tools/enrich/win_ctor_leads.py" "$E/ps4_ref.sqlite" "$WIN" "$MAIN_DB" "$E/leads/win_ctor_leads.tsv"
[ -z "$EXPORT" ] || python3 -I "$WT/src/tools/enrich/dashboard_export.py" "$E/ps4_ref.sqlite" "$WIN" "$MAIN_DB" \
  "$WT/docs/enrichment/dashboard_history.json" "$WT/docs/ps4-eboot.json"
