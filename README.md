# Loop unrolling in shaders

This repo measures whether Metal respects loop unroll hints, and how much
unrolling loops in WGSL source gains. The question behind it is whether a WGSL
preprocessor such as [WESL](https://wesl-lang.dev) should unroll loops itself,
or whether an unroll hint passed to the driver would be enough.

It was prompted by [a post by Aras
Pranckevicius](https://aras-p.info/blog/2026/10/05/Unroll-a-loop-make-shader-10x-faster/),
where unrolling the loops in a Blender shader by hand made it 10x faster on an
Apple GPU. WGSL has no unroll hint today, though the WebGPU group has discussed
one in [#4110](https://github.com/gpuweb/gpuweb/issues/4110) and
[#11073](https://github.com/gpuweb/gpuweb/issues/11073).

## Findings

- Metal respects `#pragma clang loop unroll(full)`. On the Blender shader, the
  hint makes it 9.5x faster and unrolling by hand makes it 10.8x faster.
- Unrolling in WGSL source already helps a lot, through both Dawn (Chrome) and
  wgpu (Firefox).
- If WGSL had a hint, it would work with the Metal code that Tint generates, and
  it would do nothing with the code that naga generates today.

So unrolling in source is the more dependable choice. It works today, it doesn't
depend on which WebGPU implementation or driver runs the shader, and it was as
fast as the hint or faster in nearly every test.

All timings are from one M5 Max on macOS 27.2.1. Nothing here has been measured
on another GPU, so [results from other hardware](#testing-other-hardware) would
be useful.

## Results

### Unrolling in WGSL

The kernel accumulates into two small arrays, indexed by the loop variable.
These are GPU times in ms through Dawn and wgpu, for the loop as written and
then unrolled in WGSL.

| Iterations | Dawn         | wgpu         |
| ---------- | ------------ | ------------ |
| 8          | 0.79 -> 0.78 | 12.1 -> 0.77 |
| 16         | 6.29 -> 1.48 | 9.58 -> 1.48 |
| 24         | 30.3 -> 2.65 | 32.7 -> 3.10 |
| 32         | 70.8 -> 4.27 | 71.8 -> 4.95 |

The Metal compiler unrolls the 8 iteration loop by itself in Dawn. It doesn't in
wgpu, because naga adds a counter to each loop to guard against infinite loops,
and the counter prevents unrolling.

### Unrolling in browsers

The [test page](web/README.md) runs similar kernels in a browser. These are the
speedups from unrolling in WGSL on the M5 Max.

| Shader                      | Chrome 159 | Firefox 162 | Safari 27.2 |
| --------------------------- | ---------- | ----------- | ----------- |
| small arrays, 4 iterations  | 1.0x       | 8.1x        | 1.7x        |
| small arrays, 8 iterations  | 1.0x       | 15.7x       | 1.6x        |
| small arrays, 16 iterations | 4.2x       | 6.4x        | 5.1x        |
| small arrays, 32 iterations | 13.4x      | 12.1x       | 13.6x       |
| image filter, 8 iterations  | 8.1x       | 8.9x        | 8.5x        |
| Blender's Kuwahara filter   | 11.0x      | 11.4x       | 11.1x       |
| noise without arrays, 8     | 1.1x       | 1.1x        | 1.1x        |

The Kuwahara filter is a WGSL port of the shader from the post. The image filter
is a simpler shader of the same kind, written for this test. Both have 8
iteration loops with a larger body than the small arrays shader, and unrolling
helps them in every browser. The noise shader has no arrays, and unrolling
hardly matters there.

### A hint in generated Metal code

This adds the pragma to the Metal code that Tint and naga generate for the same
kernel.

- With Tint's code the hint works. The result is 2 to 6% slower than unrolling
  in WGSL.
- With naga's code the hint has no effect, for two reasons. One is the loop
  counter. The other is that naga copies the loop index into a temporary for the
  exit test. Either one is enough to block the hint.
- A prototype naga patch removes both for loops with constant bounds, as Tint
  does. The hint then works, and the 8 iteration loop takes 0.77 ms even without
  a hint. The patched naga hasn't been run through wgpu, and its snapshot tests
  haven't been updated.

Details and the patch are in [experiments/webgpu](experiments/webgpu/README.md).

### Blender's Kuwahara shader

These are GPU times in ms for a Metal port of the shader from the post, at
filter size 8 on a 2048x1536 image.

| Variant                         | ms    | Speedup |
| ------------------------------- | ----- | ------- |
| no hint                         | 126.2 |         |
| `unroll(full)`                  | 13.3  | 9.5x    |
| unrolled by hand                | 11.7  | 10.8x   |

Without a hint, the compiler leaves the important loop rolled, though it has
only 8 iterations.

The hinted version is slower because the compiler optimizes arithmetic while the
loop is still rolled, and so misses a calculation that the 8 copies could share.
With that one optimization turned off, the two versions are within 1%. This
depends on the arithmetic in the shader, so the gap will differ for others.

Details are in [experiments/kuwahara](experiments/kuwahara/README.md).

### Older Apple GPUs

Xcode's Metal compiler respects the hint for every GPU from M1 to M5. This
compares compiled code, without timings. Disassembly shows the unrolled loop for
M1 and M2. For M3 to M5 there is no disassembler, so it is inferred from code
size.

On M3 and M4, the hinted Blender shader compiles to code that is 14 to 19%
larger than the version unrolled by hand, against 4 to 6% on the others. The
hint may be further behind there than on the M5.

Details are in [experiments/older-gpus](experiments/older-gpus/README.md).

## Unrolling in a preprocessor

Unrolling is mechanical when the iteration count is known at build time. Each
iteration becomes a copy of the body in its own braces, with the index declared
at the top:

```wgsl
{ let i = 0; w[i] += q; }
{ let i = 1; w[i] += q; }
```

A preprocessor has to handle these cases.

- `const i = 0;` can break valid code. WGSL rejects a constant index that is out
  of bounds even in code that never runs, so `if (i > 0) { x = w[i - 1]; }`
  fails to compile at `i = 0`. `let` avoids this. In our kernel `let` was 1 to
  2% slower than `const`, except in Dawn at 32 iterations, where it was 22%
  slower.
- `break` and `continue` in the body need to be rewritten or rejected.
- Loops bounded by a uniform or an `override` can't be fully unrolled, because
  the count isn't known at build time.
- Nested unrolled loops multiply the code size.

We haven't measured when unrolling starts to hurt. That probably depends on the
GPU and its compiler. An explicit attribute on the loop leaves the choice to the
shader author.

## Testing other hardware

The simplest test is the [web page](web/README.md), which runs in any browser
with WebGPU and gives results to copy.

To time the WGSL kernels through Dawn without a browser, you need Node 24. The
`webgpu` package includes Dawn builds for macOS, and for Linux and Windows on
x64. The script uses only WebGPU, but so far it has run only on macOS.

```sh
cd experiments/webgpu
pnpm install
node dawn-time.ts gen/timings wgsl/*.wgsl
```

It prints the GPU and the median time of each kernel. `n16-rolled` is the loop
as written with 16 iterations, and `n16-manual` is the unrolled version.

On another Apple GPU, the harness compares the Metal versions, with and without
the hint. It needs Xcode.

```sh
harness/build.sh
harness/build/harness harness/examples/guard/guard-16.json
```

The Blender shader takes one more step, described in [its
README](experiments/kuwahara/README.md).

## Not covered

- Other GPU vendors. The post saw a 2x gain from unrolling on an NVIDIA GPU.
- Unroll hints in HLSL and SPIR-V.

## Layout

- `web/` is the test page.
- `harness/` compares variants of a Metal kernel by GPU time and compiled code.
- `experiments/` has the three experiments above.
- `probe/` is the first prototype, which the harness replaced. It also covers
  partial hints and other loop forms.

Files derived from Blender's shader are licensed
[GPL-2.0-or-later](LICENSES/GPL-2.0-or-later.txt). They are
`web/src/Kuwahara.ts` and the files in `experiments/kuwahara/` that
[its README](experiments/kuwahara/README.md) lists. The built web page includes
the shader, so the GPL applies to the page as a whole.
