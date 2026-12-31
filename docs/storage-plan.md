# Local storage of the reference archive (audit of 31 December 2026)

Status (31 December 2026): steps 1 and 2 are done and approved by the project owner; step 3, remote-only storage and any
pruning are **not** approved and wait for a reliable backup of the Gitea server itself. No history was rewritten.

Result: free space 11.7 -> 58 GiB. 2,833 working files (41.1 GiB) became independent APFS clones of their LFS objects; about
160 files newer than a day follow with the daily backups. `me/port-c/` and `me/tools/` are always left out.

- The daily job does this after every complete backup (`src/tools/privref_backup.sh`, by hand: `... share`). The rules and the
  safeguards are in `src/tools/privref_share.py`; its self-test runs before each real run.
- `lfs.pruneremotetocheck` is now `gitea`. **From now on a plain `git lfs prune` in `private-reference/` really deletes** older
  local objects. Do not run it before step 3 is approved.
- The 66 KB object that no commit used (a screenshot of 29 December) is uploaded and also kept as a file in
  `backup-meta/lfs-orphans/`.
- Kept from the deleted folders: logs, result tables and `dbg.cpp` in `build-leftovers-20261231/`; the function list and import
  report of the PS4 Ghidra import in `ps4-assess/ghidra-ps4-import/`. That import had no name set by hand (119,129 of 119,129
  automatic) and can be made again from `pesrecomp/out/ps4/eboot.elf` in about 15 minutes.

## 1 January 2027: full disk, cleaning, no waiting day

- **What happened:** 13 GB of new screen captures were stored three times by one backup: the working file, the LFS object, and a
  plain git object that no commit uses. The backup staged a big new file first and gave it its LFS rule afterwards. Git's
  automatic maintenance then tried to pack the plain copies and stopped on the full disk, leaving a cut-off pack.
- **Removed, approved by the project owner:** 282 unused loose objects (9.6 GiB) and the cut-off pack (3.6 GiB). Checked before:
  no branch, log, index, stash or worktree needs them; each object has the same bytes as an LFS object of the saved history, whose
  hash was computed anew; all 4,904 complete entries of the cut-off pack exist elsewhere in the repository. Afterwards: connectivity
  check and pack checks without a fault. Lists and scripts: `private-reference/storage-audit-20270101/`.
- **The cause is repaired:** `privref_backup.sh` now writes the LFS rule before it stages a big file.
- **The waiting day is gone.** `privref_share.py` used to leave files younger than 24 hours alone. That only made one gap unlikely:
  a program that opened a file between the check and the exchange could write into the discarded copy. The script now asks after
  the exchange, when no program can newly open the old file by name, whether one still has it open or mapped, and whether it was
  written; if so, the old file goes back to its place. New captures share their blocks right after the backup that stored them.
  Limit: only programs of the same user are seen (the backup runs as that user). `me/port-c/` and `me/tools/` stay left out.
- **Also removed, approved separately:** a pack of 123 unused objects of 29 December (6.7 GiB), of the same origin. 106 were LFS
  objects of the saved history (hashes computed anew); the other 17 (1.8 MB, texts, two scripts and a small program) existed only
  there and are kept as files in `backup-meta/unused-objects-20270101/`. Checked with the pack set aside before it was deleted.
- To store a capture at all, the disk still needs room for it twice for the length of one backup.

The rest of this document is the audit as it was written before the change.

Scripts and lists: `private-reference/storage-audit-20261231/` (`scan.py` measures; `share.py` was the trial version).

## What was measured

Sizes in GiB. "Frees" is what the disk really gives back: blocks already shared between files (APFS clones) are not counted.

| Item | Size | Frees | State |
|---|---|---|---|
| LFS objects identical to a file in the working tree | 62.2 | 40.8 | 2,943 files compared byte by byte, all equal |
| LFS objects of older versions only | 6.5 | 6.5 | on the server |
| Six raw match-engine dumps (once shared, one copy each) | 29 | 29 | SHA-256 equal to the recorded ids; on the server; four are wanted again |
| Build folders of the merged worktrees `winter-order`, `s2-structure` | 4.4 | 4.4 | worktrees clean, branches in master, rebuildable |
| `ps4-assess/ghidra-ps4-copy` | 0.75 | 0.75 | not in the backup, listed as regenerable, no tool or document names it |
| `ida-bench/db/s134.i64` | 2.2 | 2.2 | still reserved for row 27 of the VM queue: keep |
| Ordinary Git objects | 13.8 | 0 | only a history rewrite would shrink them: not proposed |

- Server check: 4,053 of 4,054 local LFS objects are confirmed on the server. The exception is a 66 KB object that no commit uses.
- `git lfs prune` offers only 66 KB because it checks a remote called `origin`; this repository's remote is called `gitea`, so
  every object counts as not yet uploaded. Naming the remote for one call (`-c lfs.pruneremotetocheck=gitea`) corrects that.
- The only raw dump with a packed twin is `me/session1/out/me_s5.dmp` (4.9), and the match-engine session uses it every day: keep.
- Fetching was tried: one 33 MB recording came back from the server into a separate folder in 2 seconds with the right hash.

## Why the archive grows

1. The backup adds everything that `.gitignore` does not name, so scratch folders (0.23), compiled libraries and programs (0.32)
   and raw dumps (33.1) are included. The raw dumps are the only large group.
2. Every file over 10 MB exists twice locally: as the working file and as the LFS object. This is the largest single waste.
3. Packed recordings (`.gz`) under 10 MB are not an LFS type. About 6 GiB of them lie in ordinary Git history, where a local copy
   can never be dropped.

## Proposed order

1. **Share blocks** (40.8). `share.py --apply` replaces each working file by an APFS clone of its LFS object after comparing all
   bytes; times and permissions stay. Both names stay; no fetch, history or configuration change. `git lfs dedup` does the same but
   refuses a tree with any changed or new file, which is the normal state here. Cost: Git reads these files again once at the next
   status, and the two local names no longer are two physical copies; the second physical copy is the one on the server.
2. **Delete rebuildable folders** (5.2): the three build folders and the PS4 Ghidra copy.
3. **Later, on demand** (up to 35.5): drop local copies of older LFS versions (6.5) and of raw dumps not in use (29). The server
   would then hold the only copy, so the server's own backup has to be settled first.

## On-demand storage

Git LFS already has the parts; no second store or manifest format is needed.

- **Record and hash:** the LFS pointer committed for each file holds its SHA-256 and size. A file "put away" is that pointer.
- **Dependencies:** one text file lists groups of paths by use (for example "slice C closing checks": four dumps).
- **One small tool, three commands:** `get <group>` (LFS pull of those paths, hash checked), `away <group>` (refuses unless the
  server confirms every object and the working file equals its pointer), `check <group>` (used by tests and tools at their start).
- **Missing files:** a tool that needs a file calls `check` and stops with the command to fetch it. Verification never fetches
  silently and never runs with a pointer in place of data.

## Slower growth

- Run `share.py` at the end of the daily backup, so that new large files are not stored twice.
- Pack raw dumps before they are backed up (measured: 22 % of the size).
- Put new `.gz` files in LFS. Existing history stays as it is.
- Name build folders and compiled libraries in `.gitignore` when a recipe to rebuild them is kept beside them.
