# S1d inventory (news, messages and narrative)

Started 2026-12-02. Each row is a game behaviour that produces a message, news item or narrative event, found while working on another
stage and kept here so it is not lost when presentation and news systems are implemented. Rows carry their evidence and status; the
plan for S1d (plan section 38) decides the order. Milestones and acceptance criteria: `docs/ml-career-lifecycle-plan.md` (N0-N5).

| ID | Behaviour | Game code (evidence) | State the model already holds | Status |
|---|---|---|---|---|
| N1 | Qualification message: on calendar event 0x34 or 0x32 days, ML_DayDriver checks whether the user's club (EditData_FindTeamByKind kind 3) is in the stored next-season list of one of three regulations (table 0x1428D4144), and on the first hit posts `Manager_Messages_Post` message 0x5C to the manager record (EditData +0x1798AB0). | ML_DayDriver 0x141304810 -> `Competition_Regulation_StoredListHasTeam` 0x141547550 (row +0x234, count +0x30C bits 22..28); decompile 2026-12-02, FINDINGS "B5 C8" consumers. probable | `World::next_entrants` (the stored lists; loaded from row +0x234, saved by world_save). The three regulation ids at 0x1428D4144 are not read yet. | not implemented; read the table and the message 0x5C payload first |
| N2 | MLCoach schedule entries: for each regulation of a static table (events 0x39 / 0x3A strings), when a team is in its stored next list, 0x1413B09F0 adds a dated entry to MLCoachComponent +0x2C8 (Competition_Team_IccEligible picks the date word). | `MLCoach_ScheduleStoredListEntries` 0x1413B09F0 (guess name); decompile 2026-12-02. guess | `World::next_entrants` | not implemented; purpose not read (may be UI/calendar rather than news) |
| N3 | Owner objective news posts, AssignSeason and the owner meeting. | handoff section 2 (B7a "not done"), B7b | objectives state (`World::objectives`) | not implemented (B7b) |

Rule for adding rows: name the game function and its evidence level, the World state the message needs, and whether that state is
already persistent (saved by `world_save`). A message whose state is not persistent needs that state added first.
