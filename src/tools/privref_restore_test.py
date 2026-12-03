#!/usr/bin/env python3
"""Restore test for the Gitea backups (CLAUDE.md "Private backup").

usage: python3 -I src/tools/privref_restore_test.py [N=20]
Clones both backup repos into ~/Documents/pes2021-restore-test (must not exist), then checks the restored files against what the
local backup repos committed at the same commit:
  - every plain file: git blob hash of the restored file == the local commit's blob;
  - LFS files: the largest one plus N at random are pulled; sha256 of the restored file == the local pointer's oid.
Every mismatch is printed; exit 1 on any. The full LFS set's presence on the server is checked by privref_lfs_progress.py.
"""
import hashlib, json, os, random, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GITEA = "http://100.79.94.128:3781/wadzywoo"
SCRATCH = os.path.expanduser("~/Documents/pes2021-restore-test")
N = int(sys.argv[1]) if len(sys.argv) > 1 else 20


def git(*a, **kw):
    return subprocess.check_output(["git", *a], **kw)


def check(name, repo, local_git):
    dst = os.path.join(SCRATCH, name)
    git("clone", "-q", "%s/%s.git" % (GITEA, repo), dst, env=dict(os.environ, GIT_LFS_SKIP_SMUDGE="1"))
    if name == "extras":
        shutil.copy(os.path.join(ROOT, "private-reference/backup-meta/extras.attributes"), os.path.join(dst, ".git/info/attributes"))
    head = git("-C", dst, "rev-parse", "HEAD", text=True).strip()
    local_head = git(*local_git, "rev-parse", "HEAD", text=True).strip()
    if head != local_head:
        print("%s: remote HEAD %s != local %s (comparing against the remote commit)" % (name, head[:7], local_head[:7]))
    lfs = {f["name"]: f for f in json.loads(git("-C", dst, "lfs", "ls-files", "--json", text=True)).get("files", [])}
    # local committed blobs at that commit
    blobs = {}
    for rec in git(*local_git, "ls-tree", "-r", "-z", head).split(b"\0"):
        if rec:
            meta, path = rec.split(b"\t", 1)
            blobs[path.decode()] = meta.split()[2].decode()
    bad = same = total = 0
    for path, blob in blobs.items():
        if path in lfs:
            continue
        total += 1
        # with the restored repo's attributes applied, as `git add` would (a folder's own eol rules convert on checkout)
        got = git("-C", dst, "hash-object", "--", path, text=True).strip()
        if got == blob:
            same += 1
        else:
            bad += 1
            print("MISMATCH %s: %s" % (name, path))
    print("%s: plain files %d / %d equal" % (name, same, total))
    if not lfs:
        return bad
    big = max(lfs.values(), key=lambda f: f["size"])["name"]
    sample = sorted({big, *random.sample(sorted(lfs), min(N, len(lfs)))})
    s = 0
    for path in sample:  # one pull per file: -I takes patterns, and paths can hold pattern characters
        git("-C", dst, "lfs", "pull", "-I", path, "-X", "", stderr=subprocess.DEVNULL)
        h = hashlib.sha256()
        with open(os.path.join(dst, path), "rb") as fh:
            for chunk in iter(lambda: fh.read(1 << 20), b""):
                h.update(chunk)
        if h.hexdigest() == lfs[path]["oid"]:
            s += 1
        else:
            bad += 1
            print("MISMATCH %s (LFS): %s" % (name, path))
    print("%s: LFS sample %d / %d equal (largest: %s, %.2f GB)" % (name, s, len(sample), big, lfs[big]["size"] / 1e9))
    return bad


if os.path.exists(SCRATCH):
    sys.exit("restore_test: %s exists; remove it first" % SCRATCH)
os.makedirs(SCRATCH)
bad = check("private-reference", "pes2021-private-reference", ["-C", os.path.join(ROOT, "private-reference")])
bad += check("extras", "pes2021-local-extras", ["--git-dir", os.path.expanduser("~/Documents/pes2021-local-extras.git")])
print("restore_test: OK" if bad == 0 else "restore_test: %d MISMATCHES" % bad)
sys.exit(1 if bad else 0)
