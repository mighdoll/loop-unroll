# Kuwahara: unroll hint against manual unrolling

This experiment checks Metal's `#pragma clang loop unroll(full)` on a real
shader whose loops Blender unrolls in source. The shader is Blender's
anisotropic Kuwahara compositor filter. Its commit 34c1fdf851cf unrolls four
loops over the filter's 8 sectors, and
[Aras Pranckevicius's post](https://aras-p.info/blog/2026/10/05/Unroll-a-loop-make-shader-10x-faster/)
measured 220 ms before that commit and 20.4 ms after it on an M4 Max, at
size 8 on a 2048x1536 image. The measurements here are from an M5 Max with
macOS 27.2.1.

## Answer

The hint gives most of the gain but not all of it. At commit 34c1fdf, the
rolled shader takes 126.2 ms, the hinted one 13.3 ms (9.5x faster), and the
manually unrolled one 11.7 ms (10.8x faster). In two runs of both commits,
the hinted kernel took 9 to 14% longer than the manual one. The two compile to
different native code (5870 and 5544 bytes).

- Hinting only the innermost sector loop gives native code identical to
  hinting all four loops, because the compiler unrolls the other three by
  itself.
- Without a hint, the compiler leaves the innermost sector loop rolled. The
  rolled kernel's native code is identical to that of a kernel with
  `unroll(disable)` on that loop.
- `unroll(enable)` gives native code identical to no hint.
- Unrolling accounts for nearly all of the commit's speedup. At the parent
  commit 4631ff0ee2fc, unrolling alone makes the shader 9.5x faster
  (hinted) or 10.3x faster (manual). The commit's other changes (half as
  many weight accumulators, a polynomial in place of `exp()`, and a simpler
  first row) make it 4 to 9% faster.
- The rolled shader is slow on the M5 Max too. The parent's rolled shader
  takes 132.2 ms and the commit's manual one 11.7 ms, 11.3x faster. The post
  saw 10.8x.

## Results

Median GPU time of 50 dispatches, with half precision textures (RGBA16F,
which Blender uses when compositing interactively). The speedup is against
the same commit's rolled kernel. `bytes` and `hash` describe the native code,
and the hash is the first 8 hex digits of its SHA-1.

| Variant         | Loops (four at 34c1fdf, three at 4631ff0)                       |
| --------------- | --------------------------------------------------------------- |
| `rolled`        | no hint                                                         |
| `hinted`        | `unroll(full)` on every loop                                    |
| `hinted-inner`  | `unroll(full)` on the sector loop inside the pixel loops only   |
| `manual`        | expanded in source, as Blender's preprocessor does              |
| `enable`        | `unroll(enable)` on every loop                                  |
| `disable`       | `unroll(disable)` on every loop                                 |
| `disable-inner` | `unroll(disable)` on the sector loop inside the pixel loops only |
| `disable-outer` | `unroll(disable)` on every loop except that one                 |

The last three are diagnostics for whether the compiler unrolls a loop by
itself (see [Native code](#native-code)).

Commit 34c1fdf851cf, which unrolls the loops in Blender:

| Variant         | bytes | hash       | median ms |  p10  |  p90  | speedup |
| --------------- | ----: | ---------- | --------: | ----: | ----: | ------: |
| `rolled`        |  7258 | `ae5f95ac` |     126.2 | 125.7 | 126.9 |    1.0x |
| `hinted`        |  5870 | `ede5873b` |      13.3 |  13.3 |  13.5 |    9.5x |
| `hinted-inner`  |  5870 | `ede5873b` |      13.5 |  13.3 |  13.7 |    9.4x |
| `manual`        |  5544 | `53f268d2` |      11.7 |  11.5 |  12.0 |   10.8x |
| `enable`        |  7258 | `ae5f95ac` |     126.3 | 125.7 | 126.7 |    1.0x |
| `disable`       |  6956 | `87f382b1` |     123.7 | 123.2 | 124.8 |    1.0x |
| `disable-inner` |  7258 | `ae5f95ac` |     126.0 | 125.8 | 127.0 |    1.0x |
| `disable-outer` |  6956 | `87f382b1` |     123.8 | 123.3 | 124.2 |    1.0x |

Parent commit 4631ff0ee2fc, the "before" shader in the post:

| Variant         | bytes | hash       | median ms |  p10  |  p90  | speedup |
| --------------- | ----: | ---------- | --------: | ----: | ----: | ------: |
| `rolled`        |  7382 | `3a0d92cb` |     132.2 | 131.6 | 132.9 |    1.0x |
| `hinted`        |  6068 | `dc9c6c80` |      13.9 |  13.8 |  14.3 |    9.5x |
| `hinted-inner`  |  6068 | `dc9c6c80` |      14.1 |  13.8 |  14.5 |    9.4x |
| `manual`        |  5742 | `9beb5871` |      12.8 |  12.4 |  13.0 |   10.3x |
| `disable`       |  6952 | `38247e94` |     133.1 | 132.3 | 134.5 |    1.0x |
| `disable-inner` |  7382 | `3a0d92cb` |     132.1 | 131.5 | 132.8 |    1.0x |
| `disable-outer` |  6952 | `38247e94` |     132.5 | 131.8 | 133.0 |    1.0x |

An earlier run of both manifests gave the same hashes and medians within 3%.
Its `manual` medians were 11.9 ms at 34c1fdf and 12.4 ms at 4631ff0. The two
commits ran in separate harness runs, so a comparison across the tables can
be off by that much.

With full precision textures (RGBA32F, which Blender uses for final renders),
the native code is the same, since sampling doesn't depend on the texture's
format. The times are within 6% of those above. At 34c1fdf, `rolled` took
126.7 ms, `hinted` 13.5 ms, and `manual` 11.7 ms. At 4631ff0 they took 137.8,
14.6, and 13.3 ms, in a run whose wider p10 to p90 spread suggests other load
on the GPU.

Compile times were 17 to 29 ms for each stage in every variant. Other compiles
were running at the same time, so these are rough.

## Native code

Native code size and hash don't vary with GPU load, so they show reliably
what the compiler did without a hint.

- `rolled` and `disable-inner` have the same hash at both commits. Disabling
  unrolling of the innermost sector loop changes nothing, so the compiler
  leaves that loop rolled.
- `rolled` and `disable-outer` differ, so the compiler unrolls some of the
  other loops by itself. These are the loops that initialize the arrays (two
  at 34c1fdf, one at 4631ff0) and the loop that combines the sectors at the
  end. One-off variants with `unroll(disable)` on just one of them each
  changed the native code, so the compiler unrolls all of them.
- `hinted` and `hinted-inner` have the same hash. Once the inner loop is
  hinted, hints on the other loops change nothing.
- `rolled` and `enable` have the same hash.

The synthetic kernel in `probe/` has an 8 iteration accumulate loop, which
the compiler fully unrolls by itself. This shader's sector loop also runs 8
iterations, but it has a larger body, and the compiler leaves it rolled.

### Why hinted is slower than manual

The compiler optimizes the arithmetic before it unrolls a hinted loop. The
source computes `upper_color_squared` once per pixel and multiplies it by each
sector's weight. While the loop is still rolled, the fast math optimizer
rewrites `(color * color) * weight` as `(weight * color) * color`, to reuse the
`weight * color` that the loop also needs. That saves the one multiply that
computes the square, but it costs an instruction in every iteration.

```metal
// as written, 2 instructions per iteration
color_sum[k] += color * weight;           // multiply-add
squared_sum[k] += color_squared * weight; // multiply-add

// as rewritten, 3 instructions per iteration
t = color * weight;                       // multiply
color_sum[k] += t;                        // add
squared_sum[k] += t * color;              // multiply-add
```

A multiply and an add can be fused into one instruction only if nothing else
needs the product, and the rewrite uses `color * weight` twice. Unrolling then
copies the extra instruction 8 times. In the manual version's AIR, each square
is still computed once, and all 8 copies use it.

The instruction counts for the M1 fit this. The hinted code has 48 fewer fused
multiply-adds than the manual code, 49 more multiplies, and 48 more adds
([experiments/older-gpus](../older-gpus/README.md#kuwahara)). That is one
multiply-add split in two for each of 8 sectors, 2 pixels (`upper_color` and
`lower_color`), and 3 color channels.

Turning off that rewrite, with `#pragma clang fp reassociate(off)` at the top
of the sector loop's body, removes nearly all of the difference. Medians of 50
dispatches at 34c1fdf, half precision:

| Variant                         | ms   |
| ------------------------------- | ---- |
| hinted                          | 13.3 |
| manual                          | 11.6 |
| hinted, no reassociation        | 12.4 |
| manual, no reassociation        | 12.3 |

Without reassociation the hinted version gets faster and the manual one slower,
so manual unrolling gains from reassociation across the copies.

Moving the unroll earlier doesn't help by itself. In the AIR for `hinted`, the
four loops are still rolled and the four arrays are still `alloca`s, while in
the AIR for `manual` the arrays are already in registers. But running
`metal-opt -passes="function(loop(loop-unroll-full),sroa)"` on the hinted AIR
unrolls the loops and promotes the arrays, and the kernel still takes 13.2 ms.
By then the arithmetic has already been rewritten.

## The port

The sources come from the GitHub mirror of Blender
(`gh api repos/blender/blender/contents/<path>?ref=<commit>`):
`compositor_kuwahara_anisotropic.glsl` at both commits, its includes, its
create-info (`compositor_kuwahara_infos.hh`), the node
(`node_composite_kuwahara.cc`), the passes that make the structure tensor,
the preprocessor's loop unrolling (`gpu/shader_tool/flow_control.cc`), and
the Metal backend's MSL headers and code generator.

Each commit has a template, `kuwahara-34c1fdf.template.metal` and
`kuwahara-4631ff0.template.metal`. In each, the kernel body is the GLSL
`main()` with a new signature. The `rolled` variant's body is the GLSL text
without `[[unroll]]`, which at 4631ff0 is the exact text. The parameters are
the node's defaults, except size.

| Node input   | Value | Shader value                                          |
| ------------ | ----- | ----------------------------------------------------- |
| Size         | 8     | `size` 8 (constant size, so the `CONSTANT_SIZE` shader) |
| Uniformity   | 4     | radius 4 for the structure tensor blur                |
| Sharpness    | 1     | `sharpness` 1 * 1 * 16 = 16                           |
| Eccentricity | 1     | `eccentricity` 1 / max(0.01, 1) = 1                   |

`generate.py` writes each variant from its commit's template, so the
variants can differ only in the loops marked `[[unroll]]`. For `manual`, it
does what Blender's `lower_loop_unroll` does. The loop becomes a block that
holds one copy of the body per iteration, with the loop variable replaced by
its value, so `weighted_mean_of_color_of_sectors[i]` becomes
`weighted_mean_of_color_of_sectors[0]` in the first copy. For the pragma
variants, it puts `#pragma clang loop unroll(...)` on the line before the
loop.

The port differs from the MSL that Blender would generate in these ways.

- Blender's Metal backend puts the shader source inside a generated class,
  with each resource as a member, and calls its `main()` from a generated
  entry point. Textures are wrapped in `_mtl_sampler` structs that hold a
  texture pointer. The port is a plain kernel function. Both should inline
  to the same code, but I couldn't check, because Blender isn't built here
  to run its code generator.
- The port includes only the helpers the shader uses: `square()`, `M_PI`,
  `M_SQRT1_2`, `texture_load()`, and `imageStore()`. `texture_load()` inlines
  Blender's Metal `textureSize()` and `texelFetch()`. Like Blender's, its
  `texelFetch()` is a `sample()` at pixel coordinates with a constexpr
  nearest, `clamp_to_zero` sampler, rather than `read()`. The harness has no
  samplers, but a constexpr sampler is declared in the shader, so none is
  needed. `imageStore()` keeps Blender's bounds check.
- The push constants are a struct in Blender's member order (`size`,
  `eccentricity`, `sharpness`), read through references as Blender does. The
  port binds it as `constant PushConstantBlock &` at buffer 0, where Blender
  binds a pointer at its push constant slot. Their values are read at run
  time, as in Blender, so the compiler can't specialize on them. Texture
  indices differ from Blender's too.
- The harness compiles the port with MSL 2.2 and fast math, the options
  that Blender's `get_compile_options()` sets. Blender also sets
  `preserveInvariance`, which the harness can't set.
  That option affects only vertex shader positions. Compiling with the
  harness's default language version gave identical native code.
- The harness makes input textures with only the `shaderRead` usage flag,
  where Blender makes compositor results with `GPU_TEXTURE_USAGE_GENERAL`.
  Usage flags can change whether the GPU compresses a texture, and so the
  memory traffic. I didn't test this.
- The `manual` variants omit the `#line` directives that Blender's
  preprocessor adds, and drop comments from the copies of the loop body.
  Neither affects the compiled code.
- Commit 4631ff0 has no `[[unroll]]`. Its template adds one to each of its
  three sector loops, so its `hinted` and `manual` variants show what
  unrolling would have done before the commit's other changes. Its loops are
  bounded by `number_of_sectors`, which `generate.py` replaces with 8 when
  expanding, since Blender's preprocessor accepts only a literal bound. That
  is why 34c1fdf writes `8 /* number_of_sectors */`.

The dispatch matches Blender's, with 128x96 threadgroups of 16x16 threads
(`LOCAL_GROUP_SIZE` in the create-info), which cover the image exactly.

## Inputs

`make_inputs.py` writes the image and its structure tensor to `inputs/`, in
half and full precision. Git ignores the directory.

The image is 2048x1536 RGBA in linear [0, 1], with a smooth color gradient,
a Siemens star (hard edges at every angle), smooth concentric rings, a
region of stripes whose direction changes across it, and flat shapes with
hard edges. Shapes are antialiased by drawing at twice the size and
averaging down, and the whole image gets Gaussian noise with a standard
deviation of 0.01. `out/image.png` shows it. Varied structure matters
because the ellipse's shape follows the local anisotropy, and its bounding
box sets how many pixel loop iterations a pixel runs. Here that is 198 per
pixel on average (148 to 544). About 100 of those pass the disk test and run
the sector loop.

The structure tensor comes from numpy ports of the two passes that Blender's
GPU compositor runs before this shader.

- `compositor_kuwahara_anisotropic_compute_structure_tensor.glsl`, which
  takes weighted differences of the 3x3 neighborhood and stores
  `float4(dxdx, dxdy, dxdy, dydy)`.
- `symmetric_separable_blur()` with a Gaussian of radius 4 (the Uniformity
  input), as two passes of `compositor_symmetric_separable_blur.glsl`. The
  weights come from `SymmetricSeparableBlurWeights` and
  `filter_kernel_value()`.

Each pass loads clamped to the edge, computes in float32, and rounds its
result to the texture format, as Blender's textures store it. Results may
differ from Blender's GPU passes in the last bit, since numpy doesn't fuse
multiply-adds.

## Checking the outputs

Every variant of a commit matched that commit's `rolled` output within an
absolute tolerance of 2^-10. The output values lie between 0.09 and 1, and
2^-10 is the spacing of half precision values just above 1.0, the coarsest
in that range. At half precision, every variant differs from `rolled` by at
most 0.000488 (one step of half precision between 0.5 and 1), in 2 to 6% of
channels. At full precision the largest difference is 7.1e-5. The
differences are probably from fast math, which lets the compiler fuse and
reorder float operations differently in each variant's code. For scale, the
commit's changes, mainly the polynomial in place of `exp()`, change the
`rolled` output by up to 0.0012.

`reference.py` checks the port itself against a float64 numpy port of the
shader on three 128x128 crops (diagonal stripes, the star's center, and
shape edges). For `rolled`, `hinted`, and `manual` at both commits, the GPU
output is within 0.00057 of the numpy result, and no channel differs by more
than 2^-10. As a control, transposing the ellipse matrix in the numpy port
gives differences up to 0.77, so the check would catch a matrix built in
the wrong order.

The output looks like a Kuwahara filter. Noise in flat areas is gone, edges
stay sharp, corners of shapes round off a little, the stripes keep their
direction, and the star's center, finer than the filter, merges into a
blob.

## Rerunning

```sh
cd experiments/kuwahara
python3 -I make_inputs.py   # inputs/ (144 MB) and out/image.png
python3 -I generate.py      # the variants and manifests
../../harness/build/harness --output-dir out/34c1fdf-half kuwahara-34c1fdf-half.json
../../harness/build/harness --output-dir out/4631ff0-half kuwahara-4631ff0-half.json
python3 -I reference.py rolled hinted manual
python3 -I reference.py --parent rolled hinted manual
```

The `-full.json` manifests use the full precision inputs. Each harness run
writes `<manifest>.results.json` next to the manifest, and with
`--output-dir` saves 24 MB (half) or 48 MB (full) per variant in `out/`. The
harness takes the GPU lock itself. Each manifest takes about 40 seconds.

## Files

The generated kernels are in `34c1fdf/` and `4631ff0/`, one `.metal` file
per variant, with entry point `kuwahara_anisotropic`. Compile them as MSL
2.2 to match Blender, although the language version didn't change the native
code here. Their native code is in `out/code/`, which git ignores.

These files derive from Blender's GPL-2.0-or-later source and keep its
license header: both templates, every `.metal` file in `34c1fdf/` and
`4631ff0/`, `make_inputs.py`, and `reference.py`. `generate.py` reproduces
the output of Blender's loop unrolling from reading its source, but copies
no code from it, so it has no Blender header.

## Limits

- One GPU (M5 Max), one image, and one filter size. A separate experiment
  compiles these kernels for older Apple GPUs and compares native code,
  without timings.
- The port is written by hand rather than generated by Blender.
  [The port](#the-port) lists the differences.
- The post's times are from an M4 Max, so only its ratio compares with
  these.
- The post doesn't say whether it measured with half or full precision
  textures. Both give the same native code here.
