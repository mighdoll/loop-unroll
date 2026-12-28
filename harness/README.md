# Metal kernel harness

The harness compares variants of a Metal compute kernel by GPU time and by
the native code the compiler produces. A JSON manifest describes one
comparison: the variants, the buffers and textures they share, and the
dispatch. The harness compiles each variant and checks its outputs against
the first variant's. Then it times the variants, taking turns, and prints a
table. The full data goes to a JSON file.

```sh
harness/build.sh
harness/build/harness harness/examples/guard/guard-16.json
```

```
Apple M5 Max, macOS Version 27.2.1 (Build 26B131)
variant             front ms  back ms   bytes  hash      median ms      p10      p90  match  max diff
rolled:rolled:none      4.63     9.00    2544  db7d7278      6.274    6.273    6.276    ref  0
full:rolled:none        4.25     9.25    2364  5c3ffcc4      1.483    1.482    1.484    yes  0.00781
...
```

`build.sh` needs only the `swiftc` in Xcode or its command line tools, and puts
the binary in `build/`, which git ignores. The harness runs on Macs with Apple
silicon, on macOS 12 or later.

| Option             | Effect                                                         |
| ------------------ | -------------------------------------------------------------- |
| `--code-only`      | compile and report compile times, code size, and hash, without running anything on the GPU |
| `--warmup N`       | untimed rounds before timing (default 5)                       |
| `--runs N`         | timed rounds (default 50)                                      |
| `--json PATH`      | where to write the full data (default: next to the manifest, as `<manifest>.results.json`) |
| `--code-dir DIR`   | save each variant's native code as `DIR/<variant>.bin`         |
| `--output-dir DIR` | save each variant's outputs as `DIR/<variant>.<resource>.bin`  |

In file names, characters other than letters, digits, `.`, `_`, and `-`
become `-`, so `rolled:rolled:none` is saved as `rolled-rolled-none.bin`.

## Manifests

This manifest, saved in `examples/guard/`, compares two of the kernels there.
Both read `in` and `steps`, and write `out`. Paths are relative to the
manifest.

```json
{
  "threads": [262144],
  "threadgroup": [64],
  "entry": "k",
  "tolerance": { "rel": 1e-5 },
  "resources": [
    { "name": "in", "buffer": "f32", "count": 262144, "binding": 0, "random": { "seed": 1 } },
    { "name": "out", "buffer": "f32", "count": 1048576, "binding": 1, "output": true },
    { "name": "steps", "buffer": "u32", "values": [256], "binding": 2 }
  ],
  "variants": [
    { "name": "rolled", "source": "n8/rolled-rolled-none.metal" },
    { "name": "manual", "source": "n8/manual-manual-none.metal" }
  ]
}
```

| Field         | Meaning                                                                |
| ------------- | ---------------------------------------------------------------------- |
| `threads`     | grid size in threads (1 to 3 numbers), dispatched with `dispatchThreads` |
| `groups`      | grid size in threadgroups, dispatched with `dispatchThreadgroups`. Give `threads` or `groups`. |
| `threadgroup` | threads per threadgroup                                                |
| `entry`       | entry point for variants that don't give one. Without either, the library's only kernel. |
| `warmup`, `runs` | as the options of the same names, which override them               |
| `tolerance`   | `abs` and `rel`, both 0 by default. An output element matches when it equals the reference's, when both are NaN, or when `abs(value - ref) <= abs + rel * abs(ref)`. |
| `resources`   | buffers and textures that every variant binds                          |
| `variants`    | the kernels to compare. The first is the reference.                    |

### Resources

A resource is a buffer or a 2D texture. Its content comes from `random`,
`file`, or `values`, and is zero if none is given.

| Field      | Meaning                                                               |
| ---------- | --------------------------------------------------------------------- |
| `name`     | how variants and output files refer to it                             |
| `buffer`   | element type of a buffer: `f32`, `f16`, `u32`, or `i32`               |
| `count`    | number of buffer elements. Defaults to the number of `values`, or the file size. |
| `texture`  | pixel format of a texture: `rgba32Float`, `rgba16Float`, or `r32Float` |
| `width`, `height` | texture size                                                   |
| `access`   | `read` (default), `write`, or `readWrite`. Sets the texture's usage flags. |
| `binding`  | buffer or texture index                                               |
| `random`   | `seed` (default 1), `min`, and `max`. Values are uniform in [min, max), by default [0, 1) for floats and [0, 256) for integers. They come from `drand48` after `srand48(seed)`, as in the probe. |
| `file`     | raw data: little-endian elements, tightly packed. A texture's pixels go row by row from y = 0, with channels interleaved. |
| `values`   | numbers, repeated to fill `count`                                     |
| `output`   | compare with the reference, and save with `--output-dir`              |

Buffers use shared storage, as in the probe. Textures use private storage,
as a WebGPU implementation creates them, and the harness copies data in and
out with blits.

### Variants

| Field             | Meaning                                                        |
| ----------------- | -------------------------------------------------------------- |
| `name`            | label in the table and in file names                           |
| `source`          | a `.metal` file, compiled at run time, or a prebuilt `.metallib` |
| `entry`           | entry point                                                    |
| `bindings`        | index by resource name, replacing the resource's `binding`. `null` leaves the resource unbound. |
| `constants`       | small buffers that only this variant binds, written like resources with `buffer`, `values`, and `binding` |
| `threadgroup`     | replaces the top-level `threadgroup`                           |
| `mathMode`        | `fast` (Metal's default), `relaxed`, or `safe`. Needs macOS 15 or later. |
| `languageVersion` | MSL version, such as `"3.2"`                                   |
| `argumentBuffer`  | resources that the kernel takes through an argument buffer     |

Tint and naga compile the same WGSL to different entry points and binding
indices, and naga adds a struct of buffer sizes. A variant describes those
differences, as in `examples/selftest/textures.json`:

```json
{
  "name": "renamed",
  "source": "renamed.metal",
  "bindings": { "src": 3, "dst": 5, "acc": 1, "gain": 2 },
  "constants": [{ "buffer": "u32", "values": [60, 45], "binding": 4 }]
}
```

WebKit compiles a bind group to one argument buffer, a struct whose members
have `[[id(n)]]` attributes. `argumentBuffer` describes it: the buffer index
of the struct, the member id of each resource, and the member id that holds a
buffer's length in bytes. The harness fills the argument buffer with an
`MTLArgumentEncoder`, and doesn't bind those resources directly.

```json
{
  "name": "arguments",
  "source": "arguments.metal",
  "argumentBuffer": {
    "binding": 0,
    "resources": { "src": 0, "dst": 1, "acc": 2, "gain": 3 },
    "lengths": { "gain": 4 }
  }
}
```

## Results

The first line gives the GPU and the macOS version. The table below it has a
row per variant.

- `front ms` is the time to compile MSL to AIR, and `back ms` the time to
  compile AIR to native code. [Compile time](#compile-time) describes how
  they're measured.
- `bytes` and `hash` are the native code's size and the first 8 hex digits of
  its SHA-1. Unlike the times, they don't vary with GPU load. If the harness
  can't read the native code, they are 0 and `-`, and a note says why.
- `median ms`, `p10`, and `p90` summarize the GPU time of the timed
  dispatches. Percentiles interpolate linearly between samples.
- `match` says whether every output is within tolerance of the reference's,
  and `max diff` is the largest absolute difference. A mismatch shows as
  `NO`, and doesn't change the exit status.

The JSON file adds the raw samples, the full SHA-1, the relative difference
and mismatch count for each output, and the lock's wait and hold times. A
field that doesn't apply, such as `frontMs` for a `.metallib`, is left out.

## Timing

A run compiles every variant, and then does the following while holding
[the GPU lock](#the-gpu-lock).

1. Run each variant once, starting from every resource's initial content,
   and read its outputs for the comparison.
2. Run the warmup rounds and then the timed rounds. Each round dispatches
   every variant once, in manifest order, so that drift during the run
   affects all variants alike.

Each dispatch is a command buffer of its own, and its GPU time is
`gpuEndTime - gpuStartTime`. Resources aren't reset between timed
dispatches, so a kernel that updates a resource in place sees the results
of earlier dispatches, including other variants'.

## The GPU lock

Parallel timing runs would distort each other, so the harness holds an
exclusive `lockf` lock on `/tmp/gpu-timing.lock` while it uses the GPU. A run
that finds the lock taken prints `waiting for the GPU lock` and waits.
Compiling happens before the lock is taken. To hold the same lock while
another tool times something, such as a Dawn or wgpu benchmark, run it under
`lockf`:

```sh
lockf -k /tmp/gpu-timing.lock ./my-benchmark
```

`-k` keeps the file. Without it, `lockf` deletes the file when its command
ends, and deleting a lock file while others wait on it can let two runs hold
the lock at once.

## Compile time

Metal keeps a per-user cache of compiled shaders that survives between runs.
It caches both stages: MSL to AIR, keyed by source text, and AIR to native
code. With the cache on, the unchanged guard kernel at 32 iterations
compiles in about 0.5 ms per stage, so a naive compile time is mostly a
cache hit.

The harness sets `MTL_SHADER_CACHE_SIZE=0` at startup. This environment
variable is undocumented. It stops both cache lookups for the process, and a
harness run leaves the cache files unchanged. Compile times with it match
those of a kernel renamed to a name never compiled before, with the cache
on. Medians of 8 compiles, in ms, on an M5 Max with macOS 27.2.1:

| Kernel                                 | Cache off (front / back) | Cache on, renamed kernel |
| -------------------------------------- | ------------------------ | ------------------------ |
| `guard/n32/manual-manual-none.metal`   | 8.8 / 25.6               | 9.2 / 25.9               |
| `selftest/ref.metal`                   | 237 / 6.5                | 244 / 6.3                |

The first compile in a process takes about 20 ms longer for MSL and 10 ms
longer for native code, and the first with other options can take longer
again (about 400 ms more for MSL with safe math). The harness therefore
compiles a throwaway kernel with each set of options before the variants.

Some limits apply to these times.

- Each is one wall-clock sample of the Metal call, including the round trip
  to Metal's compiler service.
- Compiles run outside the GPU lock, so other runs compiling at the same time
  slow them.
- When two variants have the same MSL and options, Metal may return the
  library it already compiled. The later variant's `front ms` shows as `-`,
  with a note.
- A `.metallib` variant has no MSL stage.
- If a future macOS ignores the variable, compile times will drop to under a
  millisecond, with no error. Compare them with a renamed kernel's then.

## Native code

The harness compiles each variant into a binary archive (`MTLBinaryArchive`)
and serializes it. The native code is the `__text` section of a Mach-O
nested in the `__compute` section of the archive, as the probe's `report.py`
reads it. The timed pipeline is then loaded from that archive, so the timed
code is the hashed code. `--code-dir` saves the code for a disassembler.

## Examples

- `examples/guard/` reproduces the loop guard probe (`probe/GuardSweep.swift`)
  at 8, 16, and 32 iterations, for 8 of its variants. `Generate.swift`
  writes the kernels and manifests with the probe's own code. The code sizes
  and hashes are identical to the probe's.
- `examples/selftest/textures.json` uses rgba16Float and rgba32Float textures
  for reading, writing, and both. It also binds one variant at other indices
  with an extra constant buffer, and one through an argument buffer. It
  includes a variant with one wrong pixel, which the harness reports as a
  mismatch.
