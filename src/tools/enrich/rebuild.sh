#!/bin/bash
# From-scratch rebuild of the PS4 enrichment reference: ps4_work.sqlite (writers), win_ref.sqlite, ps4_ref.sqlite (readers).
# The three databases are excluded from the Gitea backup as regenerable; this script is the regeneration recipe.
#
# usage: src/tools/enrich/rebuild.sh ida       IDA stages: PS4 inventory + decompile, two-pass settle, indirect refs,
#                                              Windows inventory + indirect refs (heavy: one IDA process at a time)
#        src/tools/enrich/rebuild.sh derived   everything computed from the exported tables plus the curated inputs
#        src/tools/enrich/rebuild.sh all       both, in order
# Overrides: E (enrichment dir), WORK (work db; default $E/ps4_work.sqlite), WIN (default $E/win_ref.sqlite),
#            OUT_REF (published copy; default $E/ps4_ref.sqlite), OUT (clusters / subsystems / me / leads output dirs;
#            default $E), ELF (decrypted eboot), NO_EXPORT=1 (skip the public dashboard export).
#
# Needs: IDA Professional 9.5 (idalib) and the ida-mcp venv (~/Applications/ida-mcp/venv) for the IDA stages; the enrich
# venv (~/Applications/enrich-venv) for the index and matcher; the canonical PS4 database
# private-reference/ps4/ida-native/eboot.i64 (sha256 9b1082d3...) and the Windows database
# private-reference/ida-bench/db/native.i64; the pinned PES2021.exe; private-reference/rtti/vtables.tsv; the ELF
# private-reference/ps4/eboot.elf (default path of the ELF readers); db/seeds/ps4 and FINDINGS / notes (mapscan);
# curated inputs in $E/curated (curated.py export), $E/findings/*.tsv and the frozen benchmarks in $E/bench.
# Runtime measured on the M1 16 GB Mac (README 10-12): PS4 inventory 93 s, decompile ~1 h 25 min, settle pass ~57 min,
# settled re-export ~1 h 30 min, Windows inventory 125 s, indirect refs a few minutes each; derived stage ~25 min
# (matcher 30-45 s per run, bench_eval ~2 min, class passes ~10 min). Decompiler text is not byte-identical between
# runs (README 11-12: decompile order changes guessed prototypes); counts are expected to agree, individual pseudocode not.
set -eu
REPO=$(cd "$(dirname "$0")/../../.." && pwd)
W=$REPO/src/tools/enrich
E=${E:-/Users/Adam/Documents/pes2021/private-reference/enrichment}
PR=$(dirname "$E")
WORK=${WORK:-$E/ps4_work.sqlite}; WIN=${WIN:-$E/win_ref.sqlite}; OUT_REF=${OUT_REF:-$E/ps4_ref.sqlite}; OUT=${OUT:-$E}
# decrypted PS4 ELF (sha256 d71d00c1...); NOT in private-reference: back it up before relying on this default
ELF=${ELF:-/Users/Adam/Documents/deepseek-harness/default-workspace/pesrecomp/out/ps4/eboot.elf}
PY=~/Applications/enrich-venv/bin/python; IPY=~/Applications/ida-mcp/venv/bin/python
EXE="/Users/Adam/Documents/pes2021/eFootball-PES-2021/eFootball PES 2021/PES2021.exe"; RTTI=$PR/rtti/vtables.tsv
export IDADIR="/Applications/IDA Professional 9.5.app/Contents/MacOS" IDAUSR="$E/idausr"
log() { echo "$(date +%T) rebuild: $*"; }

ida_stage() {
  mkdir -p "$E/db"
  [ -f "$E/db/eboot_work.i64" ] || cp -c "$PR/ps4/ida-native/eboot.i64" "$E/db/eboot_work.i64"
  log "PS4 inventory + decompile (resumable)"
  ENRICH_REF=$WORK "$W/run_export.sh" all
  ENRICH_REF=$WORK "$W/run_export.sh" retry
  log "two-pass settle and re-export, then swap the settled text in (pass 1 kept as dec_pass1)"
  [ -f "$E/db/derived_settled.i64" ] || cp -c "$E/db/eboot_work.i64" "$E/db/derived_settled.i64"
  "$W/two_pass.sh"
  python3 "$W/settled_compare.py" "$WORK" "$E/ps4_settled.sqlite" --swap
  log "PS4 indirect references"
  timeout 3600 "$IPY" "$W/indirect_refs.py" "$E/db/eboot_work.i64" "$WORK"
  log "Windows inventory + indirect references"
  [ -f "$E/db/win_work.i64" ] || cp -c "$PR/ida-bench/db/native.i64" "$E/db/win_work.i64"
  timeout 3600 "$IPY" "$W/ps4_export.py" inventory "$E/db/win_work.i64" "$WIN" --platform win
  timeout 3600 "$IPY" "$W/indirect_refs.py" "$E/db/win_work.i64" "$WIN" --platform win
}

derived_stage() {
  log "boundary audit, relocation marks, index (known identities from db/seeds/ps4)"
  "$PY" "$W/fde_check.py" "$WORK" "$ELF"
  "$PY" "$W/reloc_mark.py" "$WORK" "$ELF"
  "$PY" "$W/build_index.py" "$WORK"
  log "vtables, value tables, structure families"
  "$PY" "$W/vtables.py" "$WORK" "$ELF"
  "$PY" "$W/tables.py" "$WORK" "$WIN"
  "$PY" "$W/structs.py" "$WORK"
  log "curated inputs (reviews, anchors, suggestions, measurements) and notes pairs"
  python3 -I "$W/curated.py" import "$WORK" "$E/curated"
  python3 "$W/mapscan.py" "$WORK" --write
  log "matcher, clusters, subsystems, match-engine index"
  "$PY" "$W/match.py" "$WORK" "$WIN" --write --rounds 10 | tail -3
  mkdir -p "$OUT/clusters" "$OUT/subsystems" "$OUT/me" "$OUT/leads"
  "$PY" "$W/clusters.py" "$WORK" "$OUT/clusters"
  "$PY" "$W/subsystems.py" "$WORK" "$OUT/subsystems"
  "$PY" "$W/me_catalogue.py" "$WORK" "$OUT/me"   # me_area first: me_arch reads it
  "$PY" "$W/me_arch.py" "$WORK" "$OUT/me"
  "$PY" "$W/me_entities.py" "$WORK" "$OUT/me"
  log "findings, RTTI class map, virtual-slot pairs, class structure and layouts, benchmark evaluation"
  python3 -I "$W/findings.py" "$WORK" "$E/findings"
  python3 -I "$W/rtti_map.py" "$WORK" "$WIN" "$EXE" "$RTTI"
  python3 -I "$W/vslot.py" "$WORK" "$WIN" "$EXE" "$RTTI" | head -1
  python3 -I "$W/class_struct.py" "$WORK" "$EXE" "$RTTI"
  python3 -I "$W/class_layout.py" "$WORK" "$WIN" "$E/bench/b4_v1/b4_pairs.tsv"
  python3 -I "$W/bench_eval.py" "$WORK" "$WIN" "$EXE" "$RTTI" "$E/bench"
  log "publish"
  python3 "$W/publish.py" "$WORK" "$OUT_REF"
  if [ "${NO_EXPORT:-0}" != 1 ]; then
    python3 -I "$W/win_ctor_leads.py" "$OUT_REF" "$WIN" "$REPO/db/functions.sqlite" "$OUT/leads/win_ctor_leads.tsv"
    python3 -I "$W/dashboard_export.py" "$OUT_REF" "$WIN" "$REPO/db/functions.sqlite" \
      "$REPO/docs/enrichment/dashboard_history.json" "$REPO/docs/ps4-eboot.json"
  fi
  log "counts"
  sqlite3 -readonly "$OUT_REF" "select 'accepted pairs', count(*) from xmatch where status in ('project-pair','reviewed-anchor','string-anchor','auto-strong','vslot-strong')" \
    "select 'mapped classes', count(*) from class_info" "select 'fields', count(*) from class_field" \
    "select 'reviewed anchors (same)', count(*) from anchor_reviewed where verdict='same'" "select 'functions', count(*) from func"
}

case "${1:-}" in
  ida) ida_stage ;;
  derived) derived_stage ;;
  all) ida_stage; derived_stage ;;
  *) sed -n 2,13p "$0"; exit 2 ;;
esac
