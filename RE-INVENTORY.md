# PES 2021 / Fox Engine — reverse-engineering inventory already present in local docs
Read-only survey of /Users/Adam/Documents/pes2021 (no source file was modified). All hex verbatim.
Executable under discussion: **FL_2026.exe** (Football Life 2026 = PES 2021 engine), file version 26.0.0.0, 458,910,720 bytes, SHA-256 7c27ecb303b71331e36f9ccd8ac879f0f0d8c56c754bd4d0d2e9c8353464f847. Image base 0x140000000, **no ASLR** (absolute addresses stable across runs/machines). Bundled sider.dll 7.3.3.0. by-hand.md A6: v2.2 = file version 26.2.0.3, same byte size, tester SHA-256 9EE0C30651E5E3C37E3D308FB8224F5FEA135CD8E929DEE2CDDCA6E041836281.
Where a doc says PES2021.exe it means the same binary under the shipped name.

---

## 1. Executable addresses / offsets mentioned in the Football Life docs

### 1.1 The edit block (all live tables, one allocation)
| address / offset | what it is |
|---|---|
| 0x1877068 | edit-block allocation size; 4 sites: 0x1414b6f72 `mov edx,0x1877068` + `call 0x1403fb410` (tag 0x14, result -> [owner+0x48], ctor 0x1414b8750); 0x1414b5d0d free via 0x140227930; 0x1414b707e backup copy to [owner+0x80]; 0x1414b714a `mov r8d,0x1877068` + memset fallback |
| 0x1414b7060 / 0x1414b6bf0 | backup copy / restore, unrolled 0x80-byte loop, constant `mov edx,0x30ee0` at 0x1414b70b1 and 0x1414b6d29 (0x30ee0*0x80+0x68 = 0x1877068) |
| 0x1414b6f50 | builds the owner; one caller 0x140403a90 (data-set loader) |
| 0x1414b6a60 | getter returning the owner; owner->[+0x48] = edit block |
| owner+0x50 | 0x40258 (262,744) alloc, ctor 0x1414c5040 (unidentified) |
| owner+0x60 | 0x260554 (2,491,732) alloc, ctor 0x1414bce10 (unidentified) |
| owner+0x68 | 0x40, ctor 0x1414eec30 then 0x1414f23d0(this, editBlock) |
| 0x1877068 -> 0x3d9cbe8 | edit-block size after fl26caps (0x3cd4ae8 before 0.2.0; the wider calendar adds 0xc8100) |
| 0x15b6d94 -> 0x25a7cc4 | second copy of the tables (save/load) |
| 0x30ee0 * 0x80 + 0x68 | proof the block can only grow by a multiple of 0x80; size must stay ≡ 0x68 (mod 0x80), asserted by the generator |

Arrays inside the block (tools/layoutcheck.py measured):
| array | base | stride | cap | end |
|---|---|---|---|---|
| players | edit+0x0 | 380 (0x17c) | 30,001 | 0xadf4bc |
| teams | edit+0xadf4bc | 1,680 (0x690) | 750 | 0xc12e9c |
| regulations | edit+0xc12e9c | 788 (0x314) | 300 | 0xc4ca0c |
| coaches | edit+0xc4ca0c | 600 (0x258) | 1,300 | 0xd0b0ec (gap 0x5ae78) |
| fixtures | edit+0xd65f64 | 520 (0x208) | 2,000 | 0xe63de4 (gap 0x3c124) |
| rec596 (13,000 x 596) | edit+0xe9ff08 | 596 (0x254) | 13,000 | edit+0x16038a8 |
| dummy team 1,680 B | edit+0xd0b0ec | — | — | — |
| dummy regulation 788 B | edit+0xd0b77c | — | — | — |
| dummy coach 600 B | edit+0xd0ba90 | — | — | ends at the count block |
| 4 x u32 counts | edit+0xd0bce8 (team 0xd0bcec, coach 0xd0bcf0, +0xd0bcf4, +0xd0bcf8) | — | — | — |
| dummy player | edit+0x184c3bc, inside a 0x2737c0-byte tail | — | — | — |
Packed with no padding; the 4 record arrays end exactly at 0xd0b0ec. Exactly three size/base collisions exist, one per packed boundary (0x7531*0x17c = 0xadf4bc = player cap*stride AND team base).

### 1.2 Calendar / fixtures / dates
| address / offset | what it is |
|---|---|
| edit+0x16038a8 | season calendar, 365 records of 0x2c4 |
| edit+0x1642a1c | u16 day counter (day of calendar year); below day 180 = second half, used to reuse the September play-off in February |
| edit+0x1642a24 | dword that sizes the 1536 club vector (getter 0x1415765e0 -> singleton -> block+0x48 -> dword) |
| edit+0x3f174 tail fields +0x3f178, +0x3f17c | follow the calendar |
| 0x1415802e8 | byte table mapping regulation ids 1..175 onto cases in 0x1415801ec (fixture dates); case 62 returns no dates; each real case copies a static array of 12-byte {day,key,flags} records |
| 0x14157f810 | fl26swiss date-lookup hook (17 bytes stolen; prologue starts with REX-prefixed `push rbp`) |
| 0x163000000 | date stub + 256-byte table in fl26caps (0xff = no calendar); before 0.1.7 the stub/table sat at 0x14252e690 (tools/datecave.py) |
| 0x14134e910 | fixture bound site: `call 0x1414c9890` (index) / `cmp eax, 0x7d0` (2000) / `imul rcx,rax,0x208` / `lea rsi,[rbx+0xd65f64]`; handle split (tag<<14|slot) tested against 0x3fff / 0xffffc000 |

### 1.3 Competition / regulation chain
| address | what it is |
|---|---|
| 0x1414f7e80–0x1414f841f | regulation record parser |
| 0x1414bb000 | runtime regulation object getter (885 call sites); returns a blank record (edit+0xd0b77c) instead of 0 for an unknown id |
| 0x1414f1480 | regulation array builder (`mov rcx,[rcx+0x10]; call 0x14125f2c0`, bound at [rbp+0x78], count to +0xd0bcf4) |
| 0x1414f6ae0 | block rebuilder, ~17 array builders from [rsi+0x18] |
| 0x14125f2c0 / 0x14125f310 | pesdb table record-count helper (`cmp edx,0x1c`; name array 0x1434d6630, size array 0x1428bb100) / table loader |
| 0x1414f2460 | Coach.bin -> coach array loader (stride 0x258, count to edit+0xd0bcf0); same shape at 0x140e5c3da and 0x1414f2b8f |
| 0x1414bc0a0 | counts 750 team slots against empty sentinel 0x14351ae44 -> edit+0xd0bcec; same for 1,300 coaches -> +0xd0bcf0 |
| 0x1414f5120 | writes edit+0xd0bcec / +0xd0bcf0 then `lea r15,[rax+0xadf4bc]` |
| 0x1414c9890 / 0x1414c9db0 | fixture index helper / registers a record index into regulation+0x88 |
| 0x1414c9dcc | second bound site for the 58-entry round list |
| 0x141579db0 / 0x141579ee0 / 0x141579b90 / 0x141579bd0 / 0x141546c70 / 0x141510f00 | fixture record allocator / (compId,&matchday) lookup / standings table getter(comp) / accessors |
| 0x140fc8e20 | only external entry of the fixture/season cluster |
| 0x14134d9c0, 0x14134e570, 0x14134e6c0, 0x141350650, 0x141350b40, 0x1413f4f90, 0x1413f5b70 | season/day machinery referencing the fixture array |

### 1.4 Fixture generator (league-phase-swiss-decode.md, static)
| address | what it is |
|---|---|
| 0x1413ac170 | buildCompetitionFixtures(ctx, u16 competition id); callers 0x141315c06, 0x141343c56, 0x141343cb3 |
| 0x1413ac1b7 | gate: regulation +0x304 bit 8 must be set |
| 0x1413ac1c4 | switches on +0x84 = competition KIND (from CompetitionRegulation.bin +0x09) |
| 0x1413f36c0 / 0x1413f49f0 / 0x1413f63e0 | kind 1 league builder / kind 3 knockout builder / kind 4 (called at 0x1413ac233 / 0x1413ac269); kinds 2, 5, 6 build no fixtures |
| 0x1413f29e0 | builds the schedule context |
| 0x1413f39f4 / 0x1413f3a08 | jump tables of the per-league constraint seeder switch |
| 0x1413f3c30, 0x1413f42c0, 0x1413f3a60, 0x1413f40f0 | per-league seeders (0x1413f3c30 stack-builds twelve {matchday,clubA,clubB} triples) |
| 0x1413f3010 | validates the grid, falls back to 0x1413f3e00 |
| 0x1413f3e00 | generic circle-method pairings, written inline |
| 0x1413f30f0 | allocates grid[legs][N][N] of {matchday, home/away} pre-filled {0x37, 2} |
| 0x1413f4430 | league emitter: record lookup 0x141579ee0 at 0x1413f4649, alloc 0x141579db0 at 0x1413f4680, slot append 0x1414e3430 at 0x1413f46de, count store 0x1413f470a, home 0x1413f4724, away 0x1413f4749; silent drop at 0x1413f4793 |
| 0x1413f54b0 (+ siblings 0x1413f59d0, 0x1413f62b0, 0x1413f64f0) | cup/group emitter |
| 0x140a9d150 | club-vector filler used by 0x1413f2a24..0x1413f2a6a |
| computed: ctx+0x3c = +0x308>>29 (rounds, read 0x1413f2a0f); ctx+0x30a&0x7f club count; ctx+0x38 = (N-(N even?1:0))*rounds; ctx+0x44 odd count; ctx+0x40 padded count | |
| format readers (classification/UI only): 0x1414cf1d7, 0x1414cf4b7, 0x1414cf717, 0x14131f1ce, 0x141321b3e, 0x141264660 (`mov r32,[rec+0x308]; shr 0x17; and 0x3f`) | |
| 0x1414f7fde | loader rejects a format >= 0x35 before storing |
| stage ids 46, 53, 54 | used by 0x1413f49f0 and 0x1413f54b0 (54 = third-place play-off) |

### 1.5 Registration / season creation / progression
| address | what it is |
|---|---|
| 0x141343bf0 | register_all (walks the table, runs the door for rows whose parent +0x76 names the id when kind == 2) |
| 0x1413156e0 / 0x141315c06 | season builder; the door call for reg 1 |
| 0x141344920 | buildEntrantLists for competitions 3 and 5 |
| 0x14155cd30 | pots for eight groups of four (clears the list on failure) |
| 0x141345cc0 | progression switch over ids 2..0xaf (byte table 0x141345f74, jump table 0x141345f48); case 8 at 0x141345ec0 (splits) |
| 0x141343d70 | generic split handler (takes the finished table via 0x141579b90, asks 0x1414cee10 for phases that follow) |
| 0x1414cee10 / 0x1414ce270 / 0x1415415f0 | phases-that-follow lookup / format-12 phase under a key / competition-key getter |
| 0x14134a540 | points carry from regular phase into groups; the 14 bytes at 0x14134a680 are replaced by fl26swiss |
| 0x141522b50 | set_clubs (fl26chain.dll hooks in front of it) |
| 0x141590420(reg) | starts a stage |
| 0x14151b2e0(&club, replica) | knockout tie winner read (made by 0x141346030) |
| 0x141363040(0, replica) | play-off table free |
| 0x141314350 | teardown list (does not contain 186/187) |
| 0x141266490 / 0x14126c640 / 0x141267040 | per-club writer from the staged-world builder / ML creation thread body / ModeDataCreationThread::run |
| 0x141264880 / 0x1412645b0 / 0x141264b3b | list of regulations that survive career creation / the test branch / the mask branch |
| 0x14126464c / 0x141264652 / 0x141264659 / 0x141264b51 | region tests (fl26reg64 patches 0x141264659 and 0x141264b51) |
| 0x141266ab0 | inside-career-creation table rebuild (count 256 -> 240) |
| 0x1412671f5 | recount call inside career creation |
| 0x1413535e0(ctx, target type) / 0x141355c90 / 0x14135b8e0(ctx,cid,clubs,flag) | target type -> competition id / continental entrant builder end at 0x141355fe1 / entrant setter (31 callers) |
| 0x14136042a in 0x14135fef0 | fills special competitions 103 and 58 |
| 0x1413561f0 | confederation filter over candidate leagues from 0x1414ccd10 (keeps +0x300>>25&0xf == conf) |
| 0x141365c50 | season-end filter (same confederation equality) |

### 1.6 Master League club slots / pools / UI lists
| address | what it is |
|---|---|
| 0x141263b40(ctx,&team id) | hard-coded club-slot remap (switch at 0x141263c0c, byte table 0x141264208 for slots 16..80, targets 0x1412641e8); slots 26/27/28/67/74 -> 73, 30 -> 70, 71 -> 69, 16 -> 69 and 17 -> 73 unless block+0x1789466 set; 76..80 -> nothing; else itself; nothing pushed -> 123 |
| 0x14125fe50 | find helper used by the remap (a 123 among the values -> 123) |
| 0x14150d4c0 | one more slot switch |
| slot 69 / 70 / 73 / 75 | pool slots (Europe / Asia / Latin America / Club World Cup pool); slots 76..80 aggregates; club slot written into a Team record copy at +0x41c (0x141266490 writes `[rbp+0x36c]`, rbp = rsp+0x100, buffer rsp+0x50, 0x690 bytes) |
| 0x140c950d0(slot) | 23 {slot dword, country word} pairs on the stack + linear search, 0xffff otherwise (Select Team flags) |
| 0x140c97429 / 0x140e5cc50 | compares with 0xffff / loads flag_%03d.png |
| 0x1414cdbe0 | region table, 25 {country, region} pairs (2 England, 3 France, 4 Spain, 5 Italy, 6 Portugal, 7 Netherlands, 8 Belgium, 9 Russia, 10 Switzerland, 11 Poland, 12 Denmark, 13 Sweden, 14 Norway, 15 Scotland, 16 Brazil, 17 Argentina, 18 Chile, 19 Colombia, 20 Mexico, 21 China, 22/23/24 = 0xfffe/0xfffd/0xfffc Germany/USA/Japan, 27 Turkey, 28 Thailand) |
| 0x1414cdda0 | slot -> country leaf |
| 0x140c93780 / 0x140c934f0 / 0x140c93240 / 0x140bfcb10 / 0x141ee70a0 / 0x141ee68f0 / 0x141ee70d0 / 0x141ee67d0 / 0x14047be40 / 0x140cbb7a0 | Edit screen heading builder / heading insert / list build / Teams picker caller / clear+slot-list wrapper / 30 unrolled push_backs of slots 7,50,8,52,9,53,10,11,51,12,88,91,94,96,114,105,16,69,13,122,14,15,99,17,84,73,102,119,18,22,30,70 / push 0..6 / jump target / the game's push_back / fills pseudo-slot 257 from the six special teams at 0x14272a630 (0x3fff3, 0x3fff1, 0x3fff4, 0x3fff5, 0x3fff6, 0x3fff9) |
| 0x141ee7086 / 0x141ee690d / 0x141ee7081 | fl26editlist hook point (5-byte `mov rbx,[rsp+0x38]`) / first slot move / the push_back call it checks |
| 0x140d1d010 / 0x14274c358 / 0x14278b898 | OnlineMyClubTeamSelect slot list / its vtable / MenuEditCmnTeamSelectBase vtable (Edit screens) |
| 0x140cd6960 (fn start) / 0x140cd6965 / 0x140cd696a / 0x140cd6975 / 0x140cd697a / 0x140cd6983 / 0x140cd6a21 | the second 1536 wall: build, `call 0x1415765e0`, `xorps`, storage end, `mov edx,[rsp+0x44]`, `call 0x14157b300`, unchecked `movzx edx, word [rcx+rdx*4]` |
| 0x1415765e0 | getter: singleton -> edit block +0x48 -> dword at block+0x1642a24 |
| 0x1413561f0 / 0x141355c90 | confederation filter / continental builder |
| 0x1434f1fa0 | European/continental rights table, 112 rows x 12 bytes (target 3 Libertadores, 4 Sudamericana, 7 AFC CL) |

### 1.7 Crash sites named in the docs
| address | what it is |
|---|---|
| 0x1413236e4 | first season-generation crash, negative standings rank (-1) indexing table 0x1428e52e0 via 0x141579b90(comp); clamp at 0x1413236e1 |
| 0x1484ed4c0 | recurring crash address = heap corruption, not a bug at that address; also "the shipped generation crash" (occurs with no modules and no patch set). Also named: the sky bake, on the main thread, leaving a press conference |
| 0x141333485 | null pointer crash at the end of a SECOND season (one-site guard is the wrong fix) |
| 0x84ed4c0 / 0x1484ed4c0 | same site (ML season creation attempt 1) |
| 0x142ac1460 | not a vtable (holds an inline std::string "Compression" among function pointers) — the mode copy's allocation-size trail is cold |
| 0x14159fc14 | __report_gsfailure, not a function worth reading |
| 0x1413007c0 | CmnUpdateDayBegin thunk (body 0x141300730) |
| 0x140c023f0 | EditLeagueOrganizeAreaSelect (in-game region picker) |
| 0x140c067c0 / 0x140c0c130 / 0x140abb130 / 0x140ab5850 / 0x140b2f500 / 0x1412f3220 | MenuEditLeagueOrganizeMain / MenuEditLeagueOrganizeTeamNum / MenuModeCompeRegulationSetting / ModeCompeSuperTeamSetting / ModeGroupLeagueBase::CreateGroupLeague / CmnCheckFlowScheduleProcess |
| sections | .trace = game code (39 MB unpacked); .impdata = protector packed blob (380 MB, not decodable as x86 on disk); .xcode/.xtls/.idata/.sxdata/.sbss = 13,824 bytes of protector stubs/TLS callbacks/import thunks; a fault offset + 0x140000000 = absolute address |

### 1.8 fl26caps / patch-set constants
- 3,519 byte patches (0.2.0 set). Shipped -> patched: clubs 750 -> 1,600; coaches 1,300 -> 2,600; regulations 300 -> 600; players 30,001 -> 51,729; match records/season 13,000 -> 46,000; fixtures 2,000 -> 8,000; competitions/season 100 -> 192 (127 stable).
- Caps: players must be ≡ 17 (mod 32); without -calendar the DLLs need -DREG_ARRAY_OFF=0x1c84230; -date-keys within 1..255; --cup-keys 186 = Conference League regulation; literal bound examples `cmp esi, 750`, `cmp ebx, 0x514`, `cmp eax, 0x7d0`, `cmp ebx, 0x32c8`.
- Competition header 100 -> 127: all thirteen bounds are `cmp r32, 0x64`; fl26hdr192 redirects each to a stub holding a wider compare (thirteen trampolines at 0.2.0+).
- Division setter 0x1414c9cc0: `and dword [rcx+0x304], 0x3fffffff ; movzx eax, dl ; shl eax, 30 ; or [rcx+0x304], eax` (regulation F+0x10 bits 15-17 -> runtime +0x304 bits 30-31; values 1, 2, 3 only).
- One-byte gate: `jne` -> `jb` at 0x141510617 (fl26deep4.lua).
- fl26reg64: `3d800e0000` -> `3d01000000` at 0x141264659 and `41bc01000026` -> `41bc01000006` at 0x141264b51.
- fl26clubs sets the switch bytes of slots 28, 71, 74 to 7 (default case, checked against slot 18 first); DLL stops answering slots 69/73/75 for caller 0x141263b40 (return addresses 0x1263bdb, 0x1263bfe, 0x12640cf).
- fl26editlist: hook at 0x141ee7086 -> stub push_backs 32 slots via 0x14047be40, replays, jumps back to 0x141ee708b; stub at 0x15e800000 (flags stub 0x15e200000).
- fl26swiss replaces 0x1413f3e00 with a 16-byte verified prologue (configured regulation ids only) and 14 bytes at 0x14134a680.
- Code caves live in the "spare bytes" of the code section (e.g. the date stub); .impdata cave addresses are not what the exe file says they are.

---
## 2. Documented data structures

### 2.1 pesdb tables (28 tables; source tools/pesdb.py:12-25, mirrors the exe's own schema)
Loader 0x14125f310 bounds the table id with `cmp edx, 0x1c` and indexes name array 0x1434d6630 + size array 0x1428bb100; count helper 0x14125f2c0. Record count = file length / record size (no index, no count field). Container = WESYS.
| id | file | record size | holds / shipped rows |
|---|---|---|---|
| 0 | Ball.bin | 140 | ball models |
| 1 | BallCondition.bin | 8 | ball stat rows |
| 2 | Boots.bin | 304 | boots |
| 3 | Coach.bin | 100 | managers, 961 shipped of 1,300 slots |
| 4 | CoachDeleteList.bin | 4 | delete list |
| 5 | Competition.bin | 36 | competitions, 91 shipped, max id 141 |
| 6 | CompetitionEntry.bin | 12 | club↔competition, 1,317 rows |
| 7 | CompetitionKind.bin | 88 | 9 rows naming types |
| 8 | CompetitionRegulation.bin | 2352 | rulebooks, 214 shipped |
| 9 | Country.bin | 1420 | 214 nations |
| 10 | Derby.bin | 12 | derbies |
| 11 | Glove.bin | 204 | gloves |
| 12 | MyclubCoach.bin | 192 | myClub staff |
| 13 | MyclubTactics.bin | 12 | myClub tactics |
| 14 | MyclubTacticsFromation.bin | 12 | myClub formations (sic) |
| 15 | Player.bin | 312 | players, 27,927 shipped |
| 16 | PlayerAssignment.bin | 16 | player→club, 21,303 rows |
| 17 | PlayerDeleteList.bin | 4 | delete list |
| 18 | SpecialPlayerAssignment.bin | 16 | special/legend assignments |
| 19 | Stadium.bin | 392 | stadiums |
| 20 | StadiumOrder.bin | 8 | ordering |
| 21 | StadiumOrderInConfederation.bin | 8 | per-confederation order |
| 22 | StadiumWeight.bin | 8 | weights |
| 23 | Tactics.bin | 12 | tactics |
| 24 | TacticsFormation.bin | 12 | formations |
| 25 | Team.bin | 1532 | clubs + national teams, 743 of 750 used |
| 26 | PlayerWeekno.bin | 12 | per-week player data |
| 27 | TeamWeekno.bin | 8 | per-week team data |

Runtime record strides (for-developers.md): players 0x17c, clubs 0x690, coaches 0x258, regulations 0x314, match records 0x254 (596).

### 2.2 Regulation record (2,352 B on disk; parser 0x1414f7e80–0x1414f841f)
| data-file offset (byte.bit) | runtime offset (byte.bit) | width | field / values |
|---|---|---|---|
| 0x00 | +0x7e | 16 | regulation id you are relegated into |
| 0x02 | — | 16 | own regulation id |
| 0x04 | +0x7c | 16 | regulation id you are promoted into |
| 0x03 | — | 2 | group sub-index (×4) |
| 0x06 | — | 16 | parent regulation (0 = main row) |
| 0x08 | — | 8 | competition id (one byte in all three competition tables) |
| 0x09 | — | 8 | competition type: 1 playoff, 2 groups, 3 knockout, 4 league, 5 MLS/2-season, 6/7 qualification, 8 practice, 9 split |
| 0x0a | — | 8 | group index (0xff = main row) |
| 0x0b bits 0-5 | — | 6 | team count of the phase (max 63) |
| 0x0b bit 6 | — | 1 | seeded draw vs fixed |
| 0x0c bits 12-17 | +0x308 bits 23-28 | 6 | format template (53 values; parser rejects >= 53) |
| 0x0c bits 18-23 | — | 6 | how many advance from each group |
| 0x0f | — | 8 | asset index (logo/colours) |
| 0x10 bits 0-4 | — | 5 | number of groups (max 31) |
| 0x10 bits 5-8 | +0x2f8 | 4→32 | calendar (country) template 0..8; parser rejects >= 9; stored as a whole dword |
| 0x10 bits 9-11 | — | 3 | two-leg subtype |
| 0x10 bits 12-14 | — | 3 | rounds: 1 single, 2 double, 3 triple round robin |
| 0x10 bits 15-17 | +0x304 bits 30-31 | 3→2 | league tier/division (runtime only 1, 2, 3) |
| 0x10 bits 18-20 | — | 3 | phase ordinal: 0 playoff, 1 groups, 2 knockout |
| 0x10 bits 21-23 | — | 3 | matchday template 0..7 (0 one-off, 1 England, 2 Spain/DE/RU/GR/AR/CL/CN, 3 IT/SA, 4 FR/BR/Libertadores, 5 NL/BE/DK/SC/JP/US/CO, 6 cups+groups, 7 Portugal) |
| 0x10 bit 24 | +0x304 bit 5 | 1 | away goals rule (setter 0x1414c9b50) |
| 0x10 bit 25 | +0x304 bit 4 | 1 | extra time (setter 0x1414c9cf0) |
| 0x10 bit 26 | +0x304 bit 6 | 1 | inert in this build (setter 0x1414c9d10; no reader) |
| 0x10 bit 27 | — | 1 | penalties |
| 0x10 bit 28 | — | 1 | third-place playoff |
| 0x10 bit 29 | — | 1 | one leg vs two legs |
| 0x10 bit 30 | +0x300 bits 16-18 | 1→3 | group labels numbered (set) vs lettered (clear); table {1,0} at 0x297d268 |
| 0x14 + k*115, k 0..19 | — | 20 × 115 | localised names, NUL-terminated, slot 0 English |

Runtime-only fields: +0x2fc u16 season year (setter 0x1414ca0d0, 0xffff = outside a season); +0x300 >>25 &0xf = confederation code, bits 19-24 = scheduler sub-unit count (`test [rax+0x300],0x1f80000` at 0x1413509b5), >>29 picks one of two extra date passes, shipped values 0x02010016 (0 phases) vs 0x03310016 (38 phases); +0x302 u16 state (`& 7` at 0x140ca5d5d), values 0x331 / 0x201; +0x304 bit 8 = season flag (setter 0x1414ca020); +0x30a entry count `& 0x7f` (live 0x4094 = 20 clubs, dead 0x4080 = 0 clubs); +0x30c bits 7-12 = region (6 bits, ceiling 64); +0x80 u32 = country id, the key of the 100-entry standings table; +0x84 = competition kind read by the fixture door.
Usage counts over 885 getter sites (tools/regfields.py): +0x308 108, +0x304 89, +0x80 73, +0x30a 68, +0x300 56, +0x2f8 4.

### 2.3 Competition row / entry
- Competition.bin bytes: b0/b1 = 100/200 in every row; **b3 = region in bits 3..7** (`area == r[3] >> 3`); b5 = competition id; b6 = flags (0x22 = domestic league); code string at +0x08, 28 bytes. Codec: `enc_region(id) = ((id & 0x1f) << 3) | ((id >> 5) & 1)`.
- CompetitionEntry row = `<III team, rowid, comp | (slot << 8)>`, slots 1-based.
- "teams" in a regulation is the bracket size, not the entry count (Copa del Rey 20/42, Coppa Italia 20/40, Copa do Brasil 20/41, UCL knockout 16/32, FA Cup 44/44).
- CompetitionKind ids: 1 PLAYOFF, 2 GROUPSTAGE, 3 KNOCKOUT, 4 LEAGUE, 5 LEAGUE_2SEASONS, 6 QUALIFICATION_1, 7 QUALIFICATION_2, 8 PRACTICE, 9 SPLIT_TOTAL.
- Country.bin: +0x04 geographic region (1 Asia, 2 Europe, 3 Africa, 4 N/C America, 5 South America, 6 Oceania, 0 other), +0x05 football confederation; flag id = country id in bits 10-18 of the first dword; English name +288; 18 language columns of 70 B from +148 (+708 = three-letter code); localised names also ~20 slots of 70 B from 0x4e (slot 2 Italian 0xda, 3 English 0x120, 9 code 0x2c4, 0 USA-style Japanese).
- Team.bin: id u32 at 0x08; manager = the FIRST dword (+0x00) and is a Coach.bin id; names ~20 slots of 70 B from 0x9e, English 0x170, abbreviation 0x372; the club slot used by Master League is written by the exe at +0x41c.

### 2.4 Player record (Player.bin, 312 B; docs/research/player-record.md)
- +0x00 8 bytes not decoded; +0x08 player id 32 bits; +0x0c..0x43 bit fields; +0x44 four name slots of 0x3d bytes each (UTF-8, zero-padded): full name, shirt name, on-screen name, printed name.
- Fields are little-endian BIT fields counted from bit 0 of the record (bit 64 = lowest bit of the id). Read: treat the record as one little-endian integer, `(rec >> bit) & ((1<<width)-1)`, then + add. All 97 fields match the game for 100% of players checked.
- (bit | width | add | field): 155 w5 Playing Style; 216 w7 +100 Height; 233 w9 Nationality; 250 w6 +40 Place Kicking; 256 w7 +30 Weight; six-bit +40 abilities at 263 Low Pass, 269 GK Clearing, 275 Defensive Awareness, 281 Ball Control, 288 Heading, 294 Jump, 300 GK Reach, 306 Speed, 312 Ball Winning, 320 GK Reflexes, 326 GK Awareness, 332 Curl, 338 Stamina, 344 Acceleration, 352 Dribbling, 358 Kicking Power, 364 GK Catching, 370 Offensive Awareness, 376 Balance, 384 Aggression, 390 Physical Contact, 396 Finishing, 402 Lofted Pass, 416 Tight Possession; 287 w1 Cross Over Turn; 318 w2 LB; 350 w2 GK; 408 w6 +15 Age; 414 w2 DMF; 434 w4 Registered Position; 438 w3 Form; 447 w1 Early Cross; 454 w2 Weak Foot Usage; 456 w2 CMF; 458 w2 Injury Resistance; 460 w2 RMF; 462 w2 Weak Foot Accuracy; 464 w2 AMF; 466 w2 LMF; 468 w2 CB; 470 w2 CF; 472 w2 LWF; 474 w2 RB; 476 w2 RWF; 478 w2 SS.
- 1-bit skills (bit = skill): 482 Sombrero, 483 Pinpoint Crossing, 484 Weighted Pass, 485 Flip Flap, 486 Fighting Spirit, 487 Through Passing, 488 Low Lofted Pass, 489 Trickster, 490 GK Low Punt, 491 Gamesmanship, 492 Captaincy, 493 Outside Curler, 494 Dipping Shot, 495 Heading (skill), 496 GK High Punt, 497 Marseille Turn, 499 Rising Shots, 500 Step On Skill control, 501 Penalty Specialist, 502 GK Penalty Saver, 503 Interception, 504 Man Marking, 505 Heel Trick, 506 Chip shot control, 507 One-touch Pass, 510 Incisive Run, 511 First-time Shot, 512 No Look Pass, 513 Knuckle Shot, 514 Stronger Foot (0 right, 1 left), 515 Rabona, 516 Super-Sub, 517 Track Back, 518 Long Range Shooting, 519 Scissors Feint, 520 Long Ranger, 521 Long Throw, 522 GK Long Throw, 523 Double Touch, 524 Acrobatic Finishing, 525 Scotch Move, 526 Speeding Bullet, 527 Long Range Drive, 528 Cut Behind & Turn, 529 Long Ball Expert, 530 Acrobatic Clear, 531 Mazing Run.
- Positions 0 GK, 1 CB, 2 LB, 3 RB, 4 DMF, 5 CMF, 6 LMF, 7 RMF, 8 AMF, 9 LWF, 10 RWF, 11 SS, 12 CF; rating 0 none / 1 can play / 2 natural, the registered position always 2. Ability values stored as value−40 in six bits (40-103 fit, game uses 40-99); height −100, weight −30, age −15. Two fields share the name "Heading" (ability bit 288, skill bit 495).
- PlayerAssignment.bin: 16 B/row, one row per player per team. +0x00 unique row id, +0x04 player id, +0x08 team id, +0x0c bits 0-9 shirt number, bits 10-15 squad order, bits 16+ role flags (undecoded). The first eleven of a club's squad order are the starting eleven placed by the formation in fixed order; the default 4-2-3-1 is order 0 GK, 1 CB, 2 CB, 3 RB, 4 LB, 5 DMF, 6 DMF, 7 RMF, 8 LMF, 9 AMF, 10 CF.

### 2.5 Standings objects (alloc 0x1414b62c0, size 0x3a2ef0, ctor 0x1414fd680)
- +0x000000: 100 entries × 0xb4 (competition table; `cmp ecx,0x64` at 0x14159ebf0)
- +0x004650: 600 tables × 0x187c (per-phase standings; `cmp eax,0x258`)
- +0x39a5f0: 0x300 unidentified; +0x39a8f0: 0x100 unidentified
- up to 20 phase slots per entry (`cmp ecx,0x14`); a phase table's club rows are at +0x318 (rows of 0x14, count at +0x3c0) and the last member +0x1130 is an array of 93 mostly-empty rows
- registered states: +0x2fc = 0xffff, +0x300 = 0x02010016 (outside a season) vs 0x07e9 / 0x03310016.

### 2.6 Fixture / match records
- Fixture record 520 B (0x208): 16 match slots of 32 B from +0x004, count in the low 26 bits at +0x204, type in the top six bits.
- One fixture record = one round of one competition; records are handed back as rounds finish.
- rec596 (13,000 × 0x254 = 596 B from edit+0xe9ff08): copied by 0x1414016b0 (`cmp ebx,0x32c8; add rdi,0x254`); free-slot sentinel 0xffff; ends byte-exact at the season calendar; most likely per-player season state (unconfirmed).
- Club encoding inside a regulation: `slot | team_id << 14` — low 14 bits = the club's slot in the game's club list, team id above (England reg 17 holds 0x194014 = slot 20, team 101). Bare team ids are read as slots → every match becomes a 3-0 forfeit.
- Round list per competition: 58 entries = a double round robin of 30 exactly; bound 0x3a at 0x1414c9890 and 0x1414c9dcc; above that extra rounds are dropped without error.
- League size 10-30 clubs; every added league built before 2026-09-21 was a first division.

### 2.7 Coach record (100 B, Coach.bin)
+0 id; +4 packed dword, low 9 bits nationality (same codes as club country), bits 9-15 undecoded, 16-31 zero; +0x08 and +0x36 the name twice, 46 B each; no age field (shipped values 15..52).

### 2.8 NewLife release format (docs/developers/fork/newlife-format.md)
- A release = a folder with players.csv, clubs.csv, newlife.json; parts = NewLife-*.zip with the same three files and a `part` key; all parts share one version.
- Pictures: crests/<newlife_id>.png, logos/*.png listed in newlife.json `league_logos`.
- newlife.json keys read: name, version, part, league_logos ([{"file","country","league"}]); ignored: format (1), player_ids, team_ids, blocks {"players":[400000,999999],"teams":[98304,114687]}, counts, files (sha256 of the CSVs), made_from.
- clubs.csv columns: newlife_id (== the game's team id for a club the game has), in_game, name, country, league, home_kit, away_kit ("<pattern> #rrggbb #rrggbb #rrggbb").
- players.csv columns: newlife_id, game_id, name, birth_date, club_id, then the 97 playeredit.py fields.
- SQUAD = 30 (at most three goalkeepers), MIN_SQUAD = 18, NEWLIFE_TEAMS = 98304..114687, CLUB_ID_MAX = 81919.

### 2.9 Club slot remap in Master League (0x141263b40)
Slots 26, 27, 28, 67, 74 → 73; slot 30 → 70; slot 71 → 69; slot 16 → 69 and 17 → 73 unless block+0x1789466 is set; slots 76..80 (aggregates) → nothing; otherwise the slot itself; a 123 among the candidates wins; nothing pushed → 123. Pools: 69 Europe, 70 Asia, 73 Latin America, 75 Club World Cup. Switch at 0x141263c0c, byte index table 0x141264208 (slots 16..80), targets 0x1412641e8, find helper 0x14125fe50.

### 2.10 Region / country / slot tables
- Region table in the exe 0x1414cdbe0: 25 {country, region} pairs — 2 England, 3 France, 4 Spain, 5 Italy, 6 Portugal, 7 Netherlands, 8 Belgium, 9 Russia, 10 Switzerland, 11 Poland, 12 Denmark, 13 Sweden, 14 Norway, 15 Scotland, 16 Brazil, 17 Argentina, 18 Chile, 19 Colombia, 20 Mexico, 21 China, 22/23/24 = 0xfffe/0xfffd/0xfffc (Germany/USA/Japan, "no country"), 27 Turkey, 28 Thailand. Region-name table = 24 records at 0x1426770c0. Regions 11, 13, 14, 20 hold no shipped league and are handed out by spreadregions --plan own (deployed G39 world: region 11 = FL League 01..10, 13 = 11..20, 14 = 21..30, 20 = 31..39).
- Slot → country and region → country hard-coded lists: 0x14150d4c0, and the two slot lists stored as data (research log 2026-09-26).
- Free/available ids: competitions 256 ids (91 used, max id 141); regulations 300 slots (214 used, ids 16-bit; the date table covers ids 1-255); players 30,001 (27,927 used); coaches 1,300 (961 used); teams 750 (743 used) → 2,074 / 339 / 7 free slots that need no patch.
- Kit file naming: the engine splits the id — low bits are the number in the path, bits 14-16 pick a tag; ids 65536..81919 get the tag `_ACL_` and lose 65536 (club 72163's first kit = uniform/team/6627/6627_ACL_1st_realUni.bin).

### 2.11 Capacities, shipped → patched (docs/research/limits.md + log)
| what | shipped | with fl26caps |
|---|---|---|
| clubs (team table) | 750 (743 used) | 1,600 (1,536 is a hard wall elsewhere in the season generator) |
| coaches | 1,300 (961 used) | 2,600 |
| regulations | 300 (214 used) | 600 |
| competitions | 256 ids (91 used, max id 141) | ids one byte, unchanged |
| players | 30,001 (27,927 used) | 51,729 (cap ≡ 17 mod 32; 61,905 if the calendar moves) |
| match records / season | 13,000 | 46,000 |
| fixtures list | 2,000 | 8,000 |
| calendar day | 280 match ids | 792 (0.2.0) |
| menu regions | 24 of 29 slots | real ceiling 64 |
| competitions per season (header) | 100 | 127, or 192 experimental |
| per-phase standings tables | 600 | 599 (597 at 192) |
| edit block | 0x1877068 | 0x3d9cbe8 |
| second copy | 0x15b6d94 | 0x25a7cc4 |
Enforced in three layouts: the header bound is 13 × `cmp r32, 0x64`; the player cap must be ≡ 17 (mod 32) because of the memcpy; the block grows only by a multiple of 0x80 with size ≡ 0x68 (mod 0x80). 1536 is not written anywhere as a constant — it is sized by a data field (edit+0x1642a24) read through 0x1415765e0.

---

## 3. Sider Lua API surface
Sider 7 for PES 2021, doc version 7.4.1 (10 April 2026); bundled with this repo sider.dll 7.3.3.0. Runtime is LuaJIT (Lua 5.1). A module is a table with `m.init(ctx)` and `return m`, loaded by `lua.module = "x.lua"` from `sider/modules`. Sider globals: `log, memory, fs, zlib, audio, match, input, _FILE`. `luajit.ext.enabled = 1` adds ffi/bit; `match-stats.enabled = 1` enables `match.stats()`.

### ctx
`home_team`, `away_team`, `tournament_id`, `match_id`, `match_leg` (1|2), `match_info` (league = matches played; cup: 46 first round, 47 second round, 51 quarterfinal, 52 semifinal, 53 final), `stadium`, `stadium_choice` (65533 home, 65534 random, 65535 not chosen), `timeofday` (0 day, 1 night), `season` (0 summer, 1 winter), `weather` (0 fine, 1 rain, 2 snow), `weather_effects` (2 = enforce), `match_time`, `difficulty` 0-6, `extra_time`, `penalties`, `substitutions`, `substitutions_in_extra_time`, `kits`, `custom_evt_rbx` (since 7.3.0: the address of `sider_custom_event_rbx_hk`), `sider_dir`. Functions: `ctx.register(event_name, handler)`, `ctx.get_event_id(event_name)`.

### Events (handler signature → return)
- livecpk: `livecpk_make_key(ctx, filename) -> string|nil`; `livecpk_get_filepath(ctx, filename, key) -> absolute path|nil` (cached by key); `livecpk_rewrite(ctx, filename) -> string|nil`; `livecpk_data_ready(ctx, filename, data, size, total_size, offset, cpk_filename)` (`data` = buffer address; BGM.awb arrives in ~0x8000 chunks).
- match setup: `set_teams(ctx, home_team, away_team)`; `set_kits(ctx, home_kit, away_kit) -> nil|table|two tables`; `set_home_team_for_kits(ctx, team_id, is_edit_mode)`; `set_away_team_for_kits(...)`; `set_match_time(ctx, minutes) -> nil|integer`; `set_stadium_choice(ctx, stadium_id)`; `set_stadium(ctx, options)` (keys stadium, timeofday, weather, weather_effects, season); `set_conditions(ctx, options)` (same keys minus stadium; returning a table stops propagation); `set_match_settings(ctx, options)` (difficulty, extra_time, penalties, substitutions, substitutions_in_extra_time); `after_set_conditions(ctx)`; `context_reset(ctx)` (return to Main Menu, some Edit switches).
- content: `get_ball_name(ctx, ballname)`, `get_stadium_name(ctx, stadium_name, stadium_id, schedule_entry)` (schedule_entry = {tournament_id, match_info, home_team, away_team}), `trophy_rewrite(ctx, tournament_id)`.
- overlay/input: `show(ctx)`, `hide(ctx)`, `overlay_on(ctx) -> text, image, layout`, `display_frame(ctx)`, `key_down(ctx, vkey)`, `key_up(ctx, vkey)`, `gamepad_input(ctx, inputs)` (registering it disables gamepad.ini's automatic mapping).
- overlay layout keys: `text_color`, `background_color` ("RRGGBBAA"), `location` ("top"|"bottom"), `image_width`, `image_height`, `image_alpha`, `image_aspect_ratio`, `image_hmargin`, `image_vmargin`.
- no match-start / goal / substitution event exists in scripting.html (etrace.lua registers `goal_scored`, undocumented there); `show`/`hide`/`overlay_on` are the only overlay controls.

### memory (the only route into exe memory)
`memory.read(addr, n) -> string`; `memory.write(addr, str)`; `memory.guard(addr, len, fmt, default_value) -> {read, write}` (errors on mismatch); `memory.search(str, start_addr, end_addr) -> addr|nil`; `memory.safe_search(...)` (skips unallocated/guard pages); `memory.pack(format, number)` / `memory.unpack(format, str)` (little-endian; codes f, d, i64, u64, i32, u32, i16, u16, i8, u8, b, t); `memory.hex(value) -> string`; `memory.get_process_info() -> {base, sections[{name,start,finish}]}`; `memory.search_process(s) -> addr, section`; `memory.allocate_codecave(num_bytes) -> executable-protected address`. There is **no** documented hook/patch/trampoline/call-game-function API beyond these; hooking = `memory.search_process` + `memory.write` + `allocate_codecave` (see codeinject.lua, customevt1/2/3).

### other namespaces
`log(string)`; `fs.make_dirs(path)`, `fs.find_files(pattern) -> iterator(filename, "file"|"dir")`; `zlib.compress(data)`, `zlib.uncompress(data, uncompressed_size)`, `zlib.pack(data)` (WESYS: bytes 0-2 = 00 01 01, bytes 3-7 = "WESYS", bytes 8-11 compressed size, 12-15 uncompressed size), `zlib.unpack(data)` (WESYS-aware, otherwise passthrough); `audio.new(filename) -> object` (cannot be created in init) with `:play, :set_volume(0..1), :get_volume, :get_filename, :get_state, :pause, :finish, :fade_to(volume, seconds), :when_done(f)`, states created/playing/fading/pausing/paused/finished, formats WAVE/MP3/FLAC; `match.stats() -> {ptr, home_score, away_score, pk_home_score, pk_away_score, period(0-5), clock_minutes, clock_seconds, added_minutes}`; `input.set_blocked(block_flag, hard_block)`, `input.is_blocked() -> blocked, hard`.
Custom events (custom-events.html, 7.3+): handler `f(ctx, event_id, registers)`; `registers` keys are lower-case register names, values are little-endian binary strings; return nil/{} = no change, or a table naming only the registers to modify. Registration `ctx.register("custom:NAME", f)`, name must start with `custom:` and be unique across modules. Generator byte template (22 bytes): `53 | 51 | 48 BB <u64 sider_custom_event_rbx_hk> | 66 B9 <u16 event_id> | FF D3 | 48 83 C4 10 | C3`, called far with original rbx and rcx pushed; codecave variant writes `\xff\x25\x00\x00\x00\x00` + u64 codecave as an indirect jump. Worked hook site: PES2021.exe 0x140A6C54A (`test r8b,r8b` / `jne` / movss from 0x142650D08) — found with `memory.search_process("\xf3\x0f\x58\xc2\x0f\x2f\xd8\x0f\x93\xc0\xc3\xf3\x0f\x10\x05")` then `addr = addr - 0x57 + 0x4a`; `r8b` selects normal vs extra time and `al` = half over. Neither `ctx.custom_evt_rbx` nor the event id is fixed — both are per-session.

### sider.ini keys (readme.html)
`start.game`, `exe.name`, `free.side.select` (0), `livecpk.enabled`, `debug` (0), `close.on.exit` (0), `start.minimized` (0), `cpk.root` (repeatable, checked in listed order, first match wins), `lua.enabled`, `lua.module` (repeatable, files in `modules`), `lua.gc.opt` ("step"), `jit.enabled` (1), `overlay.enabled`, `overlay.on-from-start` (0), `overlay.location` ("bottom"), `overlay.font-size` (0 = auto), `overlay.font` ("Consolas"), `overlay.vkey.toggle` (0x20), `overlay.vkey.next-module` (0x31), `overlay.vkey.prev-module` (0xc0), `overlay.background-color` ("102010c0"), `overlay.text-color` ("80ff80c0"), `overlay.image-alpha-max` (1.0), `overlay.block-input-when-on` (0), `overlay.gamepad-input-blocking.enabled` (1), `save.folder` (redirects EDIT00000000, SYSTEM00000000, GRAPHICS00000000, CUP*, LG*, ML*), `vkey.reload-1` (0x10), `vkey.reload-2` (0x52), `game.priority.class` ("above_normal"), `luajit.ext.enabled`, `match-stats.enabled`. gamepad.ini: `gamepad.poll-interval-msec` 200, `gamepad.overlay.poll-interval-msec` 32, `gamepad.stick-sensitivity` 0.6, `gamepad.overlay.toggle-1` RT, `toggle-2` LT, `next-module` LT, `prev-module` RT, `gamepad.dinput.enabled` 0, `gamepad.xinput.enabled` 0, `directinput.map`, `gamepad.keyboard.mapping`.

### sider/modules inventory (33 .lua files)
env (dump _G/ctx), kitrewrite (livecpk_rewrite), filedump / filedump2 / facedump / cpkdump (livecpk_data_ready → memory.read → fs.make_dirs), tracer (log every read), stadswitch (set_stadium/set_conditions for tournament 86), timeaccel (set_match_time), gc64test (ffi 1 GiB allocs), zlibtest (zlib round-trips), snow (set_conditions), camera (memory.search_process/write + overlay + gamepad), trophy (trophy_rewrite + livecpk keys + overlay), overdemo / colorsdemo2 / overlay_colors_test (overlay_on return forms), audiodemo / audiodemo2 / cr7_audio (audio object), mstats (match.stats in overlay), matchset (set_match_settings), pointers (reads the MATCH_INFO struct via ctx.mis + ffi: `memory.read(p+0x13c, 0x46)`, `memory.read(p+0x690+0x13c, 0x46)`), inputdemo (key/gamepad events + input.set_blocked), fsdemo (recursive fs.find_files), customevt1 (inline generator patch), customevt2 (codecave + indirect jump), customevt3_setup / customevt3_use (installs and consumes custom:check_end_of_half), codeinject (allocate_codecave + redirect a call), jittest (jit.status), etrace (event tracer), netblock (blocks pes21-x64-gate/stun.cs.konami.net and skips LiveUpdate via livecpk_get_filepath).

---

## 4. Fox Engine file formats covered by the local tools
Roots: PFT = /Users/Adam/Documents/pes2021/pes-file-tools-master, GANI = /Users/Adam/Documents/pes2021/pes-gani-master.
| format | what | handling script | header / record / compression |
|---|---|---|---|
| .fpk / .fpkd | Fox asset pack, flat name→blob | PFT/lib/pes_file_tools/fpk.py; PFT/tools/fpk/pes-fpk-pack.py, pes-fpk-unpack.py | 48 B header `< 6s B 3s I 18x I I I I`: magic `foxfpk`, type B (`d` = .fpkd), magic `win`, fileSize, 18 pad, unknown1 (must be 2), fileCount, referenceCount (0), unknown2 (0); 48 B entry `< QQQQ 16s` = contentOffset, contentLength, filenameOffset, filenameLength, md5(name); entries from 0x30; content and name buffers 16-byte aligned; write sorts by name |
| UniformParameters (kit configs) | kit-config blob pack, usually inside WESYS | PFT/lib/pes_file_tools/uniparam.py; PFT/tools/uniparam/pes-uniparam-{pack,unpack,edit}.py | 8 B `< II` = entryCount, entryOffset(8); 12 B entry `< III` = contentOffset, contentLength, filenameOffset; NUL-terminated UTF-8 names; content 16-byte aligned; whole buffer first through zlib.tryDecompress; writer emits uncompressed |
| .ftex | Fox texture | PFT/lib/pes_file_tools/ftex.py; PFT/tools/ftex/pes-dds-to-ftex.py, pes-ftex-to-dds.py | 64 B `< 4s f HHHH BB HIII BB 14x 8s 8s`: `FTEX`, version f, pixelFormat, width, height, depth, mipmapCount, nrt, flags, unknowns, textureType, ftexsCount, pad, hash1, hash2; versions 2.025-2.045 accepted (writer 2.04 if pixelFormat > 4 else 2.03); 16 B mipmap record `< I I I BB H` = offset, uncompressedSize, compressedSize, index, ftexsNumber, chunkCount; 8 B chunk header `< HH I`; chunk = raw zlib; writer chunkSize 1<<14, zlib level 9, frames padded to 8; pixel formats 0-4, 8-15 |
| .dds | interchange side of ftex | PFT/lib/pes_file_tools/ftex.py | 128 B `< 4s 7I 44x 2I 4s 5I 2I 12x` (magic "DDS ", headerSize 124, flags, height, width, pitch, depth, mipmapCount, pixelFormatSize 32, flags, fourCC, bit masks, caps1/2) + 20 B DX10 header `< I 16x` |
| .cpk | CRI CPK archive | PFT/lib/pes_file_tools/cpk.py; PFT/tools/cpk/pes-cpk-{pack,unpack}.py | 16 B outer `< 4s I Q` (name 'CPK '/'TOC '/'ETOC', unknown, length); 32 B **big-endian** inner `> 4s IIII IHHI` (@UTF, bodyLength = length-8, rowsOffset, stringsOffset, dataOffset, tableNameID, columnCount, rowLength, rowCount); 5 B columns `> B I` (datumType = flags & 0x0f, storageType = flags >> 4); inner table XOR-obfuscated unless it starts @UTF; read uses hardcoded effectiveContentOffset 0x800; writer writes `(c)CRI` at 0x7FA, alignment 0x800, Version 7, Revision 14, Sorted 1, EnableFileName 1, CpkMode 1, Codec 0, Tvers "pes-file-tools", no CRCs |
| CRILAYLA stream | CRI compressed payload inside .cpk | PFT/lib/pes_file_tools/crilayla.py | 16 B `< 8s I I` = "CRILAYLA", uncompressedSize, prefixOffset; prefix 0x100 bytes at 0x10+prefixOffset; bitstream read LSB-first backwards; 1 bit ref flag → offset = read(13)+3, length 3 + chunks [2,3,5,8] then 8 while chunk+1 == 1<<chunkSize; literal 8 bits; output filled back-to-front |
| .fsop | XOR-obfuscated shader pack (vertex+pixel DXBC per name) | PFT/lib/pes_file_tools/fsop.py; PFT/tools/fsop/pes-fsop-{pack,unpack}.py | no magic; cipherValue 0x9c (`b ^ 0x9c`); entry = u8 nameLength (len+1), name, NUL, u32 vertexLength + bytes, u32 pixelLength + bytes; writer sorts names |
| WESYS / .zlib container | 16 B wrapper around a raw zlib stream | PFT/lib/pes_file_tools/zlib.py; PFT/tools/zlib/pes-zlib-{compress,decompress}.py | `< 3B 5s II` = 0x00, 0x10, 0x01, "WESYS", compressedLength, uncompressedLength; detection by bytes 3-7; payload = buffer[16:]; tryCompress writes the header only when compressed+16 < original, else stores verbatim |
| .mtar | Fox animation clip table (body_anime_fileN.mtar) | GANI/pes_gani/pesmtar.py; CLI GANI/pes_gani/__main__.py | `< IIHH` = sig, count, nbones, nchan + 20 B pad; entries 16 B from 0x20, `< IiII` = hash, id, addr, size; header reports bones=21 channels=29 but clips use 20 bones / 27 channels; MTAR only (no SMTAR anywhere in either repo) |
| gani clip | one animation blob | GANI/pes_gani/pesmtar.py | `< III` = sig, node_off, size; motion header at node_off+0x70 (= gani+0x90) `< 5I` = trackGroups, channels, timebase/flags, frameCount, unk; trackGroups × u32 offsets; track group = u32 hash, u8 channelCount, 3 pad; channel 8 B `< IhBb` = dataOffset, i16 channelIndex, u8 flags, i8 bitSize; bitSize 12/20 = rotation (3 × bitSize fractions, 3 sign bits, 8-bit frame step; last key has no step), bitSize 16 = translation (3 half floats + i8 step); HALF_ANGLE_SCALE = pi/2, POS_SCALE = 0.01 (cm), FPS = 30.0; quaternions [x,y,z,w], sign-continuous; keys sparse (every 3-4 frames), --dense interpolates |
| .ask | skeleton | GANI/pes_gani/pesmtar.py | `< ii` = version, count; 44 B bone records (name_off, parent at +4, pos 4 floats at +12, rot 4 floats at +28); name at p+4+name_off, ascii NUL-terminated |
| .frig | rig → gani channel map | GANI/pes_gani/pesmtar.py | `< 8I`, n_units = h[3], n_chan = h[4]; unit offset table at 0x20, ends = offs[1:]+h[7]; unit u16 array = kind, _, nch, nb, pb, pu (0xFFFF = None); start = 8 if unit size 32 else 24 (64-byte IK limb units carry 16 B axis data); sum of nch must equal n_chan |
| clip_name_map.json | shipped clip names, 28,737 lines | GANI/pes_gani/__main__.py, GANI/clip_name_map.json | `{name: {hash, id, mtar, frames, info}}`, e.g. run_2_0 → hash 1914981404 |
| Fox StrCode32 | clip-name hash (CityHash64 v1.0.3 + Konami seeds) | GANI/pes_gani/foxhash.py | k0..k3 = 0xc3a5c85c97cb3127, 0xb492b66fbe98f273, 0x9ae16a3b2f90404f, 0xc949d7c7509e6557; strcode64 = h16((city64(b + NUL) - k2) & M, (b[0]<<16)+len(b)) & 0xFFFFFFFFFFFF; strcode32 = that & 0xFFFFFFFF; vectors 1914981404 (run_2_0), 1649381241 (kick_long_4_0_inside_y0_000_punch) |
CLI: PFT tools are hand-rolled sys.argv parsers (`python tools/<group>/<name>.py`), GANI is argparse with subcommands `list`, `names`, `export`, `selftest` (docs mention `info` but no such subparser exists).
Engine-facing facts: every PES/Fox container is little-endian except the CRI @UTF inner table; alignment 16 (fpk, uniparam), 8 (UTF strings/data, ftex chunks), 0x800 (CPK); FPK stores md5(name) and verifies it; clip identity is Fox StrCode32; gani channels are not 1:1 with bones (sk_shoulder_*/sk_upperarm_* live inside type-8 arm-chain units); 4,105 of 4,389 clips named (93.5%) on PES 2021 dt13_all.cpk.

---

## 5. Engine architecture statements worth knowing for a reimplementation
- The executable keeps every club, coach, competition and fixture in **fixed-size tables inside its own memory**, in one allocation (the "edit block", 0x1877068 B) laid out players → teams → regulations → coaches → fixtures → rec596, with literals for the allocation size, every bounds check (`cmp esi, 750` style) and every loop stride. Array sizes are **derived, not stored**: the counts at edit+0xd0bce8 are recomputed at load from the pesdb tables (builder 0x1414f1480, count helper 0x14125f2c0, bound `cmp edx, 0x1c`, names 0x1434d6630, sizes 0x1428bb100). Every pesdb .bin is read once at load into the block; nothing later reads a file again.
- Entering a mode (Master League/League) builds a **second copy** of those arrays (constructor 0x141401060, filled by 0x1414016b0, called from 0x140afbc50 / 0x140b0eb10, size from a virtual on the mode object because there are two variants: 0x140afd660 builds the other with 750 teams / 750 coaches / 180 regulations / 1,750 fixtures / 12,360 rec596 / a 30,000-player vector 0xadf348). The mode copy's team array starts at +0x50, so its accesses are small displacements indistinguishable by value; its layout is teams +0x50, coaches +0x133a30, regulations +0x1f2110, fixtures +0x22bc80, rec596 +0x329b00, competitions80 +0x1049b3c, x250 +0x10b9588, players vector +0x11403b8.
- Pre-biased displacements: the mode-copy filler does `mov rsi,[rax+0x48]` / `lea rdi,[r14+0x50]` / `sub r15, r14` and then addresses the block's team array through `lea rcx,[r15+0xadf46c]` (= 0xadf4bc − 0x50), so a value-range scan misses it (0xb18fdc and 0xa20d8c land inside the wrong arrays). References must be attributed by what the base register holds (tools/attrib.py, forward abstract interpretation over EDIT and args A0..A3; tools/patchset.py refuses to emit a relocation set while any site is unattributed).
- Only two rules identify the block: (a) a register that forms +0xd0bcec or +0xd0b0ec is the block; (b) the out-of-range fallback pairs an array with its dummy within a few bytes (`cmp edx,0x2ee; jb ok; lea rax,[rcx+0xd0b0ec]; ret`). A scaled index names the array (`imul rcx, rax, 0x690` + `add rcx, 0xadf4bc` is unambiguous).
- There is no RTTI on the scheduler classes and no static calendar tables: the format template (53 values) and the calendar template (9 values) are read from the regulation and **interpreted in code** (the calendar template's only real handler is the date predicate 0x14134c29e, which handles just templates 0, 2 and 3; an unused value is a value with no handler, not a blank slate).
- .data holds a **task registration table** of 1422 4-qword entries {factory, "Class::CreateTaskUnit", "Common/TaskName", 0}; each entry jumps to a thunk that allocates a 0xa0 object, calls the base ctor 0x1413118b0 and stores a primary (e.g. 0x1428d1d08) and a secondary vtable (at +0x70). The engine dispatches through vtables at nearly every level, so a downward direct-call walk from a named task reaches the factory's 16 functions and never the data it touches (tools/reach.py). Naming this code has to come from the data side.
- Master League is almost entirely **code on a data layer**: data-backed are managers (Coach.bin), squads/players/ratings/growth (Player.bin, PlayerAssignment.bin), clubs/kits/starting finances (Team.bin), tactics/formations, stadiums/derbies, competitions. Pure code with no table: transfer and negotiation behaviour, club finances over a season (sponsors, gate, prize money, wages), training/skill training/youth, scouting, coach missions/philosophy/hall of fame. The shipped data surface is 1,517 distinct cpk_dat paths; the only shipped parameter file among them is cpk_dat/common/parameter/MatchVisualSetting.json, and the 234 constant/*.json files belong to the developer tree (DevelopData/), not the shipping game. There is no ML configuration file.
- Scheduling is compiled-in: a rulebook id is looked up in a switch in the exe which copies a fixed 12-byte-per-round date list (a league gets 38, the shipped domestic cup ten); ids absent from the switch fall through to an entry that writes nothing, so the competition exists and shows in menus but is never scheduled, silently. Registration into a season is likewise driven by lists compiled into the exe (a fixed include list of calendar-year competitions at creation; a case table over ids 2..175 at each registration date). Progression is a switch over ids 2..0xaf; anything above 175 takes the default (nothing). Kinds 2, 5, 6 build no fixtures at all; a group master (kind 2) is entered but its groups are only built by register_all walking rows whose parent +0x76 names it. The fixture door builds for leagues (kind 1), knockouts (kind 3) and kind 4.
- Pairings are **arithmetic, not a table**: 0x1413f3e00 is the circle method inline (grid[legs][N][N] pre-filled {0x37, 2}, matchday = (i+j) mod (N−1) plus (N−1)*leg, second leg flips home advantage); matches per club are computed (rounds × (N−1)), the club count comes from the +0x170 handle list, and the day counter is the day of the calendar year (365, rollover at New Year, an ML season starting day 212 at the end of July). Division is a 2-bit runtime field; promotion/relegation are decided by the link fields +0x7c/+0x7e, not by the division number, and both relegation tails are hard-coded to the bottom three.
- The engine has no ASLR; addresses are stable between runs and machines, which is what makes absolute byte patching viable at all. It kills itself under a debugger (tools/vecscan.py reads a running game instead of attaching one). Allocator is jemalloc with no fill support. Repeated "crash at 0x1484ed4c0" is heap corruption, not a bug at that address; the same address is also the shipped generation crash (it happens with no modules and no patch set). A fault offset from Event Viewer plus 0x140000000 is the absolute address, and the section .trace (39 MB of unpacked game code) is where every reasoned crash lives; .impdata (380 MB) is the protector's packed blob and is not decodable x86 as it sits on disk.

---

## 6. Sources read, and what could not be read
Read in full or in relevant part (all under /Users/Adam/Documents/pes2021): FootballLife-new-leagues-main/docs/research/{how-it-works.md, limits.md, league-phase-swiss-decode.md, player-record.md}; FootballLife-new-leagues-main/docs/research/research-findings.md (13,684 lines: structured sections 32-1624 plus the log entries for 2026-09-12..2026-09-27, incl. lines 1625-13684 sampled by grep plus targeted reads); FootballLife-new-leagues-main/docs/developers/{for-developers.md, by-hand.md} (via prior notes), docs/developers/fork/{code-map.md, world-file.md, newlife-format.md, modules.md, recipe-keys.md, building.md, testing.md, club-world-cup-32.md}, docs/developers/mod-studio.md, docs/README.md, tools/native/README.md; sider/doc/{scripting.html (1,853 lines, full), custom-events.html, readme.html, history.txt, tournaments.txt}, sider/modules/*.lua (33 files), sider/gamepad.ini; pes-file-tools-master/README.md + tools/**/*.py + lib/pes_file_tools/*.py; pes-gani-master/README.md + pes_gani/*.py + clip_name_map.json.
Not available / not read:
- **Absent from the repo** (referenced everywhere but not checked in — they are generated artifacts): docs/pesdb-schema.txt (28-table schema), docs/regulation-field-map.txt (25-row record→runtime map), docs/competition-slotmap.txt, docs/competition-slot-ceiling.md, docs/task-registrations.txt (the 1,422 names). Their generators (tools/regmap.py, tools/tasktable.py) are also not checked in; only tools/pesdb.py is. All five were reconstructed above from the research log and pesdb.py.
- eFootball-PES-2021/ was not read (out of the stated source list); no PES2021.exe binary was opened, so every address above is as documented, not re-verified by disassembly.
- sider/doc/install-with-patcher.html and sider/patcher/* were not read; sider.dll itself was not disassembled.
- The changelog/ release notes and faq.md (682 lines) were skimmed for addresses only; they contain none.
- Two subagent tasks ran out of their assigned scope and returned nothing usable: "Extract recent findings addresses" and one duplicate of the fork-docs brief; their intended ranges (research-findings.md 1622-end, docs/developers/fork/*) are covered instead by the reads and the fork/format subagent results above.
- A caveman plugin truncates shell output in this session, so every listing here came from the read/glob/grep tools; directory listings (bash) were not trusted for content.
- Unresolved in the docs themselves (§11 of research-findings.md): the fixture generator (does a new league schedule when it reuses an existing country's calendar template?), the EDIT serialiser, the region name/flag tables in the menus, what decides which leagues the League/ML menu offers, the target-type→competition mapping for European qualification, and what the 1,536 club wall actually counts.

