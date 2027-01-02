#!/bin/sh
# Back up local-only material to the user's own Gitea on Unraid, over Tailscale (CLAUDE.md "Private backup").
#   private-reference/  -> nested repo, only remote "gitea" = $PR_URL
#   local extras        -> repo with git-dir $EX_GITDIR, work tree $ROOT: every untracked or ignored file of the
#                          parent repo except game installs, build output, agent worktrees and caches.
#   Claude memory       -> copied into private-reference/backup-meta/claude-memory (it lives outside $ROOT).
# Never touches the parent repo or its GitHub remote. Large files go to Gitea's own LFS store.
# After a complete backup, large working files are made to share disk blocks with their LFS objects (privref_share.py;
# docs/storage-plan.md). A failed or incomplete backup stops the script before that step.
# "tools" is the small backup between two daily ones: scripts, sources, notes and tables of private-reference up to 1 MB each.
# usage: src/tools/privref_backup.sh [init|backup|tools|share|check]   (default backup; launchd runs it daily, and "tools" with checkpoint.py)
set -eu
set -o pipefail
export PATH="/usr/local/bin:/opt/homebrew/bin:/usr/bin:/bin:$PATH"

ROOT=$(cd "$(git -C "$(dirname "$0")" rev-parse --path-format=absolute --git-common-dir)/.." && pwd)   # the main checkout, also from a worktree
GITEA=http://100.79.94.128:3781/wadzywoo
PR_DIR=$ROOT/private-reference
PR_URL=$GITEA/pes2021-private-reference.git
EX_GITDIR=$HOME/Documents/pes2021-local-extras.git
EX_URL=$GITEA/pes2021-local-extras.git
MEMORY=.claude/projects/-Users-Adam-Documents-pes2021/memory
# Parent-repo untracked files that are not backed up: game installs (reinstallable), build output, agent worktrees (branches
# live on GitHub), caches, the regenerated db, per-machine settings, this script's lock, OS and Python junk.
EX_SKIP='^(private-reference/|eFootball-PES-2021/|PES2020 voices38/|Pro Evolution Soccer 2015/|build|\.claude/|\.cache/|db/functions\.sqlite$)|(^|/)(\.DS_Store$|__pycache__/|[^/]*\.pyc$)'
SMALL='\.(py|sh|zsh|ps1|cmd|bat|cdb|js|cpp|cc|c|h|hpp|cmake|mk|sql|md|txt|tsv|csv|json|patch|diff|idc|plist|swift)$'   # what "tools" takes
LFS_ATTR='filter=lfs diff=lfs merge=lfs -text'
BIG=10485760   # files above 10 MB always go to LFS
LOG=$ROOT/logs/privref_backup.log

die() { echo "privref_backup: $*" >&2; exit 1; }
pr() { git -C "$PR_DIR" "$@"; }
ex() { (cd "$ROOT" && git --git-dir="$EX_GITDIR" --literal-pathspecs "$@"); }

# Refuse to run unless the repo's only remote is "gitea" with exactly the expected URL.
check_remote() {  # $1 = git function, $2 = expected URL
  [ "$($1 remote)" = gitea ] || die "remotes are '$($1 remote | tr '\n' ' ')', expected only gitea"
  [ "$($1 remote get-url gitea)" = "$2" ] || die "gitea url is $($1 remote get-url gitea), expected $2"
  [ "$($1 remote get-url --push --all gitea)" = "$2" ] || die "gitea push url differs from $2"
  if $1 config --get-regexp 'url|lfs' | grep -qi github; then die "a github url is configured"; fi
}

# The parent repo must keep ignoring private-reference and must track none of it.
check_parent() {
  git -C "$ROOT" check-ignore -q private-reference/ || die "parent .gitignore no longer ignores private-reference/"
  [ -z "$(git -C "$ROOT" ls-files private-reference)" ] || die "parent repo tracks files under private-reference/"
}

check_all() {
  check_parent
  [ -d "$PR_DIR/.git" ] && [ -d "$EX_GITDIR" ] || die "backup repos missing (run init)"
  check_remote pr "$PR_URL"
  check_remote ex "$EX_URL"
}

# pre-push hook: refuse any URL but the expected one, then hand over to git-lfs.
write_hook() {  # $1 = hooks dir, $2 = expected URL
  cat > "$1/pre-push" <<EOF
#!/bin/sh
# Written by src/tools/privref_backup.sh init. Pushes go only to the user's own Gitea.
[ "\$2" = "$2" ] || { echo "pre-push: refusing to push to \$2 (only $2)" >&2; exit 1; }
command -v git-lfs >/dev/null 2>&1 || { echo "pre-push: git-lfs missing, large files would not upload" >&2; exit 2; }
exec git lfs pre-push "\$@"
EOF
  chmod +x "$1/pre-push"
}

init() {
  check_parent
  if [ ! -d "$PR_DIR/.git" ]; then
    pr init -q -b main
    pr remote add gitea "$PR_URL"
  fi
  (cd "$PR_DIR" && git lfs install --local --force >/dev/null)
  pr config lfs.pruneremotetocheck gitea   # "git lfs prune" otherwise looks for a remote named origin
  write_hook "$PR_DIR/.git/hooks" "$PR_URL"
  if [ ! -d "$EX_GITDIR" ]; then
    git init -q --bare -b main "$EX_GITDIR"
    ex config core.bare false
    ex config core.worktree "$ROOT"
    ex config status.showUntrackedFiles no
    ex remote add gitea "$EX_URL"
    printf '.DS_Store\n__pycache__/\n*.pyc\n' >> "$EX_GITDIR/info/exclude"
    for p in pdf cpk zip rar 7z exe dll bin dat png dds ftex fpk fpkd fmdl wem sbp ogg mp4; do
      echo "*.$p $LFS_ATTR"; done >> "$EX_GITDIR/info/attributes"
  fi
  (cd "$ROOT" && GIT_DIR="$EX_GITDIR" git lfs install --local --force >/dev/null)
  write_hook "$EX_GITDIR/hooks" "$EX_URL"
  check_all
}

staged() { $1 diff --cached --name-only --diff-filter=AM -z | tr '\0' '\n'; }
is_lfs() { [ "$($1 check-attr filter -- "$2" | sed 's/.*: //')" = lfs ]; }

add_rule() {  # $1 = git function, $2 = attributes file, $3 = file
  echo "/$(printf '%s' "$3" | sed 's/\([][*?\\]\)/\\\1/g; s/ /[[:space:]]/g') $LFS_ATTR" >> "$2"
  is_lfs $1 "$3" || die "could not put $3 in LFS"
  echo "LFS rule added for $3"
}

# Rules for big files before they are staged (names on stdin, one per line, relative to the work tree root). Staged first
# and ruled afterwards, each would leave a full plain copy in .git/objects that no commit uses (10 GB on 1 January 2027).
lfs_ahead() {  # $1 = git function, $2 = attributes file
  top=$($1 rev-parse --show-toplevel)
  (cd "$top" && tr '\n' '\0' | xargs -0 stat -f '%z %N' 2>/dev/null || true) | awk -v big="$BIG" '$1 > big { sub(/^[0-9]+ /, ""); print }' |
  while IFS= read -r f; do is_lfs $1 "$f" || add_rule $1 "$2" "$f"; done
}

# Any staged file over 10 MB that is still not in LFS gets its rule here and is re-staged.
# Then fail closed: nothing over 10 MB may be committed as a plain git blob.
lfs_big() {  # $1 = git function, $2 = attributes file (patterns relative to the work tree root)
  top=$($1 rev-parse --show-toplevel)
  staged $1 | while IFS= read -r f; do
    [ "$(stat -f %z "$top/$f")" -gt "$BIG" ] && ! is_lfs $1 "$f" || continue
    add_rule $1 "$2" "$f"
    $1 rm -q --cached -- "$f"; $1 add -f -- "$f"
  done
  staged $1 | while IFS= read -r f; do
    [ "$(stat -f %z "$top/$f")" -le "$BIG" ] || is_lfs $1 "$f" || die "$f is over 10 MB and not in LFS"
  done
}

commit_push() {  # $1 = git function, $2 = label
  [ -z "$($1 ls-files -s | awk '$1 == 160000')" ] || die "$2: nested repository (gitlink) staged; bundle it instead"
  if $1 rev-parse -q --verify HEAD >/dev/null && $1 diff --cached --quiet; then
    echo "$2: no changes"
  else
    $1 commit -q -m "backup $(date '+%Y-%m-%d %H:%M')"
    echo "$2: committed $($1 rev-parse --short HEAD)"
  fi
  $1 push gitea main
  [ "$($1 rev-parse HEAD)" = "$($1 ls-remote gitea refs/heads/main | cut -f1)" ] || die "$2: remote main differs after push"
  echo "$2: pushed, remote main = $($1 rev-parse --short HEAD)"
}

backup() {
  check_all
  # -f: these files are ignored by the parent's .gitignore, which this work tree shares.
  extras() { git -C "$ROOT" ls-files -o -z | tr '\0' '\n' | grep -Ev "$EX_SKIP"; }
  extras | lfs_ahead ex "$EX_GITDIR/info/attributes"
  extras | tr '\n' '\0' | ex add -f --pathspec-from-file=- --pathspec-file-nul
  lfs_big ex "$EX_GITDIR/info/attributes"
  commit_push ex extras

  # info/attributes is not versioned; keep a copy so the extras restore knows its LFS rules.
  mkdir -p "$PR_DIR/backup-meta/claude-memory"
  cp "$EX_GITDIR/info/attributes" "$PR_DIR/backup-meta/extras.attributes"
  rsync -a "$HOME/$MEMORY/" "$PR_DIR/backup-meta/claude-memory/"
  pr ls-files -o -m --exclude-standard -z | tr '\0' '\n' | lfs_ahead pr "$PR_DIR/.gitattributes"
  pr add -A
  lfs_big pr "$PR_DIR/.gitattributes"
  pr add .gitattributes
  commit_push pr private-reference
}

tools() {
  check_all
  mkdir -p "$PR_DIR/backup-meta/claude-memory"
  rsync -a "$HOME/$MEMORY/" "$PR_DIR/backup-meta/claude-memory/"
  (cd "$PR_DIR" && git ls-files -o -m --exclude-standard -z | tr '\0' '\n' | grep -E "$SMALL" | tr '\n' '\0' | xargs -0 stat -f '%z %N' 2>/dev/null || true) |
    awk '$1 <= 1048576 { sub(/^[0-9]+ /, ""); print }' | tr '\n' '\0' | git -C "$PR_DIR" --literal-pathspecs add --pathspec-from-file=- --pathspec-file-nul
  commit_push pr private-reference
  echo "tools: $(pr ls-files -o -m --exclude-standard | wc -l | tr -d " ") other files wait for the daily backup"
}

share() {
  check_all
  [ "$(pr rev-parse HEAD)" = "$(pr ls-remote gitea refs/heads/main | cut -f1)" ] || die "share: the last backup is not on the server"
  python3 -I "$ROOT/src/tools/privref_share.py" --self-test >/dev/null || die "share: self-test failed, no file touched"
  python3 -I "$ROOT/src/tools/privref_share.py" --apply "$PR_DIR"
}

[ "${1:-}" = _run ] && { backup; share; exit; }
[ "${1:-}" = _share ] && { share; exit; }
[ "${1:-}" = _tools ] && { tools; exit; }
mkdir -p "$ROOT/logs"
lock=$ROOT/logs/privref_backup.lock
mkdir "$lock" 2>/dev/null || { [ "${1:-}" != tools ] || { echo "tools: another backup runs, next time"; exit 0; }; die "another run holds $lock"; }
trap 'rmdir "$lock"' EXIT
case "${1:-backup}" in
  init) init ;;
  check) check_all; echo "privref_backup: remotes and separation OK" ;;
  tools) { echo "== $(date) tools"; timeout 30m "$0" _tools; } 2>&1 | tee -a "$LOG" ;;
  share) { echo "== $(date) share"; timeout 2h "$0" _share; } 2>&1 | tee -a "$LOG" ;;
  backup) { echo "== $(date)"; timeout 8h "$0" _run; } 2>&1 | tee -a "$LOG" ;;
  *) die "usage: $0 [init|backup|tools|share|check]" ;;
esac
