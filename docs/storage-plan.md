# Local storage of the reference archive (audit of 31 December 2026)

Status: measured and proposed; nothing has been changed. Each step needs the user's approval. No step rewrites history.
Scripts and lists: `private-reference/storage-audit-20261231/` (`scan.py` measures, `share.py` shares blocks).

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
