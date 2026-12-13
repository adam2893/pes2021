# Optional handoffs from the PS4 enrichment workstream to the primary project

None of these is required by either project. They are questions that static PS4 work raised and that only runtime
evidence or deeper reconstruction can settle, which is the primary project's domain (scope: README section 0).
Evidence for each: `private-reference/enrichment/me/sched/notes.md` (findings F1-F9). PS4 addresses: image base 0,
RVA. Windows addresses: pinned PES2021.exe 1.01.00, image base 0x140000000. All statically derived; the Windows
equivalents are `probable` unless stated.

## Runtime questions (Windows twins)

| # | Question | Static basis | Suggested observation |
|---|---|---|---|
| R1 | Is execution order inside a phase independent of the registration integer (listener id)? | The id routes messages (`(id & mask) == value` in the job body PS4 0x234ba60); no sort by id in the flush 0x2349aa0 | Break on the JobExecListener job body (Win 0x141b4ad90) for one match frame; log the wrapper id (+0x28) and the listener vtable |
| R2 | Do phase jobs run on several threads? | Windows RTTI: ThreadPool<JobExecutor>, JobExecJob, ExecTaskJob in cobra::game::impl | Same breakpoint; log thread ids per phase |
| R3 | What are dt and the rate in normal play, and what do 54 and 30 mean? | ExecListener tick (PS4 0x352ba0): dt = MatchEnv f32 +0x5c / rate; rate setters PS4 0x2816770 (54), 0x2816720(n) (30 or a config value) | Read MatchEnv +0x5c and the Windows rate global during play and in the modes that set 30 |
| R4 | Is the global gate flag 0 while the game is paused? | PS4 0x5a7f80f, written only by 0x358960 from match::CommandListener OnMessage 0x34ef20 | Break on the Windows writer while pausing and resuming |

## Entry points for deeper reconstruction (not pursued here)

- Per-tick entity updates: each exec target's virtual slot +0x18 (ctx, dt) when the gate is set, +0x20 (ctx)
  otherwise. Targets per match object: players +0x10..+0xB8 (22), referees +0xC0/+0xC8/+0xD0, ball +0x7C0, control
  object +0x788 (ctor PS4 0x2e20f0), main +0x790 (0x348850), sub +0x798 (0x34a910), optional +0xD8 (0x37efe0).
  RTTI map result (session 7, automatic): the optional object's constructor 0x37efe0 belongs to
  `match::StepupTutorialObjectPanel` (rtti_map candidate); the control-object constructor 0x2e20f0 stores vtables of
  `match::registry::*InfoRef` members (ClothJudgeInfoRef, VanishingSprayInfoRef, CornerFlagInfoRef, GoalPostInfoRef,
  ConceptArrangeReleaseInfoRef; all candidate) and of unmapped classes; main 0x348850 and sub 0x34a910 store only
  unmapped vtables. `ps4ref.py layout` / `class` show what is known.

## Naming leads for anonymous Windows functions (automatic, unreviewed)

- 59 Windows functions without a name in `db/functions.sqlite` have an accepted PS4 twin that is the constructor of
  exactly one RTTI-mapped class: `private-reference/enrichment/leads/win_ctor_leads.tsv` (win_fn, ps4_fn, class,
  rtti status, pair status, check); `ps4ref.py win <va>` lists `ps4_class_roles`. Column `check` = `win-vtable` (55)
  when the Windows function or its relocated body references the class's own Windows vtable, a Windows-only check
  independent of the pair and the class map; `no-ref` (4) otherwise. Slot functions are not listed: Windows RTTI
  already gives their class. Still automatic: read the constructor before naming.
- Scheduler internals not read: job-graph runner (DispatcherImpl +176, called from PS4 slot 4 0x23489c0), phase
  executors (+192), construction of the phase-name -> node map (+24), phase order.
- match::CommandListener (PS4 vtable 0x4813b28, Win 0x142599d18): command ids and payloads.
- Registration twin on Windows: 0x140418940 (helpers 0x140418640, 0x140418710, 0x140419a10).
