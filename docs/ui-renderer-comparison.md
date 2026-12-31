# Which library should draw the game: bgfx or SDL3 GPU (stage UI-2, 29 December 2026)

**Decided on 29 December 2026 by the user: SDL3 GPU, behind a narrow layer of our own** (`docs/user-decisions.md`). This paper is the evidence for it (register UI-R1) and stays for a
second look, should a substantial limit appear. Open matters have rows of their own, each with a stage: UI-R3 to UI-R9. This is the extended version: it adds the original's shaders in real drawing, compressed textures, a 3D test scene, clean times and memory, and the question of ray tracing, HDR, upscaling and frame generation.

Every statement belongs to one of four kinds, and each section says which:
**measured** (we ran it), **documented** (the maker says so), **untested** (offered, but not tried here), **assumption** (our judgement).

## In short

1. **The picture does not decide.** Both libraries draw the same thing: a 3D test scene came out identical to the last byte on the Mac, menus within 2 of 255 of the reference.
2. **Speed does not decide.** Both are equally fast. SDL needs somewhat less memory and processor time.
3. **The original's shaders favour SDL.** It takes the translated shaders as they are. bgfx takes them only through a trick that its maker does not document.
4. **Future extras favour bgfx.** bgfx hands out the graphics device, SDL does not and has declined to. Neither offers ray tracing, upscaling or frame generation by itself.

## Measured

Machines: this Mac (MacBook Air, M1, Metal) and the Windows test machine (Intel Arc B580). SDL 3.4.22, bgfx with interface version 178.

### The original's own shaders, really run

The game's files hold 1,219 different shaders (962 for pixels, 257 for corners). Each was given the same made-up input. The untouched original in Direct3D 11 on the Arc card is the
reference. "Equal" means within 1 of 255 in at least 99 % of the places.

| Run | Shaders that ran | Equal to the reference |
|---|---|---|
| Pixels: Microsoft's software version of Direct3D 11 (a check of the method) | 958 | 933 |
| Pixels: SDL, Vulkan, same Arc card | 921 | **921** |
| Pixels: SDL, Metal on the M1 | 957 | 929 |
| Pixels: bgfx, Metal on the M1 | 957 | 928 |
| Corners: Microsoft's software version | 257 | 256 |
| Corners: SDL, Metal on the M1 | 257 | 235 |

- **The translation as far as Vulkan's form is sound:** on the same card all 921 agree.
- **Why the M1 differs is open** (corrected on 29 December; an earlier wording blamed the graphics card). SDL and bgfx agree with each other there, but both ran the same Metal text. So
  the cause can be the last translation step (to Metal's language), Apple's compiler or the card itself. 21 of SDL's 28 also differ in Microsoft's own software version, which makes
  ordinary differences in arithmetic **likely** for those, not certain (UI-R3).
- Of the 22 corner shaders, 20 differ where the made-up input divides by zero, which the real game should not do. 12 differ in 2 to 38 of 1,024 places.
- **Left out:** four pixel shaders that write no colour and, for SDL and bgfx, one that writes whole numbers. 37 shaders with five constant blocks did not run on SDL's Vulkan, because the
  trial did not rewrite them; on Metal they ran. The corner shaders were not run through bgfx or through SDL's Vulkan.
- These are made-up inputs. That a whole match picture looks right is not shown by this.

**What each library needed for it:**

| | SDL3 GPU | bgfx |
|---|---|---|
| Way in | the translated shader is handed over | the text inside a file of bgfx's own format is exchanged by hand; not documented |
| Constant blocks in one shader | at most 4; 43 of 1,219 shaders use more, their fifth was passed as a storage buffer | one; 781 of the 957 pixel shaders needed their blocks merged by rewriting the text |
| When a shader is faulty | an error the program can handle | the program ends |

### Textures, masks, targets, post-processing

26 original textures (BC1, BC3, BC5, BC7 and uncompressed) were loaded still compressed and read back in two sizes each, 50 pictures in all: **identical** between the two libraries on
each machine. Between Mac and Windows 36 of 50 are equal everywhere, the other 14 in at least 99 % of the places.

The test scene uses what a match picture needs: 25 bodies moved by 64 bones each, a shadow, 20,000 repeated objects, original compressed textures, two targets at once (one with floating
point), a stencil mask, blending, a bright pass, a blur and a tone curve. The load is **made up** (about one million triangles); it is not a measurement of the original's match.

| Scene, compared with | Result |
|---|---|
| Mac: SDL and bgfx | identical to the last byte |
| Windows: SDL Vulkan with bgfx Vulkan and bgfx Direct3D 11 | at most 1 of 255 apart |
| Windows: Direct3D 12 with Vulkan, either library | 0.003 % of the values differ by more than 1 of 255 |
| Mac with Windows | 2.8 % of the values differ by more than 1 of 255, the same for both libraries |

The post-processing in the scene is our own short code. The original's own post-processing shaders ran only one by one, in the test above.

### Time and memory

The programs took turns. On the Mac a browser and another project were also working, on the processor; no full test pass ran. Seven rounds on the Mac, four on Windows; the range is given.

| 3D scene, 1920 x 1080 | Time for a picture | Processor time for a picture | Memory (program + graphics card) |
|---|---|---|---|
| Mac, SDL | 1.69 to 1.86 ms | 0.14 to 0.43 ms | 231 to 236 MB together |
| Mac, bgfx | 1.66 to 1.92 ms | 0.20 to 0.70 ms | 258 to 269 MB together |
| Windows, SDL, Vulkan | 0.38 to 0.43 ms | 0.15 to 0.28 ms | 324 + 177 MB |
| Windows, bgfx, Vulkan | 0.40 to 0.42 ms | 0.24 to 0.28 ms | 479 to 480 + 292 MB |
| Windows, SDL, Direct3D 12 | 0.61 to 0.63 ms | 0.17 to 0.30 ms | 347 to 348 + 140 MB |
| Windows, bgfx, Direct3D 12 | 1.02 to 1.29 ms | 0.41 to 0.70 ms | 526 to 537 + 210 MB |
| Windows, bgfx, Direct3D 11 | 0.41 to 0.52 ms | 0.38 to 0.55 ms | 416 to 465 + 206 to 212 MB |

SDL can keep spare copies of its targets. That brought no speed here and costs 64 MB on Windows and about 150 to 190 MB on the Mac.

| Menus, picture drawn, finished and read back | Main menu, SDL / bgfx | Line-up, SDL / bgfx |
|---|---|---|
| Mac, two rounds | 5.8 and 7.4 / 7.6 and 8.5 ms | 4.6 and 4.6 / 5.3 and 5.6 ms |
| Windows, Vulkan | 18.6 / 17.3 ms | 14.3 / 15.6 ms |

Much of this time is the reading back, which the game does not do. Drawing alone takes SDL 3.7 ms (main menu) and 1.8 to 1.9 ms (line-up) on the Mac; bgfx cannot be timed that way
without a window. Highest memory on the Mac: main menu 687 to 690 MB with SDL and 507 to 518 MB with bgfx, line-up 208 to 210 and 186 to 187 MB. **Here bgfx is the smaller one.** Both trials
hold the pictures unpacked and in several copies, so the game itself should need less.

Sixty pictures a second leave 16.7 ms. On the screen, both libraries stayed far below that in the first version of this paper (main menu 1.0 to 3.0 ms, line-up 0.5 to 1.6 ms). The Mac's
share of those numbers was taken during a full test pass, so the table above replaces it.

### Faults met

- **SDL, Direct3D 12 only:** (1) after a change of the drawing state it keeps an old setting for vertex data, so that repeated objects vanish; another order avoids it, and SDL's main branch
  has the correction. (2) The smallest levels of compressed textures are refused unless the program rounds their size up. **Vulkan and Metal have neither fault.**
- **bgfx:** none in the library. Two rules cost time: the number of texture levels must be given when a chain stops early, as the original's do at 4 x 4, or the missing ones stay empty
  without a message; and repeated objects need special names in the shaders for Direct3D.

## Documented, not tested here

| | SDL3 GPU | bgfx |
|---|---|---|
| Windows | 10 or newer, Direct3D 12 or Vulkan | 7 or newer, Direct3D 11 or 12, Vulkan or OpenGL |
| macOS | 10.14 or newer | 13 or newer |
| Linux, Steam Deck | Vulkan | Vulkan or OpenGL |
| iPhone, iPad | iOS 13 or newer, not in the simulator | iOS 16 or newer |
| Android | Vulkan only, "limited support" in SDL's own words | Vulkan and OpenGL ES 3.0: more devices |
| Tools for finding faults | checks of the system, RenderDoc, Xcode | the same, and built-in time counters; SDL gets these with version 3.6, now in preview |
| Shader tools | SDL_shadercross, also on the user's machine | shaderc, its own language, before shipping |
| Licence | zlib | BSD, 2 clauses |
| Upkeep | several main authors | one author wrote about 95 % of the changes of the five busiest |

## Future extras

Nothing of this was built. The question is only whether a choice made now would block it.

**Measured:** the M1 reports ray tracing, and Apple's upscalers for single pictures and for sequences. Apple's frame generation is not present in this macOS version. bgfx really hands out
its device: the question about ray tracing was asked through it. It hands out a device on every backend, and a queue on Metal and Direct3D 12.

| Feature | SDL3 GPU | bgfx | What it means |
|---|---|---|---|
| HDR output | offered (two kinds) | offered (HDR10, wide colour) | possible with both; **untested** |
| Better light and shadow, more post-processing | normal shaders | normal shaders | possible with both; the scene shows the parts |
| Simple upscaling (one picture, our own or FSR 1 style shader) | possible | possible | an ordinary post-processing step; **assumption** |
| Upscaling by the maker (MetalFX, DLSS, FSR, XeSS over time) | no access to the device or its textures; request **closed as "not planned" on 25 December 2026** | device access is documented, textures of the program can be taken in | bgfx: an extension beside it. SDL: a changed copy of SDL, or an own backend |
| Ray tracing | not offered; "unlikely" to come soon, in SDL's own words | not offered; its source contains nothing for it | own code for each system in both cases; bgfx makes the joining easier |
| Frame generation | as above, and it must also control the showing of pictures | as above | the hardest one for both; **assumption** |

Also needed for the last three: every moving thing must report its movement from picture to picture. That is work in our own drawing code, with either library.

**Assumption, and the main point:** these three features differ so much between Metal, Direct3D 12 and Vulkan that they need own code for each system anyway. The way that keeps them
possible is a narrow layer of our own, over which the game speaks to *any* library. An own backend, for one system only, could then stand beside the library for users who want the extras.
SDL's licence also allows a changed copy that gives out the device; the maker warns that joining in this way is fragile, because the library tracks the state of its textures itself.

## Cost of changing later

| | SDL3 GPU | bgfx |
|---|---|---|
| Trial for the menus | about 290 lines | about 170 lines |
| Trial for the 3D scene | 275 lines | 180 lines |
| New parts in the project | none, SDL is already used for window, input and the practice view | bgfx, bx, bimg |
| Program for Windows | 1.5 MB and SDL's own 5.4 MB | 4.2 MB |

The interface hands over only a list of triangles, so for the menus a change stays small. For the 3D match it is larger: textures, targets, drawing states and the preparation of about
1,200 shaders. **Assumption:** with the narrow layer this stays bounded; without it, it does not.

## Not known

- No test ran on Linux, Steam Deck, iPhone, iPad, Android, or a weaker Windows computer. The Vulkan results make Linux and Steam Deck likely, no more.
- Many phones cannot read the original's compressed texture formats. They would need converting on the device, with either library (**assumption** from general knowledge).
- No complete original match picture was drawn.
- HDR output was not tried.

## Recommendation

**SDL3 GPU, behind a narrow drawing layer of our own, with Vulkan as the first choice on Windows and Metal on the Mac.**

1. The first aim is the original's own picture, from shaders in the user's files. SDL has a documented way for that. With bgfx we would rest on an undocumented trick for every shader.
2. It adds no new part, and in the 3D scene it needed less memory and processor time.
3. What it lacks, the device for ray tracing and the makers' upscalers, needs own code for each system in either case.

**What speaks against it:** SDL has clearly said no to device access; its Direct3D 12 part showed two faults in one small scene, bgfx none; on Android it reaches fewer devices; and Windows computers
without Direct3D 12 or Vulkan are not served.

**Choose bgfx instead** if one of these matters more than the ease of using the original's shaders: many Android devices, old Windows computers, or upscaling by the graphics-card makers
as an early goal.

## Evidence

Programs: `src/tools/ui_trial/` (not part of the game or of the normal build). Private files: `ui2/ext` (shader runs), `ui2/scene` (textures, scene, times), `ui2/notes.md`.
Sources read: SDL's headers and Direct3D 12 and Metal parts (3.4.22 and main), SDL's wiki (GPU category, FAQ, "How to report bugs"), SDL's issues 10876, 12094 and 15017; bgfx's
documentation and source. Tools: dxbc-spirv (MIT), SPIRV-Cross (Apache 2.0), Windows' own Direct3D compiler, llvm-mingw.
