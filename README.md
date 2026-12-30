# Loop unrolling in shaders

Unrolling a shader's loops can make it many times faster, or slower, depending on
the GPU, the browser, and the shader. Please help us measure more of them.

## Help us test

Run any of these tests, and paste the results into a
[new issue](https://github.com/mighdoll/loop-unroll/issues/new). Add your device
and GPU driver version if you know them.

| Test | Most useful on | What it takes |
| --- | --- | --- |
| [Web page](https://loop-unroll.wesl-lang.dev) | Android phones, especially with Qualcomm GPUs, and Windows PCs with Intel or AMD GPUs, in both Chrome and Firefox | a browser and about a minute |
| [Stress test](https://loop-unroll.wesl-lang.dev/stress.html), a web page with longer loops | older phones and laptops | a browser and a minute or two. It can crash the tab, so save your work first. |
| [Android hint test](#android-hint-test) | phones with Qualcomm GPUs | a computer with `adb` |
| [Mac hint test](#mac-hint-test) | Macs with an M1 to M4 | Xcode's command line tools |

We'd also like to hear about [your shaders](#your-shaders), with no test to run.

The two hint tests time a loop with a hint that asks the driver to unroll it,
which a web page can't do.

### Android hint test

This is a small Vulkan program that runs through `adb`, with no app to install.
Download `loop-unroll-vulkan.zip` from the
[releases](https://github.com/mighdoll/loop-unroll/releases), and follow the
[steps for Android](native-vulkan/README.md#android).

So far it has run only on Pixels with Arm GPUs. It can crash partway in a phone's
driver, and then the report so far is still useful. The zip also has programs for
Windows and Linux.

### Mac hint test

These commands time a Metal kernel. We have compiled code for the M1 to M4, and
no timings. You need macOS 12 or later. The two runs take 5 seconds on an M5 Max.
Paste what they print into the issue.

```sh
git clone https://github.com/mighdoll/loop-unroll.git
cd loop-unroll
harness/build.sh
harness/build/harness harness/examples/guard/guard-8.json
harness/build/harness harness/examples/guard/guard-16.json
```

### Your shaders

Which loops do you unroll by hand, or wish you could? How many iterations do they
have? Has unrolling ever made a shader slower, or broken it? Tell us in a
[new issue](https://github.com/mighdoll/loop-unroll/issues/new).

## About this repo

This repo measures when unrolling a shader's loops makes it faster, and when it
backfires, across GPUs, drivers, and browsers. Some drivers unroll loops by
themselves, and some do it when a hint in the shader asks them to. The question
behind the tests is who should unroll a loop in a WGSL shader: a preprocessor
such as [WESL](https://wesl-lang.dev), the browser, or the GPU's driver.

It was prompted by [a post by Aras
Pranckevicius](https://aras-p.info/blog/2026/10/05/Unroll-a-loop-make-shader-10x-faster/),
where unrolling the loops in a Blender shader by hand made it 10x faster on an
Apple GPU. WGSL has no way to ask for that today. The WebGPU group
[agreed in 2023](https://github.com/gpuweb/gpuweb/wiki/WGSL-2023-05-30-Minutes)
on two attributes, `@unroll` and `@no_unroll`, and hasn't added them to WGSL. The
discussion is in [#4110](https://github.com/gpuweb/gpuweb/issues/4110) and
[#11073](https://github.com/gpuweb/gpuweb/issues/11073).

## Findings

The answer depends on the compiler that each platform uses.

| Platform and compiler | Unrolls by itself? | Respects a hint? |
| --- | --- | --- |
| Apple, Metal | only small loops | yes in Tint's and WebKit's code, no in naga's |
| Android, Arm's driver | not in Chrome, on the three phones tested | no, on the two phones tested |
| Windows, DXC | only very small loops, then it's up to the driver | yes in Tint's code, no in naga's |
| Windows, NVIDIA's driver | in Chrome but not in Firefox, on the one laptop tested | not tested |
| Linux, Mesa (AMD and Intel) | yes, up to its limits | yes, but it isn't needed for small loops |
| AMD's LLPC | yes, but usually with worse code than unrolling in WGSL | reads it, but it has nothing to add |

Tint is the shader compiler in Chrome, and naga is the one in Firefox. Safari's
is part of WebKit.

- Unrolling in WGSL makes Blender's shader 11x faster on an M5 Max, in Chrome,
  Firefox, and Safari. It's 14x faster on an iPhone 14 Pro Max and 8x faster on
  a Pixel 6a.
- On the phones, unrolling loops of up to 16 iterations helps a lot. Unrolling
  32 iterations gains little on a Pixel 6a and an iPhone 14 Pro Max, and makes
  the loop 7x faster on a Pixel 8a.
- On a Windows laptop with an NVIDIA GPU, unrolling makes no difference in
  Chrome, and makes the shaders with arrays 5x to 27x faster in Firefox.
- On Linux with Mesa, Chrome's loops compile to the same code as loops unrolled
  in WGSL, or nearly the same, so unrolling should make no difference there.
- naga's loops are harder to unroll than Tint's. A WGSL hint would need changes
  in naga before it could work on Metal or DXC. Without a hint, Metal's compiler
  leaves loops rolled in naga's code that it unrolls in Tint's, and NVIDIA's
  Windows driver seems to do the same.
- In WebKit's code a hint works on Metal, but less well than unrolling in WGSL.
  WebKit adds a counter to every loop, and on recent Apple GPUs the compiler
  has to keep it in each unrolled copy. A hinted loop then takes 1.7 to 1.9
  times as long as a loop unrolled in WGSL.
- Chrome guards every branch on phones with Arm GPUs, and soon on phones with
  Qualcomm GPUs, which hides a loop's length. On a Pixel 6a and a Pixel 8, the
  guards stop Arm's driver from unrolling loops that it otherwise unrolls. Loops
  of 8 and 16 iterations that index small arrays then take 6 to 77 times as long. The driver ignores a hint, with or without the guards.
  Mesa's AMD driver acts on hints, but not on guarded loops. In Chrome on a
  Pixel 8a, turning the guards off makes the same loops as fast as their unrolled
  versions ([details](web/results/README.md#why-loops-are-slow-in-chrome-on-android)).

So for loops of up to about 16 iterations, unrolling in source is the more
dependable choice. It works today in every browser, and it helps a lot where the
compiler doesn't unroll by itself. Where the compiler does, it cost little in
these tests. The noise shader has 30% more instructions with LLPC, and Blender's
shader is 10% slower in Chrome on the NVIDIA laptop.

Longer loops are a risk. On an M5 Max, unrolling 32 iterations of a large body
makes it 2x slower, and unrolling 256 takes seconds to compile (see [When
unrolling hurts](#when-unrolling-hurts)). Unrolling should be a choice that the
shader's author makes for each loop.

The timings are from Apple devices, three Android phones, and one Windows laptop.
The results for DXC, Linux, and older Macs come from compiled code, so [timings
from other hardware](#more-ways-to-test) would be useful.

## Results

### Unrolling in WGSL

The kernel accumulates into two small arrays, indexed by the loop variable.
These are GPU times in ms through Dawn, wgpu, and WebKit, for the loop as
written and then unrolled in WGSL. Dawn is Chrome's WebGPU implementation, and
wgpu is Firefox's.

| Iterations | Dawn         | wgpu         | WebKit       |
| ---------- | ------------ | ------------ | ------------ |
| 8          | 0.79 -> 0.78 | 12.1 -> 0.77 | 1.31 -> 0.80 |
| 16         | 6.29 -> 1.48 | 9.61 -> 1.48 | 7.84 -> 1.52 |
| 24         | 30.2 -> 2.65 | 32.9 -> 3.10 | 35.5 -> 3.05 |
| 32         | 67.0 -> 4.27 | 67.2 -> 4.95 | 65.5 -> 4.62 |

The Metal compiler unrolls the 8 iteration loop by itself in Dawn. It doesn't in
wgpu, because naga adds a counter to each loop to guard against infinite loops,
and the counter prevents unrolling. WebKit adds a counter to each loop too. The
compiler still unrolls the 8 iteration loop, but it keeps the counter in each
copy, because WebKit declares the counter `volatile`.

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

At 4 and 8 iterations, Safari's loops are 1.6x to 1.7x slower than the unrolled
versions, where Chrome's are as fast. That is the cost of WebKit's loop counter.

### Phones and tablets

These are speedups from the same page on other devices.

| Shader                      | Pixel 6a, Chrome  | iPhone 14 Pro Max | iPad Pro M4, Safari |
| --------------------------- | ----------------- | ----------------- | ------------------- |
| small arrays, 4 iterations  | 27.8x             | 2.2x              | 1.7x                |
| small arrays, 8 iterations  | 54.2x             | 2.3x              | 1.6x                |
| small arrays, 16 iterations | 18.5x             | 16.2x             | 4.7x                |
| small arrays, 32 iterations | 1.0x              | 1.3x              | 3.6x                |
| image filter, 8 iterations  | 17.8x             | 11.3x             | 8.9x                |
| Blender's Kuwahara filter   | 7.9x              | 14.3x             | 13.0x               |
| noise without arrays, 8     | 1.1x              | 1.2x              | 1.2x                |

Chrome for Android makes loops hard to unroll on Arm GPUs, and soon on Qualcomm
GPUs. To avoid a driver bug, it combines each branch condition, including a
loop's exit test, with a value that the compiler can't predict. That explains
the Pixel's slow loops. A [native Vulkan
test](native-vulkan/README.md#on-a-pixel-6a) on the phone ran the shaders with
and without these guards, and without them Arm's driver unrolls the loops by
itself.

Details are in [web/results](web/results/README.md).

### Windows with an NVIDIA GPU

These are speedups from the same page on a laptop with an RTX 4060.

| Shader                      | Chrome 155 | Firefox 162 |
| --------------------------- | ---------- | ----------- |
| small arrays, 4 iterations  | 1.0x       | 5.3x        |
| small arrays, 8 iterations  | 1.0x       | 11.8x       |
| small arrays, 16 iterations | 1.0x       | 20.3x       |
| small arrays, 32 iterations | 1.0x       | 26.6x       |
| image filter, 8 iterations  | 1.0x       | 13.1x       |
| Blender's Kuwahara filter   | 0.9x       | 12.1x       |
| noise without arrays, 8     | 1.1x       | 1.2x        |

Chrome's loops are already as fast as its unrolled versions. Firefox's loops
take 5 to 18 times as long as Chrome's, on the same GPU and driver, and its
unrolled versions are as fast as Chrome's or faster.

DXC leaves these loops in place in both browsers' code (see
[Windows](#windows)). So NVIDIA's driver probably unrolls Tint's loops, and
doesn't unroll naga's. The likely cause is naga's loop counter, which also
stops Metal's compiler from unrolling. That isn't tested on this driver.

Details are in
[web/results](web/results/README.md#chrome-and-firefox-on-windows).

### A hint in generated Metal code

This adds the pragma to the Metal code that Tint, naga, and WebKit generate for
the same kernel. All three add a counter to loops, to guard against infinite
loops. They differ in which loops get one.

| | Tint | naga | WebKit |
| --- | --- | --- | --- |
| Loops with a counter | those it can't prove finite | all | all |
| Metal unrolls an 8 iteration loop by itself | yes | no | yes, with the counter in each copy |
| A hint on a longer loop | works | has no effect | works, with the counter in each copy |

- With Tint's code the hint works. The result is 2 to 6% slower than unrolling
  in WGSL.
- With naga's code the hint has no effect, for two reasons. One is the loop
  counter. The other is that naga copies the loop index into a temporary for the
  exit test. Either one is enough to block the hint.
- A prototype naga patch removes both for loops with constant bounds, as Tint
  does. The hint then works, and the 8 iteration loop takes 0.77 ms even without
  a hint. The patched naga hasn't been run through wgpu, and its snapshot tests
  haven't been updated.
- With WebKit's code the hint works, but the result takes 1.7 to 1.9 times as
  long as unrolling in WGSL. On Apple GPUs from the M3 and the A17 Pro on,
  WebKit's counter is `volatile`, and the compiler has to keep it in each
  unrolled copy. With the counter cut from the loops, the hinted kernel is as
  fast as unrolling in WGSL. WebKit writes a plain counter for older Apple GPUs.
  That form wasn't run on one.

WebKit's code is what the WebKit of Safari 27.2 generates. The experiment reads
it from the error that WebKit reports when Metal rejects a shader.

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

The hinted version is slower partly because the compiler rearranges arithmetic
while the loop is still rolled. That splits a multiply-add into two instructions,
and unrolling copies the extra one 8 times. With that optimization turned off in
both versions, the hinted one gets faster, the one unrolled by hand gets slower,
and they are within 1%. This depends on the arithmetic in the shader, so the gap
will differ for others.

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

### Windows

DXC is Microsoft's HLSL compiler. This compares the DXIL that it produces, which
is what a Direct3D 12 driver receives.

- Without a hint, DXC leaves every loop of 8 or more iterations rolled, with the
  small arrays in memory. The driver may still unroll them, which DXIL can't
  show. The [timings above](#windows-with-an-nvidia-gpu) suggest that NVIDIA's
  driver unrolls Tint's loops, and not naga's.
- With Tint's HLSL, `[unroll]` has the same effect as unrolling in WGSL.
- With naga's HLSL, `[unroll]` is ignored without a warning. The cause is the
  temporary in the exit test, as on Metal. With only that fixed, the loop
  counter turns `[unroll]` into a compile error.

Details are in [experiments/hlsl](experiments/hlsl/README.md).

### Linux, AMD and Intel

This compares machine code from Mesa's Vulkan drivers for 8 GPUs, and from AMD's
own LLPC compiler for 2 GPUs.

- Mesa unrolls all the loops by itself, so SPIR-V's `Unroll` changes nothing.
  Past its limits, at 64 or 256 iterations, the hint does matter.
- LLPC also unrolls by itself, but less well than unrolling in WGSL. Its code
  for Blender's shader has 1901 instructions, against 721.
- naga's loop counter costs code on both. On AMD GPUs with Mesa, its loops have
  14 to 42% more instructions than its unrolled versions.

Details are in [experiments/spirv](experiments/spirv/README.md).

### When unrolling hurts

The [stress test](https://loop-unroll.wesl-lang.dev/stress.html) unrolls loops of
8 to 256 iterations. These are the results from Chrome 162 on an M5 Max, as the
speedup from unrolling, and the time to compile the unrolled shader. As loops,
the shaders compile in 17 to 52 ms.

| Iterations | Small body with arrays | Large body, no arrays | Large body with arrays |
| ---------- | ---------------------- | --------------------- | ---------------------- |
| 8          | 1.0x, 21 ms            | 1.0x, 40 ms           | 1.0x, 50 ms            |
| 16         | 4.0x, 23 ms            | 1.0x, 70 ms           | 0.9x, 108 ms           |
| 32         | 11.9x, 43 ms           | 0.9x, 129 ms          | 0.5x, 246 ms           |
| 64         | 2.4x, 105 ms           | 0.6x, 351 ms          | 0.4x, 602 ms           |
| 128        | 1.1x, 212 ms           | 0.5x, 930 ms          | 0.3x, 1703 ms          |
| 256        | 0.9x, 511 ms           | 0.4x, 2886 ms         | 0.4x, 5863 ms          |

- The best number of iterations depends on the body. At 32, unrolling makes the
  small body 11.9x faster and the large body with arrays 2x slower.
- No shader failed, and every unrolled version gave the loop's output.
- When the unrolled code needs more registers than the GPU has, compilers move
  values to slower memory. That makes a shader slower rather than broken. The
  [Pixel 6a](native-vulkan/README.md#on-a-pixel-6a) and Mesa's Intel driver do
  this at 32 iterations.
- A very long loop can exhaust the compiler's memory, with a hint too. Mesa's
  compile of a 256 iteration loop with `Unroll` was killed, probably for that
  reason ([experiments/spirv](experiments/spirv/README.md)).

Nothing failed on a [Pixel 8a](web/results/stress/pixel-8a-chrome-159.md) either.
There, unrolling 64 or more iterations of the large body without arrays makes it
about 4x slower, and the slowest compile took 21.5 s. Older phones and drivers
are where a failure seems most likely, and nobody has tested one.

WebGPU gives an app little to decide with. `adapter.info` has the GPU's vendor
and architecture, such as "arm valhall", and a browser may leave them empty. It
has no register count or driver version. An app can compile both versions, time
them, and keep the faster one. It can also use the loop when
`createComputePipelineAsync()` rejects the unrolled version.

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
- Nested unrolled loops multiply the code size, so the compile times
  [above](#when-unrolling-hurts) apply to the product of their counts.

## More ways to test

The [test page](https://loop-unroll.wesl-lang.dev) can't test a hint, because
WGSL has none. A
[native Vulkan program](native-vulkan/README.md) for Windows, Linux, and Android
shows whether a driver acts on SPIR-V's `Unroll`. The two real GPUs that it
has run on are in a [Pixel 6a](native-vulkan/README.md#on-a-pixel-6a) and a
[Pixel 8](native-vulkan/README.md#on-a-pixel-8).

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

On an Apple GPU, the [harness](harness/README.md) compares Metal kernels with and
without the hint. The Blender shader takes one more step than the commands at the
top of this page, described in [its README](experiments/kuwahara/README.md).

## Not covered

- Qualcomm GPUs, and NVIDIA GPUs on Linux. The post saw a 2x gain from
  unrolling on an NVIDIA GPU.
- Whether Android drivers other than Arm's act on a hint.
- Fragment shaders. Every test here is a compute shader.
- What Intel's and AMD's Windows drivers do with the loops that DXC leaves in
  place.
- FXC, the older HLSL compiler.

## Layout

- `web/` is the test page.
- `native-vulkan/` is the program that tests Vulkan drivers.
- `harness/` compares variants of a Metal kernel by GPU time and compiled code.
- `experiments/` has the experiments above, one per directory.
- `probe/` is the first prototype, which the harness replaced. It also covers
  partial hints and other loop forms.

Files derived from Blender's shader are licensed
[GPL-2.0-or-later](LICENSES/GPL-2.0-or-later.txt). They are
`web/src/Kuwahara.ts`, the Kuwahara modules in `native-vulkan/spv/`, and the
files in `experiments/kuwahara/` that [its
README](experiments/kuwahara/README.md) lists. The built web page includes the
shader, so the GPL applies to the page as a whole.
