# Which library should draw the game: bgfx or SDL3 GPU (stage UI-2, 29 December 2026)

A paper for the user's decision (register UI-R1). **Nothing is chosen yet.** The recommendation is at the end.

## In short

Both libraries draw the original's menus correctly, on the Mac and on Windows, and both are fast enough by a wide margin. The picture does not decide this. What decides it is how
each one deals with the original's own shaders (the small programs in the game files that tell the graphics card how to draw), what each one adds to the project, and how well each one
serves Android.

## What was compared

Three real menus of the original (main menu, career main menu, line-up), built from the user's own game files by the layout player of UI-1. Each library got the same list of triangles
and pictures. The result was read back from the graphics card and compared, pixel by pixel, with the project's own software drawer, which is the reference.

One small trial program per library: `src/tools/ui_trial/sdl_trial.cpp` and `bgfx_trial.cpp`. They are not part of the game or of the normal build.

## Tested

Machines: this Mac (Metal), and the Windows test machine with an Intel Arc B580. Versions: SDL 3.4.22, bgfx 1.178 (interface version 178).

| | SDL3 GPU | bgfx |
|---|---|---|
| Mac, Metal: largest difference in any pixel | 2 of 255 | 2 of 255 |
| Windows, Direct3D 11 | not offered | 2 of 255 |
| Windows, Direct3D 12 | 2 of 255 | 2 of 255 |
| Windows, Vulkan | 2 of 255 | 2 of 255 |
| Mac: one picture of the main menu / line-up on the screen, without waiting for the screen | 1.7 / 1.5 ms | 3.0 / 1.3 ms |
| Windows: the same, Direct3D 11 | not offered | 1.8 / 0.7 ms |
| Windows: the same, Direct3D 12 | 1.4 / 0.9 ms | 2.2 / 1.6 ms |
| Windows: the same, Vulkan | 1.2 / 0.5 ms | 1.0 / 0.5 ms |
| Windows: start until the first picture of the main menu, first run / second run, Direct3D 12 | 4.0 / 2.5 s | 1.5 / 0.9 s |
| Windows: the same, Vulkan | 0.7 / 0.4 s | 0.7 / 0.7 s |

- Sixty pictures a second leave 16.7 ms for each. Every value is far below it. With the screen's rhythm both hold it in the median on Windows; about one picture in a hundred took two
  steps of the screen with both, so this comes from the machine and not from the library.
- Main menu and line-up were compared on Windows; the career main menu only on the Mac.
- The differences of 1 and 2 of 255 are rounding at the edges of scaled pictures.
- **The times are rough.** The Mac was running the project's full test pass at the same time. The slow start of SDL on Direct3D 12 comes partly from the trial itself, which makes a separate
  buffer for every picture; how much was not measured.

### The original's own shaders

The four shader files of the game hold 2,128 shaders, 1,219 of them different (962 for pixels, 257 for corners). All are in the format of Direct3D 11.

| Step | Result |
|---|---|
| translated to the common format of Vulkan (SPIR-V) | 1,219 of 1,219 |
| from there to Metal, and accepted by the Mac's compiler | 1,219 of 1,219 |
| from there to the text form for Direct3D 12 | 1,219 of 1,219 written, 1,214 accepted by Windows' own compiler |
| all translations together | a few seconds of the user's machine, once |

The five that Windows refused fail for two reasons: packed inputs whose name is used twice (three shaders), and a fault inside that compiler (two shaders). Microsoft's newer compiler was not tried.
**Accepted does not mean correct:** only one of these shaders was used for drawing.

That one is the original's menu shader. It drew the line-up in each library, and the result equals the reference (never more than 1 of 255 on the Mac and 2 on Windows):

| | SDL3 GPU | bgfx |
|---|---|---|
| Mac | the translated text is handed over as it is | only after exchanging the text inside a file of bgfx's own format by hand |
| Windows | translated, for Direct3D 12 and for Vulkan. The original's code as it is does not fit SDL's documented numbering of resources | the original's code without any translation, for Direct3D 11 and 12, again by exchanging the content of such a file |

bgfx documents one way only: its own shader language and its own compiler, used before the game is shipped. The exchange works today, but nothing promises that it works after an update.
SDL documents that it takes the finished formats directly, and offers a library for translating on the user's machine.

This matters because the shaders must never be shipped with the project: they have to come from the user's game files, and mods may bring their own.

## Only read in the documentation, not tested

| | SDL3 GPU | bgfx |
|---|---|---|
| Windows | 10 or newer, with Direct3D 12 or Vulkan | 7 or newer, with Direct3D 11 or 12, Vulkan or OpenGL |
| macOS | 10.14 or newer | 13 or newer |
| Linux, Steam Deck | Vulkan | Vulkan or OpenGL |
| iPhone, iPad | iOS 13 or newer, not in the simulator | iOS 16 or newer |
| Android | Vulkan only, "limited support" in SDL's own words | Vulkan and OpenGL ES 3.0: more devices |
| Licence | zlib | BSD, 2 clauses |

No test was made on Linux, Steam Deck, iPhone, iPad or Android. The Vulkan result on Windows makes Linux and Steam Deck likely, no more.

## What each one means for the project

| | SDL3 GPU | bgfx |
|---|---|---|
| New parts | none: SDL is already used for window and input, and the practice view of the match draws with it | three more libraries (bgfx, bx, bimg) beside SDL |
| Changes of the interface | stable since SDL 3.2 | its documentation showed functions that the current version has renamed |
| Size of the trial for Windows | 1.6 MB and SDL's own library | 4.3 MB and SDL's own library |
| Kinds of shader the game uses (pixels, corners) | supported | supported |

## Recommendation

**SDL3 GPU.** It draws the same picture, is already part of the project, and it is the only one of the two with a documented way to use translated shaders of the user's own files.

What speaks against it, plainly:
1. **Android.** If many or older Android devices are an important target, bgfx is the safer choice.
2. **Old Windows computers** without Direct3D 12 and Vulkan are not served.
3. On Direct3D 12 the original's shaders need one more step, and five of them need a repair or the newer compiler. Vulkan on Windows does not need that step.

The decision can be changed later at a bounded price for the menus: the interface hands over only a list of triangles, and the whole drawing part of a trial is about 170 lines (bgfx) and
290 lines (SDL). For the stadium and the players, a change would cost more, so it should be made before that work begins.

## Evidence

Private files (nothing of it is published): lists of triangles, translated shaders, both programs, `ui2/windows-results.txt`, `ui2/notes.md` with the sources of the documentation.
Tools read or used: dxbc-spirv (MIT), SPIRV-Cross (Apache 2.0), Windows' own Direct3D compiler, llvm-mingw for building.
