#!/bin/sh
# The only way probe files reach the VM (user decision "Session 139 closure", 2026-12-20: the cdb lint is a mandatory
# pre-execution gate). Lints every top-level *.txt of <dir> with cdb_lint.py and copies nothing on any finding; then copies
# the top-level .txt / .cmd / .ps1 files, one scp per file, to the VM probe folder.
#
# usage: src/tools/vm/push_probe.sh [--new-only] <dir>
#   Refuses while cdb.exe runs on the VM (a running probe may read the files). --new-only allows a push while cdb runs
#   only when none of the files exists on the VM yet (the rescue-script case; never overwrite a file a probe reads).
# env: PES_VM (user@host, as vm.sh), PES_VM_PROBE_DIR (default C:/games/PES2021/probe6)
set -eu
here=$(cd "$(dirname "$0")" && pwd)
new_only=0
if [ "${1:-}" = "--new-only" ]; then new_only=1; shift; fi
[ $# -eq 1 ] && [ -d "$1" ] || { echo "usage: $0 [--new-only] <dir>" >&2; exit 2; }
dir=$1
dest=${PES_VM_PROBE_DIR:-C:/games/PES2021/probe6}
host=${PES_VM:-unraid@100.88.38.86}
vm="$here/../vm.sh"

python3 -I "$here/cdb_lint.py" "$dir" || { echo "push_probe: lint failed, nothing copied" >&2; exit 1; }

files=$(find "$dir" -maxdepth 1 -type f \( -name '*.txt' -o -name '*.cmd' -o -name '*.ps1' \) | sort)
[ -n "$files" ] || { echo "push_probe: no .txt / .cmd / .ps1 files in $dir" >&2; exit 2; }

if "$vm" 'tasklist /fi "imagename eq cdb.exe" /nh' | grep -qi '^cdb\.exe'; then
  [ $new_only -eq 1 ] || { echo "push_probe: cdb.exe runs on the VM; refusing (use --new-only for new file names)" >&2; exit 1; }
  for f in $files; do
    win=$(printf '%s/%s' "$dest" "$(basename "$f")" | tr / '\\')
    if "$vm" "if exist \"$win\" (echo EXISTS)" | grep -q EXISTS; then
      echo "push_probe: $win exists and cdb runs; refusing to overwrite" >&2; exit 1
    fi
  done
fi

for f in $files; do
  scp -q -i "$HOME/.ssh/pesrecomp_vm" -o IdentitiesOnly=yes -o BatchMode=yes -o ConnectTimeout=20 \
    -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR \
    "$f" "$host:$dest/$(basename "$f")"
  echo "push_probe: copied $(basename "$f")"
done
