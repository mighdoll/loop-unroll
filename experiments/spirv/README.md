# Unroll hints in SPIR-V on AMD and Intel GPUs

This experiment asks two questions about Vulkan drivers: whether they unroll
small counted loops by themselves, and whether they act on SPIR-V's `Unroll`
loop control. It answers them from compiled code, without the GPUs. The
shaders are the kernels of the [test page](../../web/README.md), as SPIR-V
from the generators in Dawn (Chrome) and wgpu (Firefox). They are compiled
with AMD's own Vulkan compiler and with Mesa's drivers for AMD and Intel
GPUs. The results show code and not speed.

## Answer

Mesa's drivers, RADV for AMD and ANV for Intel, unroll every counted loop in
all seven kernels by themselves, on all eight GPUs tested, from both
generators' SPIR-V. They read the loop control, but at these sizes `Unroll`
has nothing to add.

- With `Unroll` on the counted loops, the code is byte-identical to the code
  without it, in all 168 combinations of kernel, generator, and GPU.
- With `DontUnroll`, every counted loop stays in the machine code.
- On RADV, Tint's loops compile to the same bytes as the same kernel unrolled
  in WGSL with `let`, for all seven kernels on all four AMD GPUs. On ANV the
  two have the same instruction count in every case. They are identical in
  13 of 28 cases, and the rest differ only in instruction order or register
  numbers.
- The hint does unroll loops past Mesa's own limits. In a kernel with 64 and
  256 iterations, ANV unrolls the loops only with the hint. RADV unrolls
  Tint's 64 iteration loops by itself and its 256 iteration loops only with
  the hint.

AMD's own compiler, LLPC in Radeon GPU Analyzer 2.15, also unrolls Tint's
loops by itself in all seven kernels, and also at 64 and 256 iterations.
`Unroll` leaves the code byte-identical, and `DontUnroll` keeps the loops.
But LLPC's own unrolling gives more code than unrolling in WGSL. On RDNA3,
array-8 has 299 instructions against 213 for the `let` version, because 72
multiply-adds stay separate multiplies and adds. Kuwahara has 1901 against
721, and in it 56 divisions use the full-precision division sequence, where
the `let` version computes a reciprocal. When Metal unrolls the Kuwahara
kernel for its hint on Apple GPUs, it also misses fused multiply-adds that
unrolling in source gets (see
[experiments/older-gpus](../older-gpus/README.md)).

naga's loop counter costs code on every compiler. On Metal it stops the
unrolling altogether.

- Mesa unrolls naga's loops but keeps the counter's exit test in every copy.
  On RADV naga's loop versions have 14 to 42% more instructions than naga's
  `let` versions. At 64 iterations the counter stops RADV from unrolling by
  itself.
- LLPC keeps one of the two counted loops in the array and filter kernels,
  and `Unroll` doesn't change that code. In the 64 iteration kernel,
  `Unroll` leaves more of naga's loops rolled than no hint does.

The Mali Offline Compiler, part of Arm Performance Studio, was run on the
same SPIR-V, but its results aren't published here, because of the terms of
Arm's [end user license
agreement](https://developer.arm.com/documentation/109779) for the package. No
offline Vulkan compiler from Qualcomm or NVIDIA is known to be available
without an account, so they weren't tried.

For a WESL hint, this means that on these Vulkan drivers a SPIR-V `Unroll`
would change nothing for loops this small, and could help past the drivers'
limits. Unrolling in WGSL gives the same code as Mesa's own unrolling, better
code than LLPC's, and none of naga's counters.

## Results

The kernels are those of the test page, from `web/src/Kernels.ts` and
`web/src/Kuwahara.ts`. A counted loop is a `for` loop over `i` from 0 to a
constant. The other loops, over the uniform `size` or over pixels, stay in
every version.

| Kernel | Counted loops | Other loops |
| ------ | ------------- | ----------- |
| `array-4` to `array-32` | 2, of 4 to 32 iterations | 1 |
| `filter-8` | 2, of 8 | 2 |
| `kuwahara` | 4, of 8, 4, 8, and 8 | 2 |
| `noise-8` | 1, of 8 | 1 |

The tables give instruction counts. The columns are Tint's and naga's SPIR-V
with the loops as written (loop) and unrolled in WGSL with `let`, and Tint's
SPIR-V with `DontUnroll` on its counted loops. The `Unroll` version is left
out, because its code is identical to the loop version's in every case.
`const` in place of `let` changes the instruction count by at most 3%,
except in naga's array-32 on Xe2, where it adds 44%. The full tables have
it.

- "same" means the code is identical to the `let` version's: the same bytes
  for AMD, and the same assembly text for Intel, whose assembly has no
  encodings.
- "1 loop" means that one counted loop is left in the machine code.
- "sel" counts select instructions. A loop that indexes an array in
  registers compares the index with each element's position and selects, so
  it has many.
- "scratch" is scratch memory in bytes, "ind" counts relative register moves
  (AMD) or indirectly addressed operands (Intel), and "spills" means the
  compiler spilled registers.

`results/<compiler>-<gpu>.md` has the full tables, with every variant, the
SPIR-V without naga's counter, register counts, and the compilers' cycle
estimates. `results/checks.txt` counts the cases behind the claims in the
answer.

### RADV (Mesa 26.3.2)

GCN 4 (`polaris10`, Radeon RX 580):

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 117, same | 117 | 155 | 117 | 201, 2 loops, 70 sel |
| array-8 | 201, same | 201 | 271 | 201 | 372, 2 loops, 140 sel |
| array-16 | 369, same | 369 | 503 | 369 | 686, 2 loops, 280 sel |
| array-32 | 705, same | 705 | 967 | 705 | 598, 2 loops, 80 sel, scratch 32768 |
| filter-8 | 458, same | 458 | 526 | 456 | 702, 2 loops, 244 sel |
| kuwahara | 661, same, 8 sel | 661, 8 sel | 750, 9 sel | 658, 8 sel | 1035, 4 loops, 350 sel |
| noise-8 | 542, same | 542 | 618 | 542 | 109, 1 loop |

RDNA2 (`navi21`, Radeon RX 6800):

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 104, same | 104 | 142 | 104 | 186, 2 loops, 70 sel |
| array-8 | 178, same | 178 | 248 | 178 | 347, 2 loops, 140 sel |
| array-16 | 326, same | 326 | 460 | 326 | 641, 2 loops, 280 sel |
| array-32 | 622, same | 622 | 884 | 622 | 451, 2 loops, 80 sel, scratch 32768 |
| filter-8 | 424, same | 424 | 492 | 422 | 667, 2 loops, 244 sel |
| kuwahara | 668, same, 8 sel | 668, 8 sel | 755, 9 sel | 664, 8 sel | 1013, 4 loops, 350 sel |
| noise-8 | 539, same | 539 | 615 | 539 | 106, 1 loop |

RDNA3 (`navi31`, Radeon RX 7900 XTX):

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 122, same | 122 | 165 | 122 | 235, 2 loops, 70 sel |
| array-8 | 207, same | 207 | 285 | 206 | 442, 2 loops, 140 sel |
| array-16 | 381, same | 381 | 527 | 380 | 818, 2 loops, 280 sel |
| array-32 | 717, same | 717 | 1007 | 716 | 612, 2 loops, 80 sel, scratch 32768 |
| filter-8 | 494, same | 494 | 576 | 493 | 849, 2 loops, 244 sel |
| kuwahara | 748, same, 8 sel | 748, 8 sel | 860, 9 sel | 744, 8 sel | 1236, 4 loops, 350 sel |
| noise-8 | 597, same | 597 | 702 | 596 | 124, 1 loop |

RDNA4 (`gfx1201`, Radeon RX 9070 XT):

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 122, same | 122 | 165 | 122 | 242, 2 loops, 70 sel |
| array-8 | 207, same | 207 | 285 | 206 | 459, 2 loops, 140 sel |
| array-16 | 380, same | 380 | 528 | 381 | 841, 2 loops, 280 sel |
| array-32 | 716, same | 716 | 1008 | 717 | 621, 2 loops, 80 sel, scratch 32768 |
| filter-8 | 506, same | 506 | 592 | 504 | 846, 2 loops, 204 sel |
| kuwahara | 750, same, 8 sel | 750, 8 sel | 860, 9 sel | 745, 8 sel | 1274, 4 loops, 350 sel |
| noise-8 | 597, same | 597 | 718 | 597 | 128, 1 loop |

With the loops kept, RADV indexes the arrays of up to 16 elements with
select chains, and puts the arrays of 32 in scratch memory.

### ANV (Mesa 26.3.2)

Gen9 (`skl`, HD Graphics 530):

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 121, 5 sel | 121, 5 sel | 162, 12 sel | 121, 5 sel | 203, 2 loops, 74 sel |
| array-8 | 209, 9 sel | 209, 9 sel | 278, 20 sel | 209, 9 sel | 370, 2 loops, 144 sel |
| array-16 | 384, 17 sel | 384, 17 sel | 509, 36 sel | 384, 17 sel | 698, 2 loops, 284 sel |
| array-32 | 2321, 33 sel, scratch 4096, spills | 2321, 33 sel, scratch 4096, spills | 2848, 68 sel, scratch 2048, spills | 2326, 33 sel, scratch 4096, spills | 1156, 2 loops, 4 sel, scratch 16384, spills |
| filter-8 | 462, 11 sel | 462, 11 sel | 529, 22 sel | 460, 11 sel | 681, 2 loops, 257 sel |
| kuwahara | 791, same, 45 sel, scratch 1024, spills | 791, 45 sel, scratch 1024, spills | 674, 54 sel | 780, 43 sel, scratch 1024, spills | 964, 4 loops, 390 sel |
| noise-8 | 521, same, 1 sel | 521, 1 sel | 596, 12 sel | 521, 1 sel | 114, 1 loop, 1 sel |

Xe-LP (`tgl`, Iris Xe):

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 121, 5 sel | 121, 5 sel | 161, 12 sel | 121, 5 sel | 199, 2 loops, 74 sel |
| array-8 | 209, 9 sel | 209, 9 sel | 277, 20 sel | 209, 9 sel | 357, 2 loops, 144 sel |
| array-16 | 384, 17 sel | 384, 17 sel | 508, 36 sel | 384, 17 sel | 664, 2 loops, 284 sel |
| array-32 | 2321, 33 sel, scratch 4096, spills | 2321, 33 sel, scratch 4096, spills | 2847, 68 sel, scratch 2048, spills | 2326, 33 sel, scratch 4096, spills | 1156, 2 loops, 4 sel, scratch 16384, spills |
| filter-8 | 461, 11 sel | 461, 11 sel | 527, 22 sel | 459, 11 sel | 661, 2 loops, 257 sel |
| kuwahara | 798, same, 45 sel, scratch 1024, spills | 798, 45 sel, scratch 1024, spills | 679, 54 sel | 787, 43 sel, scratch 1024, spills | 933, 4 loops, 390 sel |
| noise-8 | 544, same, 1 sel | 544, 1 sel | 618, 12 sel | 544, 1 sel | 116, 1 loop, 1 sel |

Xe-HPG (`dg2`, Arc A770M):

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 114, 5 sel | 114, 5 sel | 154, 12 sel | 114, 5 sel | 192, 2 loops, 74 sel |
| array-8 | 202, 9 sel | 202, 9 sel | 270, 20 sel | 202, 9 sel | 350, 2 loops, 144 sel |
| array-16 | 378, 17 sel | 378, 17 sel | 502, 36 sel | 378, 17 sel | 658, 2 loops, 284 sel |
| array-32 | 2156, 33 sel, scratch 4096, 317 ind, spills | 2156, 33 sel, scratch 4096, 317 ind, spills | 2591, 68 sel, scratch 2048, 341 ind, spills | 2156, 33 sel, scratch 4096, 317 ind, spills | 616, 2 loops, 4 sel, scratch 16384, 183 ind, spills |
| filter-8 | 456, 11 sel | 456, 11 sel | 522, 22 sel | 454, 11 sel | 656, 2 loops, 257 sel |
| kuwahara | 742, same, 45 sel, scratch 1024, 26 ind, spills | 742, 45 sel, scratch 1024, 26 ind, spills | 673, 54 sel | 729, 43 sel, scratch 1024, 25 ind, spills | 927, 4 loops, 390 sel |
| noise-8 | 538, same, 1 sel | 538, 1 sel | 612, 12 sel | 538, 1 sel | 110, 1 loop, 1 sel |

Xe2 (`bmg`, Arc B-series):

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 112, same, 5 sel | 112, 5 sel | 159, 16 sel | 112, 5 sel | 183, 2 loops, 74 sel |
| array-8 | 204, same, 9 sel | 204, 9 sel | 283, 28 sel | 217, 9 sel | 337, 2 loops, 144 sel |
| array-16 | 386, same, 17 sel | 386, 17 sel | 531, 52 sel | 406, 17 sel | 647, 2 loops, 284 sel |
| array-32 | 2055, same, 33 sel, scratch 8192, 411 ind, spills | 2055, 33 sel, scratch 8192, 411 ind, spills | 3739, 100 sel, scratch 8192, 939 ind, spills | 2055, 33 sel, scratch 8192, 411 ind, spills | 966, 2 loops, 4 sel, scratch 32768, 183 ind, spills |
| filter-8 | 465, same, 11 sel | 465, 11 sel | 535, 30 sel | 453, 11 sel | 634, 2 loops, 257 sel |
| kuwahara | 612, same, 47 sel | 612, 47 sel | 683, 66 sel | 610, 46 sel | 925, 4 loops, 392 sel |
| noise-8 | 542, same, 1 sel | 542, 1 sel | 624, 20 sel | 542, 1 sel | 108, 1 loop, 1 sel |

Where Tint's loop version isn't marked "same", it has the same instructions
as the `let` version in another order (the array kernels), or with other
registers and order (`filter-8`, where one scheduling annotation also
differs on Xe-HPG). ANV spills registers in array-32 whether the loop is
unrolled by the compiler or in WGSL. In Kuwahara on the first three GPUs,
naga's loop version is smaller than its `let` version, which spills.

### LLPC (Radeon GPU Analyzer 2.15)

RDNA3 (`gfx1100`):

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 170 | 130 | 218, 1 loop, 10 sel | 125 | 246, 2 loops, 68 sel |
| array-8 | 299 | 213 | 372, 1 loop, 10 sel | 209 | 429, 2 loops, 134 sel |
| array-16 | 376 | 376 | 1093, 1 loop, scratch 272, 1 ind | 374 | 154, 2 loops, scratch 272, 3 ind |
| array-32 | 712 | 712 | 997, 1 loop, scratch 528, 1 ind | 710 | 202, 2 loops, scratch 528, 3 ind |
| filter-8 | 582 | 468 | 670, 1 loop, 14 sel | 476 | 755, 2 loops, 200 sel |
| kuwahara | 1901, 2 sel | 721, 2 sel | 2010, 2 sel | 725, 2 sel | 1278, 4 loops, 306 sel |
| noise-8 | 524 | 682 | 659 | 681 | 129, 1 loop |

RDNA4 (`gfx1201`):

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 171 | 128 | 218, 1 loop, 10 sel | 125 | 243, 2 loops, 68 sel |
| array-8 | 298 | 214 | 367, 1 loop, 10 sel | 210 | 447, 2 loops, 134 sel |
| array-16 | 378 | 377 | 1102, 1 loop, scratch 272, 1 ind | 376 | 154, 2 loops, scratch 272, 3 ind |
| array-32 | 728 | 714 | 1025, 1 loop, scratch 528, 1 ind | 713 | 198, 2 loops, scratch 528, 3 ind |
| filter-8 | 627 | 499 | 723, 1 loop, 12 sel | 509 | 828, 2 loops, 166 sel |
| kuwahara | 1870, 2 sel | 732, 2 sel | 1971, 2 sel | 744, 2 sel | 1304, 4 loops, 304 sel |
| noise-8 | 525 | 683 | 661 | 683 | 134, 1 loop |

LLPC unrolls Tint's loops, but its code differs from the `let` version's in
every kernel.

- In array-8 on RDNA3, the loop version has 76 `v_mul_f32` and 73
  `v_add_f32`, against 4 and 1 in the `let` version, and 28 fused
  `v_fmac_f32` against 100.
- In Kuwahara, the loop version has 112 `v_div_scale_f32`, two for each of
  56 full-precision divisions. The `let` version and the version with
  `DontUnroll` have none, and divide with `v_rcp_f32`.
- In noise-8 the loop version is the smaller one, 524 instructions against
  682.

With naga's SPIR-V, the loop left in the array and filter kernels is the last
one, which runs after the outer loops and reads the arrays. In array-8 on
RDNA3, LLPC copies its first 6 iterations and keeps a loop for the last 2,
which indexes the arrays with select chains. In array-16 and array-32 that
loop reads the arrays from scratch memory with a relative register move
(`v_movrels_b32`). With `DontUnroll`, LLPC keeps the arrays of up to 8
elements in registers with select chains, and puts the larger ones in scratch
memory.

### Longer loops

Mesa unrolls every loop above by itself, so those results can't show whether it
obeys `Unroll` or just doesn't need it. This test uses loops that are long
enough for a compiler to stop unrolling them by itself. `array-64` and
`array-256` are array-32 with 64 and 256 iterations. Each has two counted loops.

| Compiler | Iterations | Tint's loops | naga's loops |
| --- | --- | --- | --- |
| Mesa, Intel (ANV) | 64 | unrolled only with `Unroll` | unrolled only with `Unroll` |
| Mesa, Intel (ANV) | 256 | unrolled only with `Unroll` | unrolled only with `Unroll` |
| Mesa, AMD (RADV) | 64 | unrolled without a hint | unrolled only with `Unroll` |
| Mesa, AMD (RADV) | 256 | unrolled only with `Unroll` | rolled without a hint, and the compile with `Unroll` didn't finish |
| AMD's LLPC | 64 | unrolled without a hint | one of two unrolled without a hint, and neither with `Unroll` |
| AMD's LLPC | 256 | unrolled without a hint | never unrolled |

Every GPU with the same compiler gave the same result. `DontUnroll` kept both
loops in every case.

- Mesa obeys the hint. It matters only for loops past Mesa's own limits, which
  are 32 iterations, or 128 for Tint's loops on AMD. The next section explains
  them.
- The hint can make things worse. With naga's loops, it made LLPC unroll less.
  RADV's compile of naga's `array-256` with `Unroll` was killed by signal 9 after
  about 25 seconds, presumably for lack of memory, with 7.5 GB free in the
  container.
- This doesn't show that unrolling such long loops makes them faster. The
  unrolled code needs more registers than the GPU has, so every compiler moves
  some values to slower memory.

`results/summary.md` has the number of loops left for each GPU, and the other
files in `results/` have the instruction counts and memory use.

## Unrolling rules in Mesa and LLPC

Mesa translates the SPIR-V loop control to NIR in `vtn_loop_control`
(`src/compiler/spirv/vtn_structured_cfg.c`). `Unroll` and `DontUnroll`
become `nir_loop_control_unroll` and `nir_loop_control_dont_unroll`.
`check_unrolling_restrictions` (`src/compiler/nir/nir_opt_loop_unroll.c`)
then unrolls a loop with `Unroll` whenever its trip count is known, and never
unrolls one with `DontUnroll`. Without a hint it unrolls a loop when one of
these holds.

- The loop indexes a function-local array with its induction variable, and
  its trip count is at most `max_unroll_iterations` (`force_unroll_array_access`
  in `nir_loop_analyze.c`). Every counted loop in these kernels but noise-8's
  does.
- The trip count is at most `max_unroll_iterations`, and the loop body's
  cost times the trip count is at most 26 times that limit.

`max_unroll_iterations` is 32 for RADV (`radv_shader.c`) and for ANV
(`brw_compiler.c`). RADV raises it to 128
(`max_unroll_iterations_aggressive`) for a loop whose unrolling removes all
control flow, or whose loads unrolling can pipeline. Unrolling naga's loops
can't remove all control flow, because the counter's exit stays in each
copy. That is consistent with RADV unrolling Tint's array-64 by itself and
not naga's. NIR can unroll a loop with naga's counter at all because it
handles a loop with two exits when one of them has a known trip count.

For LLPC, the last public source of its SPIR-V reader
([`SPIRVReader.cpp`](https://github.com/GPUOpen-Drivers/llpc/blob/dev/llpc/translator/lib/SPIRV/SPIRVReader.cpp),
`setLLVMLoopMetadata`, archived in 2025) turns `Unroll` into
`llvm.loop.unroll.full` and `DontUnroll` into `llvm.loop.unroll.disable`,
each with `llvm.loop.disable_nonforced`. The last one turns off LLVM's other
loop transformations. If RGA's newer `amdllpc` still does this, it would
explain naga's array-64 with `Unroll`. LLVM can't unroll that loop fully,
because the counter makes its trip count unknown, and the hint also stops
the partial unrolling that LLVM does without a hint.

## The SPIR-V

### naga

`naga-spv` writes the SPIR-V that wgpu passes to Vulkan, with naga from the
wgpu checkout at `18da915b3c44`. Its options are those that wgpu-hal's Vulkan
backend builds as `naga_options` in `Adapter::open`
(`wgpu-hal/src/vulkan/adapter.rs`, from line 2677), for a Vulkan 1.3 device
with `VK_EXT_robustness2`.

- SPIR-V 1.6, as wgpu-hal picks for Vulkan 1.3.
- Bounds checks `Restrict` for indices, so naga clamps each index into a
  local array that isn't a constant with `UMin`, as in `w[min(i, 7)]`.
  Buffers and images are `Unchecked`, because the device has
  `robustBufferAccess2` and `robustImageAccess2`.
- `force_loop_bounding` on (line 2870), so every loop has a `vec2<u32>`
  counter and an exit test on it.
- The capabilities that every Vulkan device has, plus `SampledCubeArray` and
  `SampleRateShading`.

wgpu-hal always sets its `SEPARATE_ENTRY_POINTS` workaround
(`adapter.rs`, line 2300). So it writes the SPIR-V when it creates the
pipeline, in `compile_stage` (`wgpu-hal/src/vulkan/device.rs`, line 699),
with the entry point and the pipeline layout's binding map. `naga-spv` does
the same. The binding map numbers each bind group's entries in order, and
wgpu-core sorts the entries of a derived layout by binding
(`bgl_entry_map.sort()` in `wgpu-core/src/device/resource.rs`). So for these
kernels, whose bindings run from 0 without gaps, the map keeps the WGSL
binding numbers.

`naga-nobound` is the same SPIR-V with `force_loop_bounding` off, to
separate the counter's effect. It is in the full tables.

The SPIR-V from `naga-spv` hasn't been compared with SPIR-V captured from
wgpu itself. For Metal, the same options gave MSL byte-identical to wgpu's
(see [experiments/webgpu](../webgpu/README.md)).

### Tint

`tint-spv` writes the SPIR-V that Dawn's Vulkan backend generates, with Tint
from the Dawn checkout at `e832cc409215`. The `tint` command line tool doesn't
expose most of Dawn's options, so `tint-spv` is a small program that links
Tint's libraries and sets them as `ShaderModuleVk.cpp` does, with the
defaults of Dawn's own platform (`src/dawn/platform/DawnPlatform.cpp`) and
of `PhysicalDeviceVk.cpp` for an AMD or Intel GPU.

- SPIR-V 1.4, the Vulkan memory model, and maximal reconvergence. Dawn turns
  on maximal reconvergence by default, but Chrome doesn't use it yet. Chromium's
  `DawnPlatform::IsFeatureEnabled` returns false for features that it has no
  flag for, and in December 2026 this was one of them. The `tint-noreconv`
  generator leaves it out, and it compiles to the same code on these targets.
- Robustness on, with integer range analysis. Tint proves the index of each
  counted loop in bounds, so it doesn't clamp it, and it adds no clamps to
  these kernels. Buffers and images are left to the driver's robustness.
- Uniform buffers decomposed into arrays of `vec4<u32>`, and symbol names
  stripped.

Tint adds a loop counter only to the loops it can't prove finite. Here those
are the loops over `size` and over pixels, so the counted loops have none.

To check `tint-spv`, `dawn-spv.ts` runs the Dawn in the `webgpu` npm package
(0.3.10) on RADV and ANV through drm-shim, as described below, and saves the
SPIR-V that Dawn logs. Dawn picks its toggles for the device it finds, so
this is the SPIR-V that Chrome on Linux would generate with that Dawn
version. `dawn-check.sh` compares it with `tint-spv`'s, and
`results/dawn-check.txt` has the result. In 38 of the 42 dumps, Dawn's SPIR-V
is the same as `tint-spv`'s except in two ways.

- That Dawn predates maximal reconvergence, so the comparison is with
  `tint-spv --no-reconvergence`. Maximal reconvergence changed no compiled
  code, in any of the 41 Tint modules on any of the ten targets.
- Dawn numbers the Kuwahara kernel's bindings with its buffers before its
  textures, where `tint-spv` keeps the WGSL numbers.

Dawn's log garbled the other 4 dumps, which are among the largest. One of
them repeats parts of the disassembly.

### Hints

`hint.py` sets the loop control of each counted loop's `OpLoopMerge` to
`Unroll` or `DontUnroll`, and changes no other word. It finds a counted loop
by its exit test, the first conditional branch in the loop whose condition
is an integer comparison. It skips the counter checks that exit the loop on
one side, and takes the loop when the comparison has a constant operand. It
fails unless it changes exactly the kernel's number of counted loops, from
the table above.

`spirv.sh` validates every module with `spirv-val` from SPIRV-Tools at
`a665e21f`, the revision in Dawn's DEPS. naga's modules with local arrays
fail one Vulkan rule, because naga puts an `ArrayStride` decoration on the
types of function variables (VUID-StandaloneSpirv-None-10684). Drivers
accept that, so the script checks naga's modules against every other Vulkan
rule and against SPIR-V 1.6.

## Compilers

| Compiler | Used by | Version | GPUs |
| --- | --- | --- | --- |
| RADV | Mesa, most Linux systems with AMD GPUs | Mesa 26.3.2 (Debian sid) | GCN 4, RDNA2, RDNA3, RDNA4 |
| ANV | Mesa, most Linux systems with Intel GPUs | Mesa 26.3.2 (Debian sid) | Gen9, Xe-LP, Xe-HPG, Xe2 |
| LLPC | AMDVLK, AMD's discontinued open source Linux driver | RGA 2.15.0.30 | RDNA3, RDNA4 |

Mesa's drivers run in a Debian container without a GPU, through drm-shim,
which answers the kernel driver's calls. Debian's `mesa-drm-shim` package has
the AMD shim, and `AMDGPU_GPU_ID` picks the GPU. In Mesa 26.3.2 the older
`AMD_FORCE_FAMILY` setting prints that it was removed in favor of the shim
(`ac_gpu_info.c`). Debian doesn't package the Intel shim, so it is built
from Mesa's 26.3.2 source, and `INTEL_STUB_GPU_PLATFORM` picks the GPU.
Nothing is submitted to a GPU.

`mesa/vkpipe.c` creates a compute pipeline from each module with
`VK_KHR_pipeline_executable_properties`, and saves the driver's statistics
and its final assembly. It enables the features that Dawn enables on these
devices: `robustBufferAccess`, `VK_EXT_robustness2`, the Vulkan memory model,
and maximal reconvergence.

Radeon GPU Analyzer's offline Vulkan mode (`-s vk-spv-offline`) runs
`amdllpc`, the pipeline compiler of AMDVLK, which is built on LLVM. It isn't
Mesa's compiler. RGA's release notes say that AMD discontinued AMDVLK, and
that AMD's Linux driver package now installs RADV in its place. Which compiler
AMD's Windows driver uses isn't shown here. RGA's offline mode accepts RDNA2
(`gfx1030`) and then writes nothing, because its `amdllpc` reports "Invalid
gfxip: gfx1030", so RDNA2 is covered by RADV only. RGA's live driver mode
would use the AMDVLK driver that RGA bundles, under a separate AMD license,
and it isn't used here.

### Counting loops

`report.py` reads each compiler's assembly. For AMD code, it builds the
control flow graph and counts natural loops, the blocks that are the target
of a branch from a block they dominate. A count of backward branches would be
too high, because LLPC's structurizer adds backward jumps on some loop exit
paths. For Intel code it reads ANV's `Loops` statistic. Two checks in
`results/checks.txt` support the counts. For all 652 RADV modules, the count
matches the loops in RADV's final NIR. For all 656 ANV modules, the `Loops`
statistic matches the number of `while` instructions.

## Rerunning

This needs Docker with x86_64 emulation, Node 24, pnpm, Rust, CMake, and
Ninja. Put each download in an empty directory of its own. It takes about 20
minutes, most of it in builds and RGA's compiles under emulation.

1. Get the sources that the Dawn checkout's DEPS lists for SPIRV-Headers,
   SPIRV-Tools, and Abseil, into `<deps>/spirv-headers/src`,
   `<deps>/spirv-tools/src`, and `<deps>/abseil/src`. Then build `tint-spv`,
   and the SPIRV-Tools command line tools.

   ```sh
   ./build-tint.sh <dawn checkout> <deps> <tint build dir>
   cmake -G Ninja -S <deps>/spirv-tools/src -B <spirv-tools build dir> \
     -DCMAKE_BUILD_TYPE=Release -DSPIRV_SKIP_TESTS=ON -DSPIRV_WERROR=OFF \
     -DSPIRV-Headers_SOURCE_DIR=<deps>/spirv-headers/src
   ninja -C <spirv-tools build dir> spirv-val spirv-dis spirv-as
   ```

2. Write the WGSL and the SPIR-V.

   ```sh
   pnpm install
   node wgsl.ts
   ./spirv.sh <wgpu checkout> <tint build dir>/tint-spv <spirv-tools build dir>/tools
   ```

3. Compile with Mesa. Build the image, and build the Intel shim from Mesa's
   source for the version in the image (`mesa-26.3.2.tar.xz` from
   archive.mesa3d.org, extracted to `<mesa>`).

   ```sh
   docker build --platform linux/amd64 -t loop-unroll-spirv-mesa mesa
   docker run --rm --platform linux/amd64 -v <mesa>:/mesa:ro -v <shim build>:/build \
     loop-unroll-spirv-mesa sh -c 'meson setup /build/b /mesa --wrap-mode=nodownload \
       -Dvulkan-drivers= -Dgallium-drivers= -Dplatforms= -Dglx=disabled \
       -Degl=disabled -Dgbm=disabled -Dopengl=false -Dgles1=disabled \
       -Dgles2=disabled -Dllvm=disabled -Dtools=drm-shim,intel \
       -Dvalgrind=disabled -Dlibunwind=disabled -Dzstd=enabled &&
       ninja -C /build/b src/intel/tools/libintel_noop_drm_shim.so'
   docker run --rm --platform linux/amd64 -v "$PWD":/e \
     -v <shim build>/b/src/intel/tools:/shim:ro \
     -e INTEL_SHIM=/shim/libintel_noop_drm_shim.so loop-unroll-spirv-mesa \
     sh /e/mesa/compile.sh radv:polaris10 radv:navi21 radv:navi31 radv:gfx1201 \
       anv:skl anv:tgl anv:dg2 anv:bmg
   ```

4. Compile with RGA, extracted from `rga-linux-2.15.tgz` in the 2.15 release
   of GPUOpen-Tools/radeon_gpu_analyzer to `<rga>`. Its offline Vulkan mode
   needs Ubuntu 24.04.

   ```sh
   docker run --rm --platform linux/amd64 -v "$PWD":/e -v <rga>:/rga:ro \
     ubuntu:24.04 sh /e/rga/compile.sh gfx1100 gfx1201
   ```

5. Write the tables.

   ```sh
   python3 -I report.py > results/checks.txt
   ```

To check `tint-spv` against Dawn, run `dawn-spv.ts` in the Mesa image with
Node 24 for Linux x64 mounted at `/node`, once per driver, and compare.

```sh
docker run --rm --platform linux/amd64 -v "$PWD":/e -v <node>:/node:ro -w /e \
  -e VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/radeon_icd.json \
  -e LD_PRELOAD=/usr/lib/x86_64-linux-gnu/libamdgpu_noop_drm_shim.so \
  -e AMDGPU_GPU_ID=navi31 loop-unroll-spirv-mesa \
  /node/bin/node dawn-spv.ts gen/dawn/radv-navi31 gen/wgsl/*.wgsl
./dawn-check.sh <spirv-tools build dir>/tools > results/dawn-check.txt
```

For ANV, use `intel_icd.json`, the Intel shim, `INTEL_STUB_GPU_PLATFORM=tgl`,
and `gen/dawn/anv-tgl`.

`arm/compile.sh` runs the Mali Offline Compiler on the modules in `gen/spv`,
and `arm/report.py` tabulates its reports. They need Arm Performance Studio,
and their output isn't part of this repo.

## Limits

- This compares compiled code and not speed. Fewer instructions or fewer
  loops don't always mean faster code, and the scratch memory in the larger
  kernels may matter more than the counts.
- The compilers' own cycle estimates are in the full tables, but they don't
  follow loops and branches the way the code runs. On RDNA3, ACO estimates
  naga's array-8 loop version at 210 cycles and its `let` version at 782,
  though the loop version has more instructions for the same work. So
  compare estimates only between versions with the same control flow.
- A user's driver may differ. These are Mesa 26.3.2 and RGA 2.15's `amdllpc`.
  Older Mesa versions may have other limits. AMD's Windows driver and the
  drivers for Arm, Qualcomm, NVIDIA, and Apple GPUs aren't covered here
  (Apple's are in [experiments/older-gpus](../older-gpus/README.md)).
- RGA says its offline mode may not match a live driver.
- The SPIR-V follows wgpu at `18da915b3c44` and Dawn at `e832cc409215`, and a
  browser's version may differ. The Dawn check covers the `webgpu` npm
  package's Dawn on two drivers. The naga SPIR-V is checked against wgpu's
  source and not against SPIR-V captured from wgpu.
- Drm-shim runs the real drivers, but it reports a fixed set of device
  properties for each GPU. A driver that chose different code paths from
  properties that the shim doesn't report correctly would differ on real
  hardware.

## Files

- `wgsl.ts` writes the WGSL, `spirv.sh` the SPIR-V, with `naga-spv/`,
  `tint-spv/`, and `hint.py`. `build-tint.sh` builds `tint-spv`.
- `mesa/` has the Dockerfile, `vkpipe.c`, and `compile.sh` for RADV and ANV.
  `rga/compile.sh` runs RGA.
- `report.py` writes `results/`, and `dawn-spv.ts` and `dawn-check.sh` check
  `tint-spv` against Dawn.
- `gen/` holds everything generated, and git ignores it.

The Kuwahara kernel is a port of Blender's shader, licensed
GPL-2.0-or-later. No committed file here is derived from it, since
`wgsl.ts` only imports `web/src/Kuwahara.ts`. The generated files under
`gen/` whose names start with `kuwahara` are derived from it. The WGSL and
the SPIR-V disassembly keep the license header. The binary SPIR-V and the
compilers' output can't hold it.
