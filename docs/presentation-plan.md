# Presentation: how the original's picture is to be studied and rebuilt

Planning only, for the presentation stage (user, 2026-12-26; decisions in `docs/user-decisions.md`). Nothing here is work for S2, MD1 or the match engine's slices. State of the file formats: appendix of `docs/s1-assessment-2026-12-26.md`.

**Aim:** the original's rendering is understood from evidence (shaders, materials, light, shadows, cameras, grass, crowd, post-processing) and rebuilt with our own portable renderer. It is not imitated by eye.

What is said below about tools comes from general knowledge and has not been tried here. The first test has to confirm it.

## Rules

1. **Protection.** A capture tool hooks into the running game. It is used offline and only in the lab copy. If Denuvo or the startup protector objects, the work stops there and no way around it is looked for.
2. **Shaders and captures belong to Konami.** Captures, exports and translated shaders stay in `private-reference/`. The program either has shaders of its own, written from what was learned, or translates the shaders of the user's own game files on the user's machine.
3. **Menus first,** then camera, pitch and players; crowd, grass and post-processing last.
4. **Original material definitions,** shader parameters and the role of every texture are kept as in the game's files wherever practical, so that mods of textures, models and materials for PES 2021 and Football Life can work. Slot numbers of a graphics library stay outside the core. Mods that hook into Direct3D itself cannot carry over. Compatibility is claimed only after a test.
5. The renderer was chosen on 2026-12-29: SDL3 GPU (guide 10.2, register UI-R1).

## Tools to be tried, in this order

| Tool | Use | Remark |
|---|---|---|
| RenderDoc with its Python interface | single frames: draw calls, shaders, buffers, textures; capture, export and comparison by script wherever practical | first choice; Direct3D 11 captures need Windows to be replayed |
| IDA and Ghidra | where values such as camera, light and material parameters come from | in use |
| Tools of the community for FMDL and Fox Engine files, Blender add-ons | reading models and materials | licence first; read, not copied, unless it allows it |
| Shader tools (disassembly, translation between the systems' formats) | reading compiled shaders; translating them at run time | see "Shaders at run time" |
| apitrace | sequences of frames, for effects that build up over time | second for single frames, first for sequences |
| Intel Graphics Performance Analyzers | reserve | made mainly for Intel graphics; whether it is still kept up is to be checked |

## How a picture is verified

The visual counterpart of the runtime probes. The lab copy already repeats a match frame by frame, so the same frame can be captured again.

| Step | Compared | Standard |
|---|---|---|
| 1 | inputs: camera, light and material values, which texture in which role | almost exact, tolerance written down |
| 2 | intermediate buffers: depth, normals, colour before light, shadows | a written tolerance for each |
| 3 | the final picture | a perceptual measure, never equal pixels: graphics cards and libraries differ |

**Over time:** animation blending, camera tracking, replays and transitions are states of the engine and are verified by numbers per frame, like the match. Only effects of the picture itself (motion blur, exposure, smoothing over frames) are compared as sequences of frames.

## Shaders at run time

To be answered, and to be part of the comparison of bgfx and SDL3 GPU (UI-R1): can the shaders of the user's own game files be translated on the user's machine, for Windows, macOS, Linux, Steam Deck, Android and iOS? First question: do they lie readable in the game's files or inside the program? Expected, not checked: SDL3 GPU takes common compiled formats directly, bgfx its own.

## Analysis on the Mac

Expected: captures cannot be opened there, but a script on the test machine can export each one once (list of draw calls, buffers, textures, shaders) and everything after that runs on the Mac from the export. The first test shows whether that holds.

## The three-hour study at the start of the UI stage

The limit stays three hours for everything together.

1. **Capture test, four questions only:** can RenderDoc capture one frame of the lab copy; can a script export it; can the export be analysed on the Mac; where do the shaders lie?
2. Menu flow, and one package with one model, as proposed in the assessment.

What does not fit is reported and not added. All else on this page is planned after the study, with hours and acceptance criteria.
