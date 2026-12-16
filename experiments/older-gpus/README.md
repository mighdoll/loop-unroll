# Unroll hints on older Apple GPUs

This experiment checks whether the Metal compiler obeys `#pragma clang loop
unroll(full)` when it compiles for the M1 to M4 GPUs as well as for this M5
Max. It compares compiled code only, because there's no older hardware here.
It covers the loop guard kernel of `harness/examples/guard` and the Kuwahara
kernels of `experiments/kuwahara`.

## Answer

Yes. With the Xcode 27.3 Metal toolchain, the compiler for every GPU
architecture from M1 to M5 unrolls a hinted loop on both kernels. How close
the result comes to manual unrolling depends on the kernel and the GPU.

For the guard kernel, at 11 to 32 iterations, the hinted code is unrolled
like the manual version. The compiler unrolls the loop by itself up to 10
iterations on every architecture, so the hint makes no difference there.

- M1 and M2 code is byte-identical, and the disassembly shows the unrolling
  directly. The hinted code keeps only the outer `steps` loop, and up to 24
  iterations it has the same instruction counts as the manual version.
- For M3, M4, and M5 there is no disassembler, so their result is an
  inference from code size. From 11 to 32 iterations, the hinted code is 0.95
  to 1.04 times the size of the manual code. Both grow by about the same
  number of bytes per iteration, while the rolled code doesn't grow at all.
- The hint has no effect on naga's loop form on any architecture, because the
  code is byte-identical with and without it. Tint's form behaves like a plain
  `for` loop, and its hinted code is identical to the plain loop's hinted code.

For the Kuwahara kernels, at both commits, every architecture and back end
gives the same answers.

- Without a hint, the compiler leaves the innermost sector loop rolled. The
  `rolled` code is identical to the `disable-inner` code everywhere, and the
  `enable` code is identical to `rolled`.
- The hint unrolls that loop. On M1 and M2, the disassembly shows that the
  hinted code has no sector loop, that its integer compare/select chains are
  gone (244 `icmpsel` in `rolled`, 31 in `hinted` and in `manual`), and that
  it has no stack loads or stores. It has 52 more instructions than
  `manual`, mostly from multiply-adds. `hinted` has 48 fewer fused
  multiply-adds than `manual`, and 97 more separate multiplies and adds.
- The hinted code is 1.04 to 1.06 times the size of the manual code on M1, M2,
  and M5, and 1.14 to 1.19 times on M3 and M4. When the sector loop is made
  longer, the hinted code grows on every architecture, and code with a rolled
  loop doesn't. So the hint unrolls the loop on M3 to M5 too, by inference,
  since there is no disassembler for them. On M3 and M4 the hinted code grows
  about twice as fast as the manual code. This
  suggests that on M3 and M4 the hinted kernel trails manual by more than the
  9 to 14% measured on this M5 Max, but there are no timings to show it.
- `experiments/kuwahara/README.md` reports that in the offline compiler's
  AIR, `hinted` still has its sector loops rolled and its four arrays as
  `alloca`s, while `manual` has no `alloca`s. That holds, and it holds as well
  for the AIR that Metal compiles at run time. `manual` has only the two pixel
  loops left.

The toolchain contains a separate back end for each of macOS 13 to 14, 15,
26, and 27, chosen by deployment target. All four give the same answers for
both kernels.

For M4 (`applegpu_g16g` and `applegpu_g16s`), this compiler unrolls the guard
kernel's 8 iteration loop by itself, with or without the hint. The rolled and
hinted code are identical, at 1052 bytes (hash `b9e50a26`) with the default
back end and 1050 bytes (`4a520cba`) with the macOS 15 back end.
[Aras Pranckevicius's post](https://aras-p.info/blog/2026/10/05/Unroll-a-loop-make-shader-10x-faster/)
found an 8 iteration loop that wasn't unrolled on an M4 Max with macOS
15.7.3. That is the Kuwahara sector loop, and this compiler leaves it rolled
on M4 too, with the default and the macOS 15 back ends. The loop's body is
much larger than the guard kernel's, so the compiler's own limit evidently
depends on the size of the body.

The back end acts on the hint, not the front end. The AIR (Metal's
intermediate code) still has every loop rolled, with `llvm.loop.unroll.full`
on the hinted ones. So the result on a Mac depends on the back end its macOS
version includes, and an OS update could change it.

## GPU architectures

`metal-config --native-archs` lists the architectures that `metal-tt`
accepts. These are the Mac ones from M1 to M5.

| Architecture | Chips | Confidence |
| ------------ | ----- | ---------- |
| `g13g` | M1 | verified |
| `g13s`, `g13d` | M1 Pro, M1 Max, M1 Ultra | generation verified. Which chip compiles as which is a guess (`d` for Ultra). |
| `g14g` | M2 | verified |
| `g14s`, `g14d` | M2 Pro, M2 Max, M2 Ultra | as for M1 |
| `g15g` | M3 | strong |
| `g15s`, `g15d` | M3 Pro, M3 Max, M3 Ultra | as for M1 |
| `g16g` | M4 | strong |
| `g16s` | M4 Pro, M4 Max | strong |
| `g17g` | M5 | strong |
| `g17s` | M5 Max, and probably M5 Pro | M5 Max verified, on this machine |
| `g17d` | unknown, first supported in macOS 27 | guess |

The mappings come from the GPU drivers in `/System/Library/Extensions` and
the [Asahi Linux SoC table](https://asahilinux.org/docs/hw/soc/soc-codenames/),
which gives the chip for each SoC identifier.

1. A kernel extension matches GPUs by SoC identifier (`IONameMatch`), and its
   `MetalPluginName` names the user-space driver bundle that Metal loads. For
   example, `AGXG16X.kext` matches `gpu,t6040` and `gpu,t6041`, which Asahi
   lists as the M4 Pro and the M4 Max.
2. Each driver bundle ships prebuilt libraries whose names end in compiler
   architectures. `AGXMetalG16X.bundle` has `ds.binary.metallib.g16s-b0`, and
   `AGXMetalG16G_B0.bundle` has `ds.binary.metallib.g16g-b0`.
3. Asahi's platform names use the same generation numbers as the drivers.
   H13G is the M1, H14G the M2, H15G the M3, H16G the M4, and H17G the M5.

The M1 and M2 extensions match only the M1 (T8103) and the M2 (T8112),
apart from IDs that every extension lists, so those two are verified. The
M3, M4, and M5 extensions each list the base chips of other generations too
(`AGXG15G.kext` and `AGXG16G.kext` both list T8122 and T8132), so for those
the generation comes from the names and from the macOS versions below.

The Pro, Max, and Ultra chips of a generation share one bundle, which holds
two architectures (`s` and `d`). The M4 bundle `AGXMetalG16X` holds only
`g16s`, so the M4 Pro and the M4 Max both compile as `g16s`. A chip's
hardware variant letter isn't its compiler architecture. The driver code in
the shared library cache has classes `AGXG16SDevice` and `AGXG16CDevice`, and
Asahi lists the M4 Max as H16C. This machine (T6050) shows the same thing.
Its GPU reports `gpu_var` = `C` in `ioreg`, and `metal-arch` reports
`applegpu_g17s`.

Two other facts agree with this mapping.

- `metal-config --native-archs --gpu-family=appleN` puts `g13` first in
  Apple7 (M1), `g14` first in Apple8 (M2), and `g15g` first in Apple9 (M3).
- `metal-config --native-archs-supported=macos 15.0` is the first list with
  `g16g` and `g16s`, and the M4 shipped with macOS 15. For a macOS 14 target,
  `metal-tt` refuses `g16g` ("Architectures not supported for deployment
  target"). Likewise `g17g` and `g17s` first appear for macOS 26, which the
  M5 shipped with.

## Results

### Guard kernel

`results/guard.txt` has the full output, including hashes, for N = 8 to 12,
16, 24, and 32 on all four back ends. The tables below show native code size
in bytes with the default (macOS 27) back end. "(same)" means the code is
byte-identical to the column on its left, so the hint changed nothing. The
architectures in each row produce identical code for every kernel, here and
for Kuwahara. `g17d`, which is left out, differs from `g17s` by a few bytes.

| GPUs | N | rolled | hinted | manual | naga | naga hinted |
| --- | --: | --: | --: | --: | --: | --: |
| M1, M2 (`g13*`, `g14*`) | 8 | 1666 | 1666 (same) | 1680 | 2736 | 2736 (same) |
|  | 10 | 2072 | 2072 (same) | 2100 | 1232 | 1232 (same) |
|  | 11 | 1468 | 2276 | 2316 | 1268 | 1268 (same) |
|  | 12 | 1830 | 2482 | 2524 | 1300 | 1300 (same) |
|  | 16 | 2104 | 3304 | 3356 | 1410 | 1410 (same) |
|  | 24 | 1462 | 4950 | 4978 | 1040 | 1040 (same) |
|  | 32 | 1366 | 9200 | 9252 | 1020 | 1020 (same) |
| M3 (`g15g`) | 8 | 1076 | 1076 (same) | 1080 | 2870 | 2870 (same) |
|  | 10 | 1288 | 1288 (same) | 1302 | 1320 | 1320 (same) |
|  | 11 | 1872 | 1444 | 1448 | 1374 | 1374 (same) |
|  | 12 | 2210 | 1618 | 1644 | 1402 | 1402 (same) |
|  | 16 | 2688 | 2396 | 2456 | 1536 | 1536 (same) |
|  | 24 | 1288 | 5342 | 5568 | 998 | 998 (same) |
|  | 32 | 1156 | 8616 | 8860 | 974 | 974 (same) |
| M3 Pro/Max, M4 (`g15s`, `g15d`, `g16g`, `g16s`) | 8 | 1052 | 1052 (same) | 1056 | 2846 | 2846 (same) |
|  | 10 | 1264 | 1264 (same) | 1278 | 1272 | 1272 (same) |
|  | 11 | 1784 | 1420 | 1424 | 1326 | 1326 (same) |
|  | 12 | 2106 | 1594 | 1620 | 1354 | 1354 (same) |
|  | 16 | 2584 | 2372 | 2432 | 1488 | 1488 (same) |
|  | 24 | 1184 | 4790 | 4896 | 934 | 934 (same) |
|  | 32 | 1052 | 7616 | 7460 | 910 | 910 (same) |
| M5 (`g17g`, `g17s`) | 8 | 1050 | 1050 (same) | 1048 | 2864 | 2864 (same) |
|  | 10 | 1274 | 1274 (same) | 1270 | 1312 | 1312 (same) |
|  | 11 | 1774 | 1428 | 1394 | 1344 | 1344 (same) |
|  | 12 | 2164 | 1670 | 1656 | 1372 | 1372 (same) |
|  | 16 | 2544 | 2364 | 2414 | 1514 | 1514 (same) |
|  | 24 | 1222 | 3758 | 3628 | 946 | 946 (same) |
|  | 32 | 1066 | 6208 | 6480 | 914 | 914 (same) |

The variants are those of `harness/examples/guard`. Rolled is
`rolled:rolled:none`, hinted is `full:full:none` (all three loops hinted),
manual is `manual:manual:none`, and naga is `rolled:rolled:naga` and
`full:full:naga`. Hinting only the accumulate loop (`full:rolled:none`) gives
the same code as hinting all three up to N = 16. At 24 and 32 it leaves the
other two loops rolled, as on this M5.

Fitted over N = 8 to 32, the code grows by these numbers of bytes per
iteration. Code with a loop left in it doesn't grow with N.

| GPUs | rolled | hinted | manual | naga |
| --- | --: | --: | --: | --: |
| M1, M2 | -19 | 292 | 293 | -32 |
| M3 | -9 | 316 | 327 | -39 |
| M3 Pro/Max, M4 | -12 | 274 | 270 | -41 |
| M5 | -11 | 209 | 216 | -41 |

The G13 disassembly counts are below, as backward branches / compare and
select / float / stack loads and stores / all instructions. The outer `steps`
loop accounts for one backward branch, so a count of 1 means every inner loop
is unrolled.

| N | rolled | hinted | manual | naga |
| --: | --- | --- | --- | --- |
| 8 | 1 / 8 / 119 / 0 / 225 | 1 / 8 / 119 / 0 / 225 | 1 / 8 / 119 / 0 / 225 | 4 / 216 / 15 / 0 / 300 |
| 9 | 1 / 9 / 134 / 0 / 251 | 1 / 9 / 134 / 0 / 251 | 1 / 9 / 134 / 0 / 251 | 4 / 45 / 15 / 7 / 161 |
| 10 | 1 / 10 / 149 / 0 / 277 | 1 / 10 / 149 / 0 / 277 | 1 / 10 / 149 / 0 / 277 | 4 / 49 / 15 / 7 / 165 |
| 11 | 2 / 36 / 65 / 27 / 200 | 1 / 11 / 164 / 0 / 303 | 1 / 11 / 164 / 0 / 303 | 4 / 53 / 15 / 7 / 169 |
| 12 | 2 / 43 / 80 / 33 / 248 | 1 / 12 / 179 / 0 / 329 | 1 / 12 / 179 / 0 / 329 | 4 / 57 / 15 / 7 / 173 |
| 16 | 2 / 55 / 100 / 41 / 284 | 1 / 16 / 239 / 0 / 433 | 1 / 16 / 239 / 0 / 433 | 4 / 74 / 15 / 7 / 187 |
| 24 | 4 / 24 / 40 / 21 / 192 | 1 / 24 / 359 / 0 / 641 | 1 / 24 / 359 / 0 / 641 | 4 / 15 / 15 / 11 / 142 |
| 32 | 4 / 24 / 40 / 21 / 180 | 1 / 32 / 479 / 291 / 1283 | 1 / 32 / 479 / 297 / 1295 | 4 / 16 / 15 / 11 / 140 |

- At 11 to 16 iterations, the compiler unrolls the clear and sum loops of the
  rolled kernel, but the accumulate loop stays rolled. Its arrays then live in
  stack memory, and the stack loads and stores are inside the loop.
- At 32 iterations, the hinted and manual code both use the stack, presumably
  because 32 `float4` and 32 `float` values don't fit in registers.
- In naga's form, every loop stays rolled at every N, including 8.

The other back ends differ from the default one only by a few bytes. G13 code
is byte-identical across all four back ends, for every guard kernel. For M4
with the macOS 15 back end, the hinted code is 1660, 2400, 4820, and 7410
bytes at 12, 16, 24, and 32 iterations, against 1664, 2440, 5080, and 7486
for manual.

### Kuwahara

`results/kuwahara.txt` has the full output for the variants of both
commits, compiled from the `-half` manifests as MSL 2.2 with fast math. Their
native code doesn't depend on the texture format. Sizes in bytes with the
default back end:

| GPUs | commit | rolled | hinted | manual | hinted / manual | rolled = disable-inner |
| --- | --- | --: | --: | --: | --: | --- |
| M1, M2 | 34c1fdf | 6244 | 5138 | 4912 | 1.05 | yes |
|  | 4631ff0 | 6408 | 5272 | 5050 | 1.04 | yes |
| M3 | 34c1fdf | 7388 | 7110 | 5968 | 1.19 | yes |
|  | 4631ff0 | 7516 | 7308 | 6260 | 1.17 | yes |
| M3 Pro/Max, M4 | 34c1fdf | 7212 | 6710 | 5720 | 1.17 | yes |
|  | 4631ff0 | 7316 | 6852 | 5988 | 1.14 | yes |
| M5 | 34c1fdf | 7258 | 5870 | 5544 | 1.06 | yes |
|  | 4631ff0 | 7382 | 6068 | 5742 | 1.06 | yes |

On every architecture and back end, `hinted` and `hinted-inner` have
identical code, `enable` has the same code as `rolled`, and `disable` the
same as `disable-outer`. For M4 with the macOS 15 back end, `rolled`,
`hinted`, and `manual` are 7280, 6578, and 5702 bytes at 34c1fdf. The macOS 14
back end changes even the G13 code here by about 1% (`rolled` is 6174 bytes
at 34c1fdf), with the same results. For M5 (`g17s`), the code of all 15
variants is byte-identical to that in `experiments/kuwahara/out/code`, such
as `rolled` 7258 `ae5f95ac`, `hinted` 5870 `ede5873b`, and `manual` 5544
`53f268d2` at 34c1fdf.

G13 counts with the default back end, as backward branches / `icmpsel` /
`fcmpsel` / `fmadd32` / `fmul32` / `fadd32` / stack loads and stores / all
instructions:

| Variant | 34c1fdf | 4631ff0 |
| --- | --- | --- |
| `rolled` | 3 / 244 / 24 / 85 / 151 / 52 / 8 / 855 | 3 / 248 / 24 / 80 / 152 / 53 / 12 / 873 |
| `disable` | 6 / 407 / 17 / 33 / 70 / 32 / 8 / 738 | 5 / 411 / 17 / 28 / 71 / 33 / 10 / 742 |
| `hinted` | 2 / 31 / 24 / 141 / 207 / 101 / 0 / 781 | 2 / 33 / 24 / 136 / 208 / 105 / 0 / 802 |
| `manual` | 2 / 31 / 20 / 189 / 158 / 53 / 0 / 729 | 2 / 33 / 20 / 184 / 159 / 57 / 0 / 749 |

- The two pixel loops account for two backward branches. `rolled` has a
  third, the sector loop, and `disable` keeps every sector loop.
- `hinted` and `manual` differ mainly in float instructions. At both commits,
  `hinted` has 48 fewer `fmadd32`, 49 more `fmul32`, 48 more `fadd32`, and 4
  more `fcmpsel`. No other instruction's count differs by more than 2.

`sectors.py` writes copies of the 34c1fdf `hinted-inner` kernel whose sector
loop runs K = 2, 4, 6, or 8 iterations, with the loop hinted, with
`unroll(disable)`, and expanded by hand into K blocks. Its expanded form
expands only the sector loop, so at K = 8 it isn't the same as `manual`.
`results/kuwahara-sectors.txt` has the output. Sizes in bytes at K = 4 and 8
with the default back end, and the growth per added iteration between them:

| GPUs | hinted | disabled | expanded |
| --- | --: | --: | --: |
| M1, M2 | 4508, 5138 (158) | 6236, 6244 (2) | 4442, 4940 (125) |
| M3 | 5464, 7110 (412) | 7362, 7388 (7) | 5280, 6070 (198) |
| M3 Pro/Max, M4 | 5296, 6710 (354) | 7194, 7212 (5) | 5144, 5822 (170) |
| M5 | 5312, 5870 (140) | 7250, 7258 (2) | 5246, 5720 (119) |

On G13 the hinted copies have 2 backward branches and 31 `icmpsel` at every
K, as the expanded ones do, so code that grows with K here is unrolled code.
The macOS 15 back end gives the same picture. At K = 2 the disabled loop's
code is much smaller (3878 bytes on G13), so K = 2 is left out of the growth.

## Method

`crosscompile.py` takes harness manifests or `.metal` files, and does this for
each kernel and deployment target.

1. Compiles the MSL to AIR with `metal -c -fno-discard-value-names`, links
   it with `metallib`, and prints the AIR as text with `metal-opt -S`. It
   counts the entry function's loops (distinct `!llvm.loop` nodes on
   branches) and the unroll hints on them. A manifest's `languageVersion`
   and `mathMode` become `-std` and `-fmetal-math-mode`.
2. Runs `metal-tt` once per architecture, with a pipeline script that names
   the entry point, and reads the native code from its output. The code is the
   `__text` section of a Mach-O nested in the `__compute` section, as the
   harness reads it from a binary archive.
3. With `--applegpu`, disassembles each distinct G13 code with
   [dougallj/applegpu](https://github.com/dougallj/applegpu) (commit
   `28dd804`) and counts instructions by mnemonic. A backward branch is a jump
   to its own address or an earlier one. Code for another architecture that
   is byte-identical to G13 code gets the same counts.
4. With `--runtime-check`, has the harness compile each kernel at run time
   (`--code-only`, so nothing runs on the GPU), once from MSL and once from
   the offline `.metallib`. It compares both with `metal-tt`'s code for this
   machine's architecture.

The runtime check matched for all 64 guard kernels, all 15 Kuwahara kernels,
and the 12 kernels from `sectors.py`. For `applegpu_g17s` and the default
target, `metal-tt` gives exactly the code that Metal compiles at run time
from MSL, and the offline `.metallib` gives the same code as runtime
compilation.

That needs `-fno-discard-value-names`. Metal's runtime compiler keeps LLVM
value names in the AIR, and `metal` drops them by default. The back end's
code can depend on the names. Without the flag, every guard kernel still
matched, but 13 of the 15 Kuwahara kernels got different code of the same
size. For example, 34c1fdf `rolled` was `26f9da52` offline and `ae5f95ac` at
run time. Language version, fast math, and optimization level didn't explain
it. To find this, I compiled the MSL at run time into a binary archive, whose
`__metallib` section holds the AIR that Metal compiled. With names kept, the
offline AIR differs from that AIR in one spot in `rolled` and `hinted`,
where the offline front end divides by computing a reciprocal and
multiplying. The native code is identical anyway.

`guard/generate.py` writes the kernels for N = 9, 10, 11, 12, and 24. Its
templates are copied from `harness/examples/guard/Generate.swift`, and for 8,
16, and 32 it reproduces those kernels and manifests byte for byte.

### Back ends

`applegpu-nt -i` (in the toolchain's `usr/metal/current/bin`) lists one
back end library per macOS range. `metal-tt` picks one by deployment target.

| Deployment target | Library | Version string |
| ----------------- | ------- | -------------- |
| macOS 13 to 14 | `libapplegpu23-nt.dylib` | LLVM version 32023.218 |
| macOS 15 | `libapplegpu24-nt.dylib` | LLVM version 32023.635 |
| macOS 26 | `libapplegpu25-nt.dylib` | LLVM version 32023.886.2 |
| macOS 27 and later | `libapplegpu-nt.dylib` | Apple LLVM version 32023.928.1 |

`--macos 15.0` builds the AIR for macOS 15 (AIR 2.7) and translates it with
the macOS 15 library. Without `--macos`, the front end targets this Mac's
macOS (27.2) and `metal-tt` the SDK's (27.3). Both use the macOS 27 library,
which is the one that matched the runtime.

### Compiler stage

The front end leaves every loop rolled. The AIR of each rolled or hinted guard
kernel has four loops (three inner loops and the outer `steps` loop), even at
8 iterations, where the native code has none of the inner ones. The hinted
loops carry `llvm.loop.unroll.full`. This holds for AIR built for each of the
four deployment targets.

The Kuwahara AIR is the same story. At 34c1fdf, `rolled` and `hinted` both
have six loops (four sector loops and two pixel loops) and four `alloca`
arrays, and their kernel functions differ only in the hint metadata.
`manual` has two loops and no `alloca`, because the front end has already
promoted its arrays to registers. The AIR from the runtime archive has the
same loops and `alloca`s. So in `hinted` the back end both unrolls the loops
and promotes the arrays, while in `manual` the front end promoted them
first.

The back end runs generic AIR passes before the GPU-specific compiler. Those
passes keep the loops and the hint too, for G13 and for G16:

```sh
nt="$(dirname "$(xcrun -f metal-tt)")/../metal/current/bin/applegpu-nt"
cd out/macos-default/guard-32-full-full-none
"$nt" -arch applegpu_g16g -platform_version macos 27.3 27.3 k.metallib \
  -N k.mtlp-json -o /dev/null -mllvm -print-after-all 2>&1 | tail -n 200
```

The last dump, after "Vertex Fetching", still has four `!llvm.loop`
branches and the `llvm.loop.unroll.full` node. The GPU-specific stage that
follows doesn't print its IR, and LLVM's `-pass-remarks` options print
nothing. So the unrolling happens in that last stage, which is part of the
GPU driver on a Mac.

## Rerunning

`crosscompile.py` needs Python 3.9 or later and the Metal Toolchain.
`--runtime-check` also needs the harness built (`harness/build.sh`), and
`--applegpu` needs a clone of applegpu, best in an empty directory of its
own.

```sh
git clone https://github.com/dougallj/applegpu.git /path/to/empty/dir/applegpu
cd experiments/older-gpus
g=../../harness/examples/guard
./crosscompile.py --macos default --macos 26.0 --macos 15.0 --macos 14.0 \
  --runtime-check --applegpu /path/to/empty/dir/applegpu \
  $g/guard-8.json guard/guard-9.json guard/guard-10.json guard/guard-11.json \
  guard/guard-12.json $g/guard-16.json guard/guard-24.json $g/guard-32.json \
  > results/guard.txt
```

This takes about 100 seconds. Build products and `out/results.json`, which
has every size, full hash, and instruction count, go to `out/`, which git
ignores. Each kernel's directory there keeps its AIR as text (`k.ll`) and the
native code for each architecture (`<arch>.bin`).

The Kuwahara results came from the experiment's manifests, and the sector
count variants from `sectors.py`:

```sh
k=../kuwahara
./crosscompile.py --out out/kuwahara \
  --macos default --macos 26.0 --macos 15.0 --macos 14.0 \
  --runtime-check --applegpu /path/to/empty/dir/applegpu \
  $k/kuwahara-34c1fdf-half.json $k/kuwahara-4631ff0-half.json \
  > results/kuwahara.txt
python3 -I sectors.py
./crosscompile.py --out out/sectors/build --macos default --macos 15.0 \
  --runtime-check --applegpu /path/to/empty/dir/applegpu \
  out/sectors/sectors.json > results/kuwahara-sectors.txt
```

To run other kernels, pass their manifest or their `.metal` files, with
`:entry` after a file that has more than one kernel, as in
`./crosscompile.py some/dir/shader.metal:main_kernel`. A `.metal` file
compiles with the default language version and fast math, so use a manifest
to set `languageVersion` or `mathMode`.

For each target the script prints sizes and hashes. Its columns group the
architectures whose code is identical for every kernel given. Then come the
G13 counts and the runtime check. `--arch` limits the architectures, and
`./crosscompile.py` alone prints the options.

## Limits

- Nothing here runs on an older GPU, so there are no timings. For the guard
  kernel, hinted code that matches the manual code is evidence that it runs
  as fast, which the harness timings confirm only on this M5 Max. For
  Kuwahara on M3 and M4, the larger hinted code suggests a wider gap to
  manual than on the M5, but not how wide.
- A Mac compiles with the back end in its own macOS, which isn't the
  toolchain's library for that version. The runtime check shows that the two
  match for macOS 27.2 on this M5 Max, and nothing shows it for the others.
  The macOS 15 library reports LLVM 32023.635, and I don't know which macOS
  15 release, if any, ships that compiler. So this doesn't show what macOS
  15.7.3 does on an M4 Max. It shows what Apple's macOS 15 back end in Xcode
  27.3 does.
- A WebGPU implementation compiles MSL at run time, so it also uses the front
  end in the Mac's macOS. The front ends tested here are the Xcode 27.3 one,
  set to different targets, and this Mac's runtime one.
- Only G13 code is disassembled. `metal-objdump` names the instruction set of
  M1 and M2 code `agx2` and of M3 to M5 code `agx3`, and it can disassemble
  neither. applegpu decodes `agx2`. For M3 to M5 the evidence is code size,
  and how size grows with the iteration count.
- The `s` and `d` architectures of each generation aren't matched to
  particular Pro, Max, and Ultra chips. That doesn't affect the answer,
  because every architecture of a generation gave the same verdict.
- These are two kernels. The compiler's own unroll limit depends on the
  loop's body. It unrolls the guard kernel's loop up to 10 iterations, and it
  leaves Kuwahara's 8 iteration sector loop rolled.
