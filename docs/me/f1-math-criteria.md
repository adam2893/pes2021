# F1: exact mathematics

Written 2026-12-22, before any port code. Terms: `docs/me/README.md` points 17 and 18. Evidence: `docs/me/findings.md`.

## What the original uses

- The match code calls the Windows C runtime (`ucrtbase.dll`), not code of its own, for `sinf`, `cosf`, `tanf`, `asinf`, `acosf`, `atanf`, `atan2f`, `expf`,
  `logf`, `powf`, `sqrtf`, `fmodf`, `floorf`, `ceilf`, `floor` and `ceil`. It also has its own sine table and approximate arctangent.
- **Library variant.** The reference is `ucrtbase.dll` 10.0.19041.3636 (time stamp 81cf5d89) as loaded on the VM. The library holds two
  versions of most functions, SSE2 and FMA3. The match object switches FMA3 off when it is created and puts the old setting back when it is
  destroyed (0x141FB0C1B and 0x141FB1174). The SSE2 version is therefore the reference on every PC.
- Another Windows version may ship another library. This work does not claim equality with those.

## Claims, kept apart

| Word | Meaning |
|---|---|
| **exhaustive** | every one of the 2^32 inputs of a function with one `float` argument was run in the original and in the port, and all results are equal. This is a proof for this library variant and this build of the port |
| **exhaustive over a slice** | every value of one argument, with the other fixed at a value the game uses |
| **sampled** | equal on a stated number of inputs. Strong evidence, not proof |
| **by definition** | the operation has one correct result under IEEE 754 (`sqrtf`, `floorf`, `ceilf`, `fmodf`); the original is still checked against it |

## Acceptance criteria

- F1-1 **One argument:** `sinf`, `cosf`, `tanf`, `asinf`, `acosf`, `atanf`, `expf`, `logf`, `sqrtf`, `floorf` and `ceilf` are equal bit for bit on all 2^32 inputs, NaN results
  included (exhaustive).
- F1-2 **Two arguments:** `atan2f`, `powf` and `fmodf` are equal on at least 1,000 million random pairs over all bit patterns and over the
  ranges the game uses, on every pair of a list of special values (zeros, denormals, infinities, NaNs, one, limits and their
  neighbours), and exhaustive over each slice with a constant argument found in the match code. Reported as sampled.
- F1-3 **The game's own functions** (table sine and cosine, approximate arctangent) equal the original in the oracle; exhaustive where
  they have one 32-bit argument and the run is affordable, otherwise sampled and labelled so.
- F1-4 **The reference is really the original.** The fast runner executes the bytes of the library image. On at least 20,000 inputs per
  function, special values included, it equals the same bytes run in the emulation oracle. Any replaced part (error reporting) is
  named and its return value checked by reading.
- F1-5 **Floating-point environment.** The control word (MXCSR) of every game thread is read from memory images: rounding to nearest,
  denormals kept, is the assumed state. An image from a running match must confirm it before the result counts for the match. The
  port states what it assumes.
- F1-6 **Processor differences.** The use of approximate instructions (`rcpps`, `rsqrtps`) in simulation code is listed, because their results
  differ between processor makers. Conversions from float to integer out of range, NaN bits and `minss` / `maxss` with NaN differ
  between Intel and Apple processors and get explicit rules for ports.
- F1-7 **Compilers.** The port gives the same results built for Apple Silicon and for x86-64, optimised and not optimised. Contraction to fused
  multiply-add stays off and no fast-math option is used.
- F1-8 **The test can fail.** At least eight deliberate faults in the port are each detected.
- F1-9 **Regression.** Fingerprints of the original's results (256 per function) are stored, so a test can check the port without the
  library. The normal test run checks a part in a few seconds; the full comparison is a separate command. A partial run is reported
  as partial.
- F1-10 **Licence.** Code taken from AMD's published library source keeps its MIT notice and is credited. `powf` is not in that source; it
  is written from our own reading of the algorithm.

## Results (2026-12-22)

Original: the bytes of `ucrtbase.dll` 10.0.19041.3636 and of the game's ordinary code, run natively as x86-64 under Rosetta. Port: Apple Silicon build.
Every NaN result is included, bit for bit, except for the game's own two functions, where NaN counts as equal to NaN.

| Functions | Inputs compared | Differences | Claim |
|---|---|---|---|
| `sinf` `cosf` `tanf` `asinf` `acosf` `atanf` `expf` `logf` `sqrtf` `floorf` `ceilf` | all 2^32 each | 0 | exhaustive |
| `atan2f` `powf` `fmodf` | 2,000 million pairs in two seeds, and all 86,436 pairs of 294 special values | 0 | sampled |
| `powf` with exponent 1/60, 3, 2.5, 1.3, -0.417; `fmodf` with divisor 100, 2 pi, 360 | all 2^32 of the other argument, each | 0 | exhaustive over the slice; these are the constants found in calls that match code reaches |
| the same three functions with 19 other constants found elsewhere in the executable (13 for `powf`, 5 for `atan2f`, 1 for `fmodf`) | all 2^32 of the other argument, each | 0 | exhaustive over the slice |
| table sine 0x140A92C80 | 2,000 million pairs; all 2^32 angles with amplitude 1 | 0 | sampled; exhaustive over the slice |
| rough arctangent 0x140A92D40 | 2,000 million pairs; all 2^32 values of y with x = 1 and x = -1 | 0 | sampled; exhaustive over the slices |

| Criterion | Result |
|---|---|
| F1-1 | **pass**, exhaustive |
| F1-2 | **pass**, sampled as stated. `powf` and `atan2f` have 2^64 inputs, so this is evidence and not proof |
| F1-3 | **pass** |
| F1-4 | **pass**: 20,000 inputs per function for 16 functions, 0 differ between the native run and the emulator (`src/tools/oracle/spec_crt_math.py`). One part is replaced: the error report (+0x33E60), which by reading returns its third argument |
| F1-5 | **pass** (2026-12-23): all 63 threads of an image taken during a match have MXCSR 0x1F80, which is the assumed mode |
| F1-6 | **pass**: list in `docs/me/findings.md`; none reached from the per-frame code by direct calls. Rules below |
| F1-7 | **pass**; the two builds without optimisation are checked in part. Compared with the stored fingerprints of the original: Apple Silicon optimised and x86-64 optimised, every stored block (5,957 of 5,957), 0 differ; Apple Silicon not optimised, the 11 one-argument functions on every input (2,816 blocks), 0 differ, two-argument functions not run in this build; x86-64 not optimised, 223 of 5,957 blocks, 0 differ. These use Apple's compiler; the x86-64 builds ran under Rosetta. GCC 16.2 and LLVM 23.1 for Apple Silicon, optimised: every stored block (5,957 of 5,957) each, 0 differ. Microsoft's compiler was not tried |
| F1-8 | **pass**: 16 of 16 deliberate faults detected by the quick part of the test, and the unchanged code passes (`src/tools/me/faults.py math`) |
| F1-9 | **pass**: `tests/game/crt_math.txt` (99 KB), ctest `crt_math` checks 223 of 5,957 blocks in a few seconds and says so |
| F1-10 | **pass**: notice in `src/engine/math/crt_math.h`, entry in `CREDITS.md` |

Not claimed: other versions of the Windows library; `floor` and `ceil` in double precision, which are exact by definition and were not run; the host does
not use these functions yet, apart from the ball port.

### Bends (2027-01-02)

The arm and trunk bend (0x141B17960, `anim::bent`) against the original function in the emulator, made-up postures and angles in all 22 rows the port has (`src/tools/me/bend_check.py`):

| Comparison | Cases | Different |
|---|---|---|
| original against Apple Silicon, optimised, `-ffp-contract=off` | 700 (seed 1) + 700 (seed 2) | 0 |
| the same without that flag | 300 | 300, in the last bit |
| bits of 400 made-up postures through bend, lean, pelvis, legs and arms (test `anim`): Apple Silicon not optimised, optimised, x86-64 optimised under Rosetta | 3 builds | 0; c5615271 in each |
| Windows with Microsoft's compiler: tests `anim` and `match_port` (400 stored calls, `bend.bin`) | pending | part of the WIN-1 checks |

### Rules for ports of match code (F1-6)

1. Call `pes::math::crt_*` wherever the original calls the C runtime, and `table_sine` or `rough_atan2` where it calls those. Never the host's `std::sin` and so
   on for a value that can reach the match state. `std::sqrt`, `std::floor`, `std::ceil` are exact, but `crt_sqrt` also gives the original's NaN.
2. **Float to integer:** on Intel a NaN or a value out of range becomes 0x80000000; on Apple Silicon it saturates; in C++ it is undefined. Test the range first
   and write out what the original does with 0x80000000.
3. **`minss` and `maxss`** return the second operand if either is NaN or both are zero. `a < b ? a : b` has this order; `std::fmin` has not.
4. **NaN bits:** an invalid operation gives 0xFFC00000 on Intel and 0x7FC00000 on Apple Silicon. Ports compare NaN with NaN as equal, unless the original
   looks at the bits.
5. **`rcpps` and `rsqrtps`** have no portable result. A port that reaches one stops as unsupported until a rule is decided with the user.
6. Contraction off, no fast-math, operations in the original's order. A regrouping is allowed only when an exhaustive run shows equal results.
