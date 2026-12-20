# External reference review: PS5 / Windows-compatibility projects (session 138, 2026-12-20)

Read-only review requested by the user (session 138). No production code, S1b criteria or runtime programme changed. Sources were
cloned shallow into `private-reference/external/s138/<repo>/src` (never built or run). External GPL / LGPL code stays there; nothing was
copied into this repository. Every claim below cites the file read; README statements are marked as such.

| Repository | Commit (HEAD, date) | Licence | What it is (from source) |
|---|---|---|---|
| youss17x/SP-FL-27-PS5 | db1cd09e6861 (2026-12-17) | GPL-3.0 | A PS5 homebrew launcher ("PPSA27027") running Windows Football Life 2027 and PES 2021 under prospero-win: settings UI (`spfl27_console.c`), installers (`spfl27_tools.h`), and an in-process Sider loader / input bridge (`sider_loader/version.c`, `sider_loader/spfl_hud.h`) |
| mpereiraesaa/prospero-win | 18115ce13e07 (2026-11-01) | LGPL-2.1-or-later (`LICENSING.md`) | Wine-based Windows compatibility runtime for jailbroken PS5: Wine launch and prefix (`native/pw_wine_*.c`), PS5 video / audio / pad / OSK back ends (`native/pw_*_ps5.c`), x86-32 translator, diagnostics (`native/pw_diagnostics.c`), scripted input (`src/pw_script_input.{h,c}`) |
| mpereiraesaa/PS5_Vulkan | 27f6d6174891 (2026-10-28) | GPL-3.0 | Mesa RADV with a PS5 winsys (AGC / VideoOut) plus a hardware probe harness (`probes/`), toolchain ps5-payload-dev/sdk |

All three target a jailbroken PS5 (payload toolchains). This project does not use exploits or jailbreak tooling; the review covers
techniques only.

## Boundaries found (hard rules)

- `SP-FL-27-PS5/src/spfl27_tools.h:1003-1006` installs a user-supplied `PES2021.exe` together with `steam_api64.dll`, `steamclient64.dll`
  and `sdkencryptedappticket64.dll` into the game folder as a "PES 2021 Update". The provenance and state of that executable and of
  the Steam / DRM files are not stated in source. Under CLAUDE.md (never remove, bypass or emulate the protector) nothing from that path
  is usable here, and no file from that project enters our VM or tools.
- `sider_loader/version.c:207-260` rewrites the live game's import address table (ws2_32 `getaddrinfo`, `GetAddrInfoW`, `gethostbyname`,
  `connect`, ordinals 52 / 4) to redirect online servers. That is an executable patch of the protected process; our probes stay
  read-only (cdb breakpoints, memory reads) and never write the game's code or IAT.

## Findings by topic (new vs already held)

1. **Runtime instrumentation, DLL injection, IAT / inline hooking.** Source: a `version.dll` proxy forwarding to `version_real.dll`
   (`version.c:33-60`), IAT rewriting of the game and of `sider.dll` (`version.c:207`, `version.c:398` DWrite), a 14-byte
   `jmp [rip+0]` inline hook with trampoline on `XInputGetState` inside the XInput DLL (`version.c:429-480`), a D3D11 vtable hook for
   an overlay (`spfl_hud.h:5`). Cross-check (pinned exe import table, read this session): `PES2021.exe` imports ws2_32 #4, #52 and
   `getaddrinfo`, `dinput8!DirectInput8Create` and three `xinput1_3` ordinals, so these are real load / hook points of our binary.
   **Already held:** debugger-based probes (cdb on the Unraid VM, `src/tools/vm.sh`, probe generators), Sider's own MinHook-based
   mechanism (sider7, read under MIT). **New:** none needed for S1b; a proxy-DLL loader is a known alternative to a debugger but writes
   into the process, which our probes deliberately avoid.
2. **Scripted input, runtime diagnostics, crash / address reporting.** `prospero-win/src/src/pw_script_input.h:1-24` defines a
   line-based timed replay (keys, mouse, XInput pad buttons / sticks, millisecond times) with an optional `sync` line that starts the
   replay when given text first appears in a log file. `native/pw_diagnostics.c:16-30, 374-398` is a lock-free buffered logger with an
   async-signal-safe fault line (`signal`, `addr`, `rip`, module segment + offset). **Already held:** cdb fault handling and probe logs
   (crash address via the debugger), deterministic replay of game RNG offline. **New and useful:** unattended input replay keyed to a
   log or memory event, which our VM probes lack (the user drives every Proceed). A Windows-native equivalent (our own code: a virtual
   XInput device or `SendInput` to the game window, triggered by a cdb log line) would let long simulation legs (rows 13, 28) run without
   the user. Reimplement from the idea only (LGPL).
3. **Sider integration and match-engine instrumentation.** The loader waits for the game window, then loads `SiderAddons\sider.dll`
   (`version.c:1-6`, matching sider.exe's `WH_CBT` timing), and maps DualSense buttons to Sider keys with `SendInput`
   (`version.c:523`); a second hook blanks game XInput while the Sider overlay is open. No match-engine code or addresses: nothing for
   the ME milestone beyond "Sider loads in-process after the window exists, after dinput8 mods", relevant to mod-compatibility tier 3
   (executable hooks) documentation. **Already held:** sider7 reading, livecpk conventions (guide 9.3).
4. **Windows API dependencies and platform abstraction.** prospero-win documents and implements what a Windows game needs on a
   non-Windows host: Wine for 64-bit PE (`native/pw_wine_library.c`, `pw_wine_prefix.c`), DXVK / Zink graphics, a PS5 pad / HID / OSK
   layer, a display and audio back end. For our port this is a list of OS services the original game touches, not a design to follow:
   our engine already keeps platform code out of `src/engine` / `src/game` and runs natively. **New:** the Wine DLL overrides SP-FL-27 sets for
   PES 2021 (`spfl27_console.c:1494`: d3d8..d3d11 / dxgi native, d3d12 / amd_ags builtin, version and dinput8 overrides) are a small,
   concrete inventory of the game's runtime DLL surface (prospero-win `COMPATIBILITY.md` and `docs/WINE_INTEGRATION.md` not read in full).
5. **Master League save handling and remote automation.** SP-FL-27 copies `EDIT00000000`, option files and ML saves with `.bak`
   backups (`spfl27_tools.h:904-1015, 1132-1157`) and offers a LAN HTTP "career and save bridge" on port 8027 (`spfl27_console.c:94`,
   README). No decryption or save-format code was found. **Already held:** decryption of all twelve ML saves on the VM (session 81),
   MD5-verified save backups in every probe stage script, the port's own save format. **Nothing new.**
6. **Future native or compatibility-based PS5 deployment.** Two routes exist in the community: run the original Windows game under
   prospero-win (SP-FL-27 does this for PES 2021), or build a native PS5 program against the payload SDK with Vulkan through PS5_Vulkan's
   RADV port (`README.md`). Both need a jailbroken console. For this project's portable engine the second route is the only one
   compatible with our rules (no original executable, our own renderer), and it would need the UI / renderer milestones first;
   GPL-3.0 RADV would have to stay a separately distributed system component. Recorded as a deferred option, not a plan.
7. **Reusable techniques for our runtime probe infrastructure.** (a) Event-triggered scripted input (topic 2). (b) The
   async-signal-safe fault line format (no allocation, `write` only) for our own host crash reports. (c) PS5_Vulkan's "probe harness
   that proves one capability at a time on hardware" (`probes/*`, `docs/CTS_GAPS.md` with an owner per gap) mirrors our
   capture-register discipline; nothing to adopt.

## Cross-platform / database coverage

Windows: the pinned exe's import table was read for the hook points (topic 1). The IDA database and the PS4 reference were not
needed: none of the three projects names or patches game functions (no addresses, signatures or symbols of PES 2021 code in the
sources read), so there is nothing to map.

## Licensing

GPL-3.0 (SP-FL-27-PS5, PS5_Vulkan) and LGPL-2.1+ (prospero-win): read only; no code, constants or tables copied. Any future input-replay
or diagnostics tool in this repository is written from the documented idea, with a note naming this report as the idea's source.
Kept separate under `private-reference/external/` (private backup only, not this repository's history).

## Prioritised research leads

S1b (runtime programme; none changes acceptance criteria):
1. **Unattended VM legs:** design a Windows-side input replayer (own code) driven by a cdb log line or a memory condition, to run the
   long simulation legs (row 13 January pass from 26/6/2022, row 28 from the 16/3/2021 save) without the user pressing Proceed. Check
   first that the game accepts virtual XInput or `SendInput` while focused on the VM desktop. Needs the user's agreement before first
   use (it drives the original game).
2. **Probe hygiene:** keep the Sider and online mods (dinput8 / version proxies) out of the probe VM's game folder, since they hook the
   same imports (ws2_32, xinput1_3, dinput8) and would perturb captures; document this in the probe stage checks.

S2 (architecture and quality audit):
3. Use prospero-win's DLL-override list and pad / OSK abstraction as a checklist of OS services the original touches, to confirm the
   port's platform layer covers each consciously (input, audio, display, files, network), without Windows types in `src/engine` /
   `src/game`.
4. Host crash reporting: adopt the async-signal-safe fault-line pattern (own code) in the Mac host.
5. Mod compatibility tier 3: document that Sider loads in-process after the window exists and after dinput8 mods (load-order
   evidence from `version.c`), as input for the stable extension API.

Deferred (after UI and renderer): native PS5 build route through the payload SDK and RADV, kept outside our tree for licensing.
