# UI-9: the rest of the Master League's interface

Roadmap: `docs/interface-audit.md` section 7. Begun on 1 January 2027, branch `ui-9` on top of `ui-8`. Register rows: S1E-9, S1D-8, S1D-10, UI-P11 to UI-P15, UI-P23, UI-P24.

## 1. Accepted when

1. A national post is played by buttons: choice of the squad on a call-up day, shirt numbers, plan, squad list, schedule.
2. The schedule shows, for a captured career, on every day what the original's page shows.
3. Every kind of mail the offline Master League can send is sent, or the register names the kind and the reason.
4. "Database" lists the same competitions, categories, entries and teams in the same order as the original for a captured career, and its group pages have the original's look for the Asian champions' cup and the European championship.
5. Negotiations: the sports director's comments come from the original's rule.
6. The main menu's diary and news have their texts, and the marks of something new appear by the original's rule, or the register names what is missing and why.
7. Careers without a person stay identical to the reference records; no mechanic changes a career without the user's word.
8. Pages are compared with captures of the running original; what was read but not seen is said so.
9. Full pass green, play test by the user, the user's word for the merge. (Pass s165a green on 2 January 2027; the other two are open. The news report of point 6 is stage UI-9b on its own branch; its pass s166a is green as well, its play test is open.)

## 2. State

| Part | State | Checked against the original |
|---|---|---|
| National squad, numbers, plan, schedule, submenus, question on the call-up day | built, save version 50 | rules read; not seen on screen with a national post: pages compared by their layout files only |
| Schedule: open cup rounds, events 40, 54, 55, call-ups by confederation, ball for friendlies, month and year | built | 284 days of one captured career |
| Mails 10, 13, 14, 16, 24, 27, 86, 87, 91 | built; 21, 83, 88 and 89 stay open (S1D-10) | 10, 14, 16, 24, 27 and 91 with captures; the others read only |
| Competitions between nations, order of the categories, split leagues, two looks of the group page | built | order and entries on screen; two pages part by part; the split leagues read only |
| Comments of the sports director | built | 37 remarks on the list pages, 35 on renewals, a sale, 42 of 44 on offers being written and six warnings, against the running original |
| Share of a resale on the page and in the question | built | read only |
| Diary | built | read only; each sentence checked for the values it takes |
| Marks of something new | built, kept in the save | rules read; the marks of captured careers |
| News (UI-9b, branch `ui-9b`) | built: more than 250 of the 342 stories, the choice of eight, the followers they bring, the second question of the first press conference; save version 51. Not told: register UI-P31 | one report of the running original equal; followers of 11 captured reports equal; the other conditions read only |
| Background for a meeting of rivals, picture of a draw | built | read only, a part of it in the PlayStation 4 program |
