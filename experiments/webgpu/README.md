# Unroll hints in MSL from Tint, naga, and WebKit

This experiment asks whether a WGSL `@unroll` would work on Metal if Tint,
naga, and WebKit turned it into `#pragma clang loop unroll(full)`, and how much
unrolling in WGSL source gains today. It uses the probe kernel
(`probe/GuardSweep.swift`) on an M5 Max with macOS 27.2.1, and MSL from the
real generators at the settings that Dawn, wgpu, and WebKit use.

## Answer

For Tint's MSL, yes. With the pragma before its three array loops, the
compiler unrolls them, and the hinted kernel runs 2 to 6% slower than the
manually unrolled one. At N = 32 the rolled kernel takes 68.7 ms, the hinted
one 4.66 ms, and the manual one 4.39 ms. At N = 8 the compiler unrolls the
loops without the hint.

For naga's MSL as wgpu generates it, no. The hint leaves the native code
byte-identical at every N. Two things in naga's loops block it, and each one
is enough by itself.

- naga adds a loop counter when `force_loop_bounding` is on, as it is by
  default in wgpu. The hint has no effect while a counter is there, and that
  holds for a scalar 64-bit counter in place of naga's `uint2` too. With a
  scalar 32-bit counter, the hint crashes Metal's compiler service.
- naga reads the loop index into a temporary for the exit test, as in
  `int _e6 = i; if (_e6 < 16) {} else { break; }`. Clang routes that `break`
  through a cleanup switch on the loop's back edge. When the Metal front end
  simplifies the switch, it drops the loop's metadata, and the unroll hint
  with it. The probe's hand copy of naga's loop tested `i` directly, so the
  probe didn't see this.

A prototype naga fix, `naga-counted-loop.patch`, removes both for loops that
it can prove finite, as Tint does. It leaves out the counter and writes the
exit test as `if (i < 16)`. With the fix, the hinted kernel takes 1.50, 2.67,
and 4.47 ms at N = 16, 24, and 32, as fast as or faster than manual unrolling
through naga (1.48, 3.28, and 4.86 ms).

For WebKit's MSL, yes, but the hinted kernel takes 1.7 to 1.9 times as long as
the manual one. WebKit adds a loop counter to every loop that the shader's
author wrote, without checking whether the loop is finite. For Apple GPU
family 9 and later, which covers the M3, M4, and M5, the counter is
`volatile`. This is the start of a loop in WebKit's MSL, with the hint added
on the second line:

```metal
{ volatile uint32_t __wgslEnsureForwardProgress = 0; if (!__wgslEnsureForwardProgress)
#pragma clang loop unroll(full)
for (int local6 = 0; (local6 < 16); local6 += 1u) { if (++__wgslEnsureForwardProgress == 4294967295u) break; {
```

The compiler obeys the pragma on such a loop, but it has to keep every access
to a volatile variable. So each unrolled copy still increments and tests the
counter. The hinted kernel takes 2.54, 5.36, and 8.64 ms at N = 16, 24, and
32, against 1.52, 3.05, and 4.62 ms for the manual one, which has no loops and
so no counters. With the counter cut from the three array loops, the hinted
kernel is as fast as the manual one (1.50, 3.00, and 4.58 ms).

For GPU families below 9, WebKit writes a counter that isn't volatile and that
nothing increments. Compiled for the M5, that form behaves like Tint's loop,
with or without the hint. It wasn't run on an older GPU.

Unrolling in WGSL helps a lot today. Times through Dawn, wgpu, and WebKit
themselves, in ms, from `results/e2e.txt`:

| N  | Dawn rolled | Dawn manual | gain | wgpu rolled | wgpu manual | gain | WebKit rolled | WebKit manual | gain |
| -- | ----------: | ----------: | ---: | ----------: | ----------: | ---: | ------------: | ------------: | ---: |
| 8  |        0.79 |        0.78 | 1.0x |        12.1 |        0.77 |  16x |          1.31 |          0.80 | 1.6x |
| 16 |        6.29 |        1.48 | 4.2x |        9.61 |        1.48 | 6.5x |          7.84 |          1.52 | 5.2x |
| 24 |        30.2 |        2.65 |  11x |        32.9 |        3.10 |  11x |          35.5 |          3.05 |  12x |
| 32 |        67.0 |        4.27 |  16x |        67.2 |        4.95 |  14x |          65.5 |          4.62 |  14x |

At N = 8, the loop counter in wgpu's MSL also stops the compiler from
unrolling the loops by itself, so wgpu's rolled kernel is 15 times slower than
Dawn's. MSL from the patched naga runs it in 0.77 ms in the harness, without a
hint. WebKit's counter doesn't stop the compiler from unrolling at N = 8,
judging by the time. The counter is still in the unrolled code, and WebKit's
rolled kernel is 1.7 times slower than Dawn's.

These end-to-end times match the harness times for the same MSL to within 1%,
apart from the noisy rolled rows at N = 24 and 32 and wgpu's manual kernels at
N = 24 and 32. For those two, wgpu compiles with `preserveInvariance`, which
the harness can't set, and that option changes their native code. Every
kernel's output through Dawn, wgpu, and WebKit is bit-identical to the
harness's output for the same MSL.

## Results

Median GPU time in ms, from `results/n*.txt`. Each run interleaves all of a
column's variants. Variants are described below the tables.

| Variant | 8 | 16 | 24 | 32 |
| --- | ---: | ---: | ---: | ---: |
| hand for | 0.76 | 6.28 | 30.8 | 71.4 |
| hand for+hint | 0.75 | 1.48 | 2.57 | 4.22 |
| hand manual | 0.76 | 1.47 | 2.54 | 4.06 |
| tint | 0.79 | 6.29 | 30.4 | 68.7 |
| tint+hint | 0.79 | 1.51 | 2.77 | 4.66 |
| tint manual | 0.78 | 1.48 | 2.65 | 4.39 |
| naga | 12.0 | 9.58 | 33.3 | 68.9 |
| naga+hint | 12.1 | 9.58 | 33.6 | 71.4 |
| naga manual | 0.77 | 1.48 | 3.28 | 4.86 |
| naga folded | 12.1 | 9.60 | 33.9 | 73.3 |
| naga folded+hint | 12.0 | 9.58 | 33.5 | 71.1 |
| u32 folded | 11.8 | 9.28 | 33.7 | 71.5 |
| u64 folded | 11.7 | 9.46 | 34.0 | 69.9 |
| u64 folded+hint | 11.7 | 9.46 | 33.3 | 73.8 |
| nobound | 0.77 | 6.50 | 15.7 | 54.2 |
| nobound+hint | 0.76 | 6.50 | 15.7 | 55.3 |
| nobound manual | 0.75 | 1.47 | 3.12 | 4.65 |
| nobound folded | 0.75 | 6.19 | 30.5 | 72.7 |
| nobound folded+hint | 0.75 | 1.49 | 2.89 | 4.32 |
| fix | 0.77 | 6.39 | 30.4 | 69.6 |
| fix+hint | 0.77 | 1.50 | 2.67 | 4.47 |

Native code size in bytes and hash. Where a hint has no effect, the hinted
row has the same hash as the row above it.

| Variant | 8 | 16 | 24 | 32 |
| --- | ---: | ---: | ---: | ---: |
| hand for | 1050 `5b1a8f42` | 2544 `db7d7278` | 1222 `0388ffab` | 1066 `9ce4e01f` |
| hand for+hint | 1050 `5b1a8f42` | 2364 `5c3ffcc4` | 3758 `3225ed8c` | 6208 `680716ec` |
| hand manual | 1048 `1a601512` | 2414 `b0192325` | 3628 `156e47ec` | 6480 `aed752fc` |
| tint | 1166 `2c1226ce` | 2658 `cf24034e` | 1242 `249837cf` | 1162 `3368baca` |
| tint+hint | 1166 `2c1226ce` | 2580 `5787ff04` | 4090 `a4621325` | 6618 `6fe1c003` |
| tint manual | 1188 `4df84a46` | 2570 `44bd5938` | 4032 `4c8a9e55` | 6524 `1afcb4ff` |
| naga | 3196 `4705fa5d` | 1738 `fee08d32` | 1118 `e6f91970` | 1086 `8256be6c` |
| naga+hint | 3196 `4705fa5d` | 1738 `fee08d32` | 1118 `e6f91970` | 1086 `8256be6c` |
| naga manual | 1204 `807ae6ae` | 2578 `ec28661a` | 4618 `b6983168` | 6918 `5bd72714` |
| naga folded | 3178 `a48f958e` | 1716 `6c8d42ee` | 1096 `6cb62681` | 1064 `4c1e2502` |
| naga folded+hint | 3178 `a48f958e` | 1716 `6c8d42ee` | 1096 `6cb62681` | 1064 `4c1e2502` |
| u32 folded | 4744 `491eaa4b` | 2528 `0878b8dc` | 1320 `f93448d3` | 1288 `8a4d3d67` |
| u64 folded | 3074 `a6952108` | 1636 `0e77bcaa` | 1028 `5f59377c` | 994 `62704d25` |
| u64 folded+hint | 3074 `a6952108` | 1636 `0e77bcaa` | 1028 `5f59377c` | 994 `62704d25` |
| nobound | 1338 `5d9db662` | 1890 `c024c3d2` | 2128 `f3efc90f` | 2398 `688649ad` |
| nobound+hint | 1338 `5d9db662` | 1890 `c024c3d2` | 2128 `f3efc90f` | 2398 `688649ad` |
| nobound manual | 1576 `df7144e2` | 2500 `e259aecb` | 4378 `87148b1e` | 6736 `223f88f9` |
| nobound folded | 1100 `d99075c7` | 2606 `3b54155a` | 1222 `1ff6a046` | 1142 `c7f74ce4` |
| nobound folded+hint | 1100 `d99075c7` | 2426 `f896ddfa` | 4224 `73450f40` | 6278 `5d3905cc` |
| fix | 1176 `8aa7cd55` | 2660 `1b18186d` | 1254 `e45d3930` | 1174 `6e4cd0c5` |
| fix+hint | 1176 `8aa7cd55` | 2562 `ed54010a` | 3940 `863e1e1d` | 6802 `9c7582c0` |

The variants are these. A `+hint` variant has the pragma before each of the
three array loops, and `manual` is the MSL generated from the manually
unrolled WGSL.

- `hand` is the probe's own MSL. Its hashes match `probe/results-Guard.txt`.
- `tint` is the MSL that Dawn compiles.
- `naga` is the MSL that wgpu compiles.
- `naga folded` is `naga` with each array loop's exit test rewritten to
  test `i` directly. Its counter is unchanged.
- `u32 folded` and `u64 folded` are `naga folded` with a scalar counter in
  place of the `uint2` one. `u32 folded+hint` isn't in the table, because it
  crashes the compiler service at every N (`results/u32-n*.txt`).
- `nobound` is naga's MSL with `force_loop_bounding` off, and `nobound
  folded` also has the exit tests rewritten.
- `fix` is the MSL from naga with `naga-counted-loop.patch`.

`nobound` runs faster than the other rolled kernels at N = 24 and 32 (15.7
and 54 ms), with different native code. I didn't look into why.

### WebKit

These come from a separate run, `results/webkit-n*.txt`, which times Tint's
three variants again for comparison. Median GPU time in ms:

| Variant | 8 | 16 | 24 | 32 |
| --- | ---: | ---: | ---: | ---: |
| tint | 0.79 | 6.29 | 30.1 | 67.9 |
| tint+hint | 0.79 | 1.51 | 2.77 | 4.54 |
| tint manual | 0.78 | 1.48 | 2.65 | 4.27 |
| webkit | 1.30 | 7.87 | 34.8 | 62.6 |
| webkit+hint | 1.30 | 2.54 | 5.36 | 8.64 |
| webkit manual | 0.80 | 1.52 | 3.05 | 4.62 |
| webkit no counter | 0.78 | 6.43 | 31.1 | 64.1 |
| webkit no counter+hint | 0.78 | 1.50 | 3.00 | 4.58 |
| webkit older | 0.77 | 6.23 | 29.9 | 66.0 |
| webkit older+hint | 0.77 | 1.50 | 2.59 | 4.40 |

Native code size in bytes and hash:

| Variant | 8 | 16 | 24 | 32 |
| --- | ---: | ---: | ---: | ---: |
| tint | 1166 `2c1226ce` | 2658 `cf24034e` | 1242 `249837cf` | 1162 `3368baca` |
| tint+hint | 1166 `2c1226ce` | 2580 `5787ff04` | 4090 `a4621325` | 6618 `6fe1c003` |
| tint manual | 1188 `4df84a46` | 2570 `44bd5938` | 4032 `4c8a9e55` | 6524 `1afcb4ff` |
| webkit | 2532 `2e457ce3` | 4514 `8d35f04c` | 2010 `d4c85e98` | 1914 `c461e1af` |
| webkit+hint | 2532 `2e457ce3` | 5158 `62f14d93` | 7868 `8dc66a80` | 11266 `33cb8cb1` |
| webkit manual | 1198 `9312dc6d` | 2552 `0b7763a3` | 4346 `fbd28da9` | 7742 `e7e2490e` |
| webkit no counter | 1222 `f445f901` | 2648 `6817034e` | 1300 `7e2ade1f` | 1220 `b5640c6a` |
| webkit no counter+hint | 1222 `f445f901` | 2522 `3848266e` | 4458 `53213868` | 7836 `9d538749` |
| webkit older | 1136 `714a2b2e` | 2610 `97d395f8` | 1226 `771e3a04` | 1146 `2db0c1d0` |
| webkit older+hint | 1136 `714a2b2e` | 2476 `d2fec27a` | 3780 `ad75d802` | 6264 `ed15eb02` |

- `webkit` is the MSL that the system's WebKit generates, for this GPU.
- `webkit no counter` is `webkit` with the counter cut from the three array
  loops. The steps loop keeps its counter.
- `webkit older` is `webkit` with every loop's counter rewritten to the form
  that WebKit writes for Apple GPU families below 9:
  `{ uint32_t __wgslEnsureForwardProgress = 0; for (...) { if (__wgslEnsureForwardProgress == 4294967295u) break;`.
  It shows what that MSL costs on the M5's compiler, and not what an older
  GPU's compiler does with it.

The hinted WebKit kernel's native code is 1.5 to 2 times the size of the
manual kernel's at N = 16 to 32. Without the counter, WebKit's loops cost about
what Tint's do, so the clamps that WebKit puts on every array index matter
little here.

## Setup

`wgsl.ts` writes the probe kernel in WGSL to `wgsl/`, rolled and with all
three array loops manually unrolled. Each manual copy declares its index as
`const i = 0;` and so on, as the probe's manual MSL declares `const int i`.
With constant indices, none of the three generators adds bounds checks to the
arrays.

`tint.ts` gets Dawn's MSL from the `webgpu` npm package (0.3.10), with
`dump_shaders` and `disable_symbol_renaming`. Dawn renames symbols by
default, and the renamed MSL compiles to identical native code
(`results/renamed-n*.txt`).

`WebKitMsl.swift` gets WebKit's MSL from the system's WebKit, the one that
Safari uses, by loading the WGSL in a `WKWebView`. Here that is WebKit
22625.2.8.11.9, with Safari 27.2. When Metal rejects the MSL, WebKit's
pipeline error includes it. So the tool adds one statement to the end of each
kernel, a sum of 300 terms. WebKit writes a pair of parentheses around each
addition, and Metal's compiler stops at 256 nested parentheses. The tool then
cuts the sum's two lines from the MSL. The end-to-end times and outputs below
check that what remains is what WebKit compiles without the sum.

WebKit can also log its MSL, after the notification
`com.apple.WebKit.WebGPU.TogglePrintMetalCode` (`dumpMetalCodeIfNeeded` in
`WGSL/Metal/MetalCodeGenerator.cpp`). Here the log didn't appear in the system
log of the GPU process, so the tool doesn't use it.

WebKit's MSL differs from Tint's in these ways. The source references are to
`Source/WebGPU` in a WebKit checkout from October 2026.

- Every `for`, `while`, and `loop` statement in the WGSL gets the counter
  (the `visit` functions for `AST::ForStatement`, `AST::LoopStatement`, and
  `AST::WhileStatement` in `WGSL/Metal/MetalFunctionWriter.cpp`).
  `declareForwardProgress` there picks the volatile form for GPU family 9 and
  later. `computeAppleGPUFamily` in `WebGPU/Device.mm` reports 9 for any GPU
  that supports `MTLGPUFamilyApple9`.
- Every array index is clamped, as in
  `local1[__wgslMin(unsigned(local6), (16u - 1u))]`. In the manual WGSL the
  indices are constants, and WebKit writes them without a clamp.
- A bind group is one argument buffer, a struct with a member per binding.
  Here the byte lengths of the two storage buffers follow as two more members.
  The harness fills the buffer as WebKit does, with an `MTLArgumentEncoder`
  (`Device::createBindGroup` in `WebGPU/BindGroup.mm`).

`naga-msl/` calls naga with the options that wgpu-hal's Metal backend uses.
They come from `load_shader` and `create_pipeline_layout` in
`wgpu-hal/src/metal/device.rs`, at wgpu commit `18da915b3c44`:

- `bounds_check_policies` is `Restrict` for indices, buffers, and image loads,
  and `Unchecked` for binding arrays. `force_loop_bounding` is on. Both follow
  the module's runtime checks, and `Device::create_shader_module` in
  `wgpu/src/api/device.rs` turns them all on.
- `lang_version` is (4, 0). `wgpu-hal/src/metal/adapter.rs` picks MSL 4.0 on
  macOS 26 and later.
- The binding map gives buffer slots in layout order (0, 1, 2), and puts the
  buffer-sizes buffer after them, at 3, because the layout has storage buffers.
- `fake_missing_bindings` is off, and zero initialization of workgroup memory
  is on.

The MSL that wgpu itself logs is byte-identical to `naga-msl`'s for all eight
kernels. `wgpu-time` captures it from wgpu-hal's debug log, and
`e2e-report.ts` compares the two files.

The three implementations set these compile options, which the manifests
copy.

| Option | Dawn | wgpu | WebKit |
| --- | --- | --- | --- |
| language version | not set, so Metal's default (4.1 here) | 4.0 | not set |
| math mode | relaxed, by `#pragma METAL fp math_mode(relaxed)` at the top of its MSL | not set, so Metal's default (fast) | relaxed |
| `preserveInvariance` | only for shaders that use `@invariant` | always | only for shaders that use `@invariant` |

The Dawn options come from `ShaderModuleMTL.mm` in Dawn at commit
`e832cc409215`, and the dumped MSL agrees. WebKit's come from `compileOptions`
in `WebGPU/ShaderModule.mm`. The harness can't set
`preserveInvariance`. `CodeHash.swift` compiles each of naga's kernels with
and without it (`results/invariance.txt`), except the ones that crash the
compiler. It changes the native code of all 12 manual kernels, and of no rolled
or hinted kernel.

`variants.ts` inserts the pragma on the line before each loop that doesn't
mention `steps`. The steps loop contains the accumulate loop, so those are the
three array loops. It checks that it inserted exactly three. WebKit writes a
loop's counter and its `for` on one line, so there the script breaks the line
before the `for` and puts the pragma between, as in the example under
[Answer](#answer). It also writes the text rewrites of naga's and WebKit's MSL
and the manifests.

## The naga fix

`naga-counted-loop.patch` adds `naga::proc::find_counted_loop` and uses it in
the MSL writer. It applies to wgpu `18da915b3c44`. The check matches Tint's
`LoopAnalysis` (`src/tint/lang/core/ir/analysis/loop_analysis.cc`). A loop
qualifies when, for some `i32` or `u32` local variable `v`, all of these hold.

- The body starts with an `if` that compares `v`, loaded in that iteration,
  with a constant, using `<`, `<=`, `>`, or `>=`. One branch of the `if`
  starts with `break`.
- The constant isn't the minimum or maximum of its type, so the comparison
  is true for some values of `v` and false for others.
- The loop's only store to `v` is a top-level statement of `continuing` that
  stores `v + 1`, `1 + v`, or `v - 1`.
- No call in the loop gets a pointer to `v`.

Integer arithmetic wraps, so `v` reaches every value of its type within 2^32
iterations, and the loop must exit. For such a loop, the writer leaves out the
counter and writes the exit test's load of `v` inline.

This covers `for (var i = 0; i < N; i++)`, `i += 1`, `i--`, bounds written as
literals or module constants, and `loop` statements that start with the same
test. It doesn't cover these loops, which keep their counter and so can't be
unrolled by a hint:

- bounds that aren't constants, such as a uniform, a `let`, or an override
- conditions combined with `&&`, and steps other than one, such as `i += 2`
- `while` loops that step the index in the body, and `loop` statements that
  exit with `break if` in `continuing`

Tint misses the same loops. Its constant check is a little looser, because it
rejects only the extreme value that makes the comparison constant.

The fix inlines only the exit test's temporary. Other naga loops probably
still lose their loop metadata when naga declares a temporary in the loop's
own scope before a `break`. That doesn't matter for full unrolling, which
needs a counted loop anyway, but it would matter for other loop hints. I
didn't test that.

The fix is for MSL only. naga's SPIR-V and HLSL writers also add counters, and
could use the same check.

Testing was limited. naga's 140 unit tests and 217 of its integration tests
pass. The other 6 need `spirv-cross` or `spirv-val`, which aren't installed,
and they include the snapshot tests, so I couldn't update the snapshots. In
their place, I ran naga-cli, with and without the patch, on the 154 of naga's
168 WGSL test inputs that it translates to MSL (with `Restrict` index checks
and MSL 3.2). The patch changes the MSL of 9 of them, and all 9 still compile
with `xcrun metal`. The patch adds no tests.

## Loop metadata in naga's MSL

Without a counter, naga's loops lose the hint in the Metal front end, before
native code generation. Compiled offline with `xcrun metal -O2 -S -emit-llvm`
(front end 32023.928), the AIR of Tint's hinted kernel keeps
`llvm.loop.unroll.full` on its loops. The AIR of `nobound+hint` keeps it at
`-O0`, but has no loop metadata at all at `-O2`. `-mllvm -print-after-all`
shows where it goes. Clang emits the loop's back edge as a `switch` over
cleanup destinations, carrying `!llvm.loop`, because the `break` leaves the
scope of the temporary `_e6`. The second `SimplifyCFGPass` on the kernel turns
that switch into an `icmp` and a `br`, and the new branch has no `!llvm.loop`.

With the counter, the metadata survives into the AIR once the exit test is
folded, and the native code is still unchanged. So the counter seems to block
the unroll later, when Metal compiles AIR to native code.

With the scalar 32-bit counter and the hint, `MTLCompilerService` grows to
about 12 GB and aborts in `llvm::UnrollLoop` -> `llvm::CloneBasicBlock` (crash
reports in `~/Library/Logs/DiagnosticReports/MTLCompilerService-*.ips`). It
also aborts when given a `.metallib` built offline, so the crash is in native
code generation. My guess is that it tries to unroll to the counter's 2^32
trip count.

## Differences from the probe's hand-copied forms

Tint's array loops have the form that the probe copied, with no counter. The
real output also has a `uint2` counter on the steps loop, a `tint_mod_i32`
helper for `%`, clamps on the buffer indices, the relaxed math pragma, and the
kernel body in a separate function. It has no clamps on the array indices,
which Tint's robustness transform leaves out when its integer range analysis
proves an index in range. The native code differs from the
probe's Tint rows (2658 against 2544 bytes at N = 16), but the hint works the
same way.

naga's real output differs from the probe's copy in four ways.

- The exit test reads `i` through a temporary. This alone blocks the hint.
- Every array index is clamped, as in `w.inner[metal::min(unsigned(_e9),
  15u)]`, because wgpu asks for `Restrict` bounds checks. The probe's copy
  came from naga-cli's defaults, which check nothing.
- `%` goes through a `naga_mod` helper.
- Loop variables are declared at the top of the function, and reset before
  the inner loop.

Removing the clamps and `naga_mod` by hand from `nobound+hint` at N = 16 gives
identical native code, so the compiler already removes them.

The probe's conclusion about naga's `loop_init` flag holds: the hinted
`nobound folded` and `fix` kernels keep the flag and unroll.

The probe's WebKit loop had the counter that WebKit really writes. The real
output adds the index clamps, a `__wgslMod` helper for `%`, and the argument
buffer. Its times are close to the probe's (1.30, 7.87, 34.8, and 62.6 ms
without a hint, against 1.25, 7.68, 37.4, and 70.4), except with the hint at
N = 24, where it takes 5.36 ms against the probe's 4.36.

## Timing through Dawn, wgpu, and WebKit

`dawn-time.ts`, `wgpu-time/`, and `WebKitTime.swift` time the rolled and
manual WGSL the way the harness times MSL: the same input data (drand48 after
`srand48(1)`), one command buffer per dispatch, kernels taking turns, and 5
warmup and 50 timed rounds. GPU time is the difference of timestamps written
at the start and end of the compute pass. All three run under
`lockf -k /tmp/gpu-timing.lock`.

Dawn quantizes timestamps to 65.536 us by default. `dawn-time.ts` turns that
off with `disable-dawn-features=timestamp_quantization`, and the timestamps
then vary below a microsecond.

wgpu's timestamps were wrong at first. wgpu-hal resolves timestamp queries
with a blit `resolveCounters` in the same command buffer as the pass
(`copy_query_results` in `wgpu-hal/src/metal/command.rs`). The resolve can run
before the pass's end-of-encoder sample is written, so each dispatch read the
previous one's timestamps. Dawn has a workaround for this race on newer Apple
GPUs, the `metal_serialize_timestamp_generation_and_resolution` toggle
(crbug.com/372698905), and wgpu-hal's resolve at this commit has none.
`wgpu-time`
resolves in a separate submission after the dispatch finishes. That may be
worth reporting to wgpu.

`WebKitTime.swift` runs the kernels in a `WKWebView`, and needed three changes
from `dawn-time.ts`.

- It sets the web view's `inactiveSchedulingPolicy` to `none`. A web view
  outside a window is inactive, and WebKit then delays its work. A run that
  waited for each pass took over 10 minutes that way, against 11 seconds.
- It submits the rounds in 5 batches of 1 warmup round and 10 timed rounds,
  and waits only between batches. With a wait after each pass, the medians
  came out up to 4 times as high, while the 10th percentiles stayed the same.
  The likely cause is that the GPU idles while the page waits to hear that a
  pass is done, and an idle GPU lowers its clock speed.
- It can't submit all 55 rounds at once. They are 6.4 seconds of GPU work, and
  WebKit reported the device lost 3.3 seconds after they were submitted.

## Rerunning

Run the scripts from this directory. You need Node 24, Xcode's `swiftc`,
Rust 1.93 or later, the harness built (`harness/build.sh`), and the `webgpu`
npm package (`pnpm install` here, or set `WEBGPU_PACKAGE` to a copy). Cargo
builds go to `$CARGO_TARGET_DIR` if it's set.

```sh
pnpm install
git clone https://github.com/gfx-rs/wgpu /tmp/wgpu-base
git -C /tmp/wgpu-base checkout 18da915b3c44
git clone /tmp/wgpu-base /tmp/wgpu-fix
git -C /tmp/wgpu-fix apply $PWD/naga-counted-loop.patch
./run.sh /tmp/wgpu-base /tmp/wgpu-fix    # results/n*.txt, a few minutes
./e2e.sh /tmp/wgpu-base                  # results/e2e.txt
node table.ts                            # the two main tables above
node table.ts webkit                     # the two WebKit tables
```

`run.sh` regenerates the WGSL, the MSL from all three generators, the
variants, and the manifests, and then runs the harness. `U32=1 run.sh ...`
also records the compiler crash with the 32-bit counter, which takes several
minutes and about 12 GB per attempt. `e2e.sh` times the WGSL through Dawn,
wgpu, and WebKit, times the same MSL in the harness, and compares them.

Generated files go to `gen/`, which git ignores. `results/` keeps the harness
tables and the other text output.

## Limits

- This is one kernel on one GPU and one macOS version. `../kuwahara`
  covers a real shader, and `../older-gpus` covers older Apple GPUs.
- No generator emits the hint. The script inserts it where a generator
  would, before the loop statement, so this shows what a generator could get.
- WebKit's MSL comes from the WebKit installed with macOS, so it changes with
  the system. Its MSL for GPU families below 9 is a rewrite that follows
  WebKit's source, and wasn't generated or run on such a GPU.
- Dawn comes from the npm package, whose Dawn commit I couldn't find. The
  option settings come from Dawn's source at `e832cc409215` (July 2026), and
  the dumped MSL agrees with them.
- The `naga manual` and `nobound manual` rows aren't the exact code wgpu
  runs, as described under Setup. A `preserveInvariance` variant option in the
  harness would fix that.
- The harness stops at the first variant that fails to compile, so the
  crashing `u32 folded+hint` variants have their own manifests.
- I tried three counter forms in naga's MSL: naga's `uint2`, and scalar 32 and
  64 bit counters. The hint is ignored with the `uint2` and 64 bit ones, and
  crashes the compiler with the 32 bit one. I didn't try a counter tested only
  at the loop's end.
- The slow rolled rows vary by 5 to 10% between runs. Native code hashes
  don't vary. I ran the main manifests twice, and every variant that both runs
  had got the same hash.
- Compile times are in `results/n*.txt` but are approximate, because other
  compiles were running at the same time.
- Math modes differ between the generators (fast for the hand MSL and naga,
  relaxed for Tint), so comparisons across generators include that.
