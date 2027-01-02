// The Windows C runtime's single-precision maths functions, bit for bit, on every platform.
// The match engine calls them, and a one-bit difference grows over a match, so the host's own library cannot be used where a result feeds
// back into the simulation. Reference: ucrtbase.dll 10.0.19041.3636, SSE2 versions (the game switches the FMA3 versions off for a match).
// fidelity: exact. One-argument functions: equal on all 2^32 inputs. crt_atan2, crt_pow, crt_fmod: equal on
// 2,000 million sampled pairs, and for each constant that match code passes on every value of the other argument. Criteria and results:
// docs/me/f1-math-criteria.md. Assumes round-to-nearest and no fused multiply-add (project-wide compile option).
//
// All functions except crt_pow follow AMD's published library source (github.com/amd/win-libm), used under its licence:
//   MIT License. Copyright (c) 2002-2019 Advanced Micro Devices, Inc. Permission is hereby granted, free of charge, to any person obtaining
//   a copy of this Software and associated documentation files (the "Software"), to deal in the Software without restriction, including
//   without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
//   permit persons to whom the Software is furnished to do so, subject to the following conditions: The above copyright notice and this
//   permission notice shall be included in all copies or substantial portions of the Software. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT
//   WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR
//   PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
//   WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
//   DEALINGS IN THE SOFTWARE.
#pragma once

namespace pes::math {

float crt_sin(float x);
float crt_cos(float x);
float crt_tan(float x);
float crt_asin(float x);
float crt_acos(float x);
float crt_atan(float x);
float crt_atan2(float y, float x);
float crt_exp(float x);
float crt_log(float x);
float crt_pow(float x, float y);
// Exact by definition; these fix the NaN results, which differ between processors.
float crt_sqrt(float x);
float crt_fmod(float x, float y);

}  // namespace pes::math
