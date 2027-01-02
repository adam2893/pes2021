# Heavy jobs: one gate for all sessions

The Mac has 16 GB. Builds, test runs, full passes, decompilers, the game and everything that may use more than 2 GB run through one tool, whichever session starts them:

    heavy run --name "build of ui-11" --kind build -- make -C build-opt -j2
    heavy run --name "full pass" --kind pass --hours 6 --wait 14400 -- nice sh one_lane/full_pass.sh ...
    heavy status        who runs, who waits and why, free memory, memory pressure, swap
    heavy log 20        every start, warning, end, reason and the peak of memory of each job

- **The budget** is what the whole job is expected to use, all its processes together. `--kind` gives it, `--mem` in GB says otherwise. It decides when a job may start. It is no limit: above it the job is warned and goes on while the Mac has room, but it is the first to go when the Mac runs short. The log tells what was really used; give that the next time.

| Kind | Budget | Highest peak seen (2 January 2027) |
|---|---|---|
| `build` | 1.5 GB | 0.8 GB, with two compilers and the linker |
| `tests` | 2.5 GB | 1.8 GB graphics, 2.5 GB match engine |
| `game` | 5 GB | 3.9 GB, match view, and growing slowly (`docs/gfx/speed.md` on branch `graphics`) |
| `decompiler` | 1.5 GB | 0.93 GB, IDA |
| `capture` | 3.5 GB | 0.4 GB since the repair of `dump.py`; kept high, a capture can be large |
| `analysis` | 3 GB | 2.4 GB |
| `pass` | 2 GB | 1.6 GB, one test after the other |

- `--wait` seconds to wait for a slot (30). Without one the command does not start: exit code 75. `--hours` ends a job that hangs (2). `--priority` is for the match engine session.
- A job ended by the guard gives exit code 137 and the reason. It gets TERM first and has 10 seconds to put its things in order.
- A script that starts several things is one job. A job inside a job uses the same slot.

## When a job may start

At most two heavy jobs run at once (the user's rule). The next one waits in a queue until all of this holds:

| Condition | First job | Second job |
|---|---|---|
| Free memory (`memory_pressure`) | 25 % | 40 % |
| Memory pressure that macOS reports | below critical | normal |
| Swap file | | has not grown by more than 0.5 GB within 30 s |
| All processes of the project, with the budgets that are not used yet | at most 10 GB | the same |
| Free memory after all budgets are used | 12 % | 12 % |
| Decompilers | | only one of the two |

## What the guard does

`src/tools/heavy.py guard` is started by launchd (`com.pes2021.heavy-guard`) and started again when it ends. Twice a second it looks at every process below the Claude sessions of this project, also those in the background and those whose parent has ended, and at the state of the whole Mac.

**Without a slot.** From 2 GB on, or when it is make, ninja, ctest, xcodebuild, IDA or Ghidra and runs for 3 seconds, a command counts as a heavy job and takes one of the two places. It goes on. Only what is heavy by its kind and finds both places taken, or another decompiler, is ended: it should have waited.

**The Mac runs short** when one of these holds for three looks in a row:

- less than 25 % of the memory is free;
- the project uses more than 10 GB together, compressed and swapped memory included;
- the swap file has grown by more than 2 GB within 30 s;
- something over its budget grows without a stop, so fast that less than 12 % would be free in 6 seconds.

Then the guard warns, starts the checkpoint of all worktrees (at most every ten minutes), and ends one job with TERM: what is furthest over its budget, otherwise the newer of two. A game goes last, somebody may be playing. It waits for the memory to come back before it ends another. A single job within its budget is left alone.

**Critical**: less than 12 % free, or macOS reports critical pressure. The same order, but at once and without the 10 seconds, and a single job too if it uses 250 MB or more.

Memory is the physical footprint, which includes compressed and swapped memory.

**Crashes.** A job is known by process id and start time. If its runner is killed, the guard ends what is left and frees the slot; after a restart of the Mac nothing matches and the slot is free. If the guard is killed, launchd starts it again within seconds and it takes the running jobs over; meanwhile no job can start, and a job that goes unwatched for 30 seconds ends itself.

**Never touched.** Programs outside the sessions: the browser, a game the user starts, the nightly backup, system processes. The memory they take counts as not free. The number of processes of a build (`-j2`) is not checked, only its memory. A process of a system program that leaves its parent and its process group within half a second is not seen as part of its job.

The tool is installed from one tree for all: after a change run `tests/tools/heavy_test.py`, then `python3 -I src/tools/heavy.py install` while no job runs. Its state is in `~/Library/Application Support/pes2021-heavy`. Why it exists: `docs/incidents/2027-01-02-crash.md`.
