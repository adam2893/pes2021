# Heavy jobs: one gate for all sessions

The Mac has 16 GB. Builds, test runs, full passes, decompilers and everything that may use more than 2 GB run through one tool, whichever session starts them:

    heavy run --name "build of ui-11" --mem 2 -- make -C build-opt -j2
    heavy run --name "full pass" --mem 4 --hours 6 --wait 14400 -- nice sh one_lane/full_pass.sh ...
    heavy status        who runs, who waits and why, free memory
    heavy log 20        every start, end, reason and the peak of memory of each job

- `--mem` is what the whole job may use, in GB, all its processes together. Above it the job is ended. The log tells what it really used; declare that plus some room the next time.
- `--wait` seconds to wait for a slot (30). Without one the command does not start: exit code 75. `--hours` ends a job that hangs (2). `--priority` is for the match engine session.
- A job ended by the guard gives exit code 137 and the reason. Files it was writing may be damaged.
- A script that starts several things is one job. A job inside a job uses the same slot.

## What is enforced, and how

`src/tools/heavy.py guard` is started by launchd (`com.pes2021.heavy-guard`) and started again when it ends. Twice a second it looks at every process below the Claude sessions of this project, also those in the background and those whose parent has ended. It alone grants slots and frees them.

| Limit | Value |
|---|---|
| Jobs at once | 2; the second only with 40 % of the memory free |
| Declared by both jobs together | 8 GB, and after it 12 % must stay free |
| Decompilers (IDA, Ghidra) at once | 1 |
| A command without a slot | ended at 2 GB; all of them together 4 GB |
| make, ninja, ctest, xcodebuild, IDA, Ghidra without a slot | ended after 3 seconds |
| Less than 25 % free with two jobs | the newer one is ended |
| Less than 12 % free | the newest job is ended at once, or the largest command without a slot |

Memory is the physical footprint, which includes compressed and swapped memory. A process is ended with TERM and after 3 seconds with KILL.

**Crashes.** A job is known by process id and start time. If its runner is killed, the guard ends what is left and frees the slot; after a restart of the Mac nothing matches and the slot is free. If the guard is killed, launchd starts it again within seconds and it takes the running jobs over; meanwhile no job can start, and a job that goes unwatched for 30 seconds ends itself.

**Not covered.** Programs outside the sessions (the browser, a game the user starts, the nightly backup) are never touched, but the memory they take counts as not free. The number of processes of a build (`-j2`) is not checked, only its memory. A process of a system program that leaves its parent and its process group within half a second is not seen as part of its job.

The tool is installed from one tree for all: after a change run `tests/tools/heavy_test.py`, then `python3 -I src/tools/heavy.py install` while no job runs. Its state is in `~/Library/Application Support/pes2021-heavy`. Why it exists: `docs/incidents/2027-01-02-crash.md`.
