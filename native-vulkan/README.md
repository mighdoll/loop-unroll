# loop-unroll-vulkan

This program checks whether your GPU's driver unrolls a shader loop when the
shader asks it to, and how much faster that makes the loop. It runs a few small
shaders for about a minute and writes a report to a text file. Sending us that
file, in a [new issue](https://github.com/mighdoll/loop-unroll/issues/new), helps
decide whether web browsers should pass a loop unroll hint from WGSL
shaders to the GPU driver.

The program doesn't use the network. The report holds the names and versions of
the GPU, the driver, Vulkan, and the operating system, and the measurements.
On Android it also names the phone model. It holds nothing about you.

## Running it

Close games and other programs that use the GPU first, because they slow the
measurements down.

### Windows

1. Unzip `loop-unroll-vulkan.zip`.
2. Double-click `loop-unroll-windows-x86_64.exe`. If Windows says that it
   protected your PC, click **More info** and then **Run anyway**.
3. When the window says that it's done, press Enter. Send us the file
   `loop-unroll-<your GPU>.txt` that the program wrote beside itself.

### Linux

In a terminal, in the directory with the program:

```sh
chmod +x loop-unroll-linux-x86_64
./loop-unroll-linux-x86_64
```

Send us the file `loop-unroll-<your GPU>.txt` that it writes. It needs the
Vulkan loader, which is `libvulkan1` on Debian and Ubuntu and `vulkan-loader` on
Fedora and Arch, and a Vulkan driver for the GPU. Most desktop systems have
both.

### Android

This needs a computer with `adb`, and a phone with USB debugging turned on (in
Settings, under Developer options). With the phone connected:

```sh
adb push loop-unroll-android-arm64 /data/local/tmp/
adb shell chmod +x /data/local/tmp/loop-unroll-android-arm64
adb shell "cd /data/local/tmp && ./loop-unroll-android-arm64"
adb pull /data/local/tmp/loop-unroll-<GPU>.txt
```

The last line of the program's output gives the report's name. If
`adb shell getprop ro.product.cpu.abi` prints `armeabi-v7a`, the phone runs
32-bit programs only, so use `loop-unroll-android-arm` in place of
`loop-unroll-android-arm64`. The program needs Android 9 or later, the first
version with Vulkan 1.1.

### Options

- With several GPUs, the program uses the discrete one. `--list` lists them,
  and `--device 1` picks the second.
- On a slow device, `--no-naga` saves a fifth of the time by skipping the
  shaders that Firefox would send.
- `--about` shows what the program does and its license.

## How it works

The rest of this README is for developers. The program has been run on Mesa's
lavapipe, a Vulkan driver that runs on the CPU, as a Linux arm64 build and as
the Windows build under Wine. It has compiled every shader on Mesa's RADV
driver through drm-shim. The arm64 Android build has run on two real GPUs, in a
[Pixel 8](#on-a-pixel-8) and, in earlier versions, in a
[Pixel 6a](#on-a-pixel-6a).

### What it measures

The kernels are those of the [test page](../web/README.md): `array-8`,
`array-16`, `array-32`, `filter-8`, `kuwahara`, and `noise-8`. A seventh,
`array-64`, is array-32 with 64 iterations, which some drivers unroll only with
a hint ([experiments/spirv](../experiments/spirv/README.md#longer-loops) has
their limits). Each kernel comes in four variants:

- `loop`, the counted loops as written
- `Unroll`, the same SPIR-V with the `Unroll` loop control on each counted loop
- `DontUnroll`, the same with `DontUnroll`, which shows whether the driver
  reads the loop control at all
- `WGSL let`, the loops unrolled in WGSL, each copy declaring its index with
  `let`. `array-64` has no such variant.

The variants come in five sets of SPIR-V:

- Tint's, as Chrome generates it for GPUs that get no control-flow guards
- Tint's, as Chrome 160 generates it for Arm GPUs, with the control-flow
  guards that [Control-flow guards](#control-flow-guards) describes
- the same without the guards, as a control
- naga's, as Firefox generates it. naga adds a counter to every loop, and on
  Metal and with DXC that and its exit test stop the hint (see the
  [main README](../README.md#findings)).
- Tint's with maximal reconvergence, which runs only on a device with
  `VK_KHR_shader_maximal_reconvergence`

For each set and kernel, the program compiles the variants, checks that each
variant's output matches Tint's loop (the loop of the set without guards, for
the Kuwahara kernel on an Arm GPU), times them, and concludes what the
driver did with the hint. On an Arm GPU, the report shows the set for Arm GPUs
first. A run takes 37 seconds on lavapipe.

### The SPIR-V

`spv/<set>/<kernel>-<variant>.spv` holds the 135 modules, and the program
embeds them. They target Vulkan 1.1 and SPIR-V 1.3, so that old phones can run
them. `spirv/generate.sh` writes all but the two sets for Arm GPUs, with the
WGSL from `experiments/spirv/wgsl.ts`, the hints from
`experiments/spirv/hint.py`, and generators set up as Dawn and wgpu set them
for a Vulkan 1.1 device without optional features. Tint comes from the Dawn
checkout at `e832cc409215`, and naga from the wgpu checkout at `18da915b3c44`.
`spirv/generate-arm.sh` writes the sets for Arm GPUs.

That is what Chrome sends to such a device. Android phones with Arm GPUs always
get SPIR-V 1.3 from Chrome, but on a desktop GPU, Chrome sends something
different in three ways.

- SPIR-V 1.4, where the device has `VK_KHR_spirv_1_4`
- the Vulkan memory model in place of GLSL450's, where the device has it
- no bounds clamps on storage buffers and texture loads, which it leaves to
  `VK_EXT_robustness2`. The program has Tint clamp them, as it does without
  that extension.

The clamps fall outside the counted loops, whose array indices Tint proves in
bounds, so the loops themselves are the same. naga's options differ from those
in `experiments/spirv/naga-spv` in the SPIR-V version, 1.3 for 1.6, and in the
bounds clamps. `spirv/tint-spv.cc` and `spirv/naga-spv/src/main.rs` list the
options and the Dawn and wgpu code that they follow.

### Control-flow guards

Chrome 160 changes every branch condition in a shader that it sends to an Arm
GPU with Arm's driver. Dawn commit `dc8b9ca86b` combines each `if`, break-if,
and `switch` condition with a zero that the pipeline passes in, to keep Mali's
compiler from a bug in its optimization of phi nodes (crbug.com/589368929). A
loop's exit test is one of these conditions, so `i < 8` becomes
`(i < 8) != (zero != 0)`, and the compiler can't tell how many times the loop
runs. Dawn commit `4b9a15b31d` turns the guards on for Qualcomm GPUs too. It's
in Dawn's main branch, and not in Chrome 160.

The set for Arm GPUs comes from the Tint in Chrome 160.0.8195.60, Dawn at
`483bcc46f074`. `spirv/tint-arm-spv.cc` sets the options that this Dawn's
`ShaderModuleVk.cpp` and `PhysicalDeviceVk.cpp` set for an Android phone with
an Arm GPU and Arm's driver: the guards, SPIR-V 1.3, and Arm's other shader
workarounds. Dawn passes the zero as a push constant, so the program creates
those pipelines with 4 bytes of push constants and sets them to 0.

Three of Dawn's options depend on features that a phone may or may not have:
the Vulkan memory model, `VK_EXT_robustness2`, and float controls. The set takes
them as on a phone without those features, so that every Arm phone with Vulkan
1.1 can run it, and the program needs no optional feature for it. None of the
three changes the counted loops.

The control is the same SPIR-V without the guards, and `generate-arm.sh` checks
that it differs only in them. The program times the two sets together, taking
turns, so that their loops' times compare. `spirv/hint.py` is
`experiments/spirv/hint.py`, changed to find the exit test inside a guard.

#### On a Pixel 6a

On a Pixel 6a, the guards stop Arm's driver from unrolling loops. The phone has
a Mali-G78 GPU with driver r54p3. Without the guards, the driver compiles the
loops of five kernels to the same code as the versions unrolled in WGSL, by its
statistics. With them, those loops take 1.1 to 54 times as long. These are ms per
million threads, from [the second of two runs](results/pixel-6a-run-2.txt).

| kernel | guarded loop | guarded `let` | unguarded loop | unguarded `let` | guards' slowdown |
| --- | --: | --: | --: | --: | --: |
| array-8 | 692 | 13.3 | 12.7 | 12.8 | 54x |
| array-16 | 2757 | 146 | 144 | 144 | 19x |
| array-32 | 3148 | 2994 | 2960 | 3116 | 1.1x |
| filter-8 | 2405 | 142 | 101 | 100 | 24x |
| kuwahara | 1602 | 354 | 250 | 260 | 6.4x |
| noise-8 | 17.3 | 15.7 | 15.6 | 15.6 | 1.1x |
| array-64 | 11929 | - | 11856 | - | 1.0x |

- The driver ignores both hints. In every set, `Unroll` and `DontUnroll` leave
  the loop's code unchanged, so a hint can't undo the guards' effect.
- Unrolling in WGSL recovers most of what the guards cost, but not all. The
  guarded `let` versions of filter-8 and Kuwahara still take 1.4 times as long as
  the unguarded ones.
- Unrolling array-32 gains nothing, with the guards or without. Its unrolled
  code spills about 490 bytes of registers to memory.
- naga's loops are as slow as the guarded ones, and unrolling them in WGSL makes
  array-8 58x, array-16 16x, and filter-8 23x faster. So loops are likely to be
  slow in Firefox on this phone too.
- Maximal reconvergence also stops the driver from unrolling Tint's loops, even
  without the guards. Chrome leaves that mode off (see
  [Maximal reconvergence](#maximal-reconvergence)).

The times of the slow loops vary. In the [first run](results/pixel-6a.txt) the
guarded array-8 took 985 ms, for a slowdown of 77x. They also depend on the size
of the dispatch. In the second run, `Unroll` compiled the guarded Kuwahara loop
to the same code and took 2711 ms, in a dispatch almost twice as large. That would
make the slowdown 11x. The program now times the loop and its hinted versions in
dispatches of the same size.

Arm's compiler crashes on the other three sets of the Kuwahara kernel. Tint's
modules for GPUs without the guards pass a texture as a function parameter, and
naga's pass a pointer to one. The first run ended with a null pointer read in the
compiler, on Tint's module, and the person who did the second run saw naga's crash
too. naga's module ends in the same null pointer read on a Pixel 8a
([stack](results/pixel-8a-naga-crash.txt)). Dawn avoids this on Arm GPUs with its
toggle VulkanDirectVariableAccessTransformHandle (crbug.com/387000529). The
program skips those sets on an Arm GPU.

Both reports come from versions of the program that couldn't recognize a driver
that unrolls loops and ignores `DontUnroll`. They say "no change" in the `guards`
column and "no difference" for the unguarded loops. The program would now say
"stop unroll" and "already unrolls" for array-8, array-16, filter-8, Kuwahara,
and noise-8. The second report is from a copy that the tester patched to skip the
modules that crash.

#### On a Pixel 8

A Pixel 8 gives the same result as the Pixel 6a. It has a Mali-G715 GPU, two
generations newer, with the same driver version, r54p3. These are ms per million
threads, from [the report](results/pixel-8.txt).

| kernel | guarded loop | guarded `let` | unguarded loop | unguarded `let` | guards' slowdown |
| --- | --: | --: | --: | --: | --: |
| array-8 | 481 | 13.1 | 13.2 | 13.2 | 36x |
| array-16 | 772 | 79.0 | 78.3 | 78.2 | 9.9x |
| array-32 | 1759 | 600 | 611 | 605 | 2.9x |
| filter-8 | 1035 | 69.7 | 66.1 | 66.2 | 16x |
| kuwahara | 1297 | 181 | 179 | 180 | 7.2x |
| noise-8 | 17.7 | 15.3 | 15.1 | 15.1 | 1.2x |
| array-64 | 5754 | - | 3355 | - | 1.7x |

As on the Pixel 6a, the driver unrolls the same five loops by itself without the
guards, and it ignores both hints. Maximal reconvergence stops it from unrolling,
and naga's loops are slow. Unrolling naga's loops in WGSL makes array-8 16x,
array-16 11x, and filter-8 17x faster.

Two things differ from the Pixel 6a.

- Longer loops gain from unrolling too. The guards make array-32 2.9 times and
  array-64 1.7 times as slow, where on the Pixel 6a they hardly matter.
- Unrolling in WGSL recovers what the guards cost, to within 6%.

The report's `guards` column says "no change" for array-32 and array-64, although
the guards slow them down. The program recognizes a loop that the driver unrolled
by itself when its code matches the `let` version's. The code of array-32
differs slightly, and array-64 has no `let` version.

#### On RADV

On Mesa's RADV driver for AMD GPUs, through drm-shim, the guards stop the
unrolling, and `Unroll` doesn't bring it back. With the guards, every kernel's
loop compiles to the same code with `Unroll`, with `DontUnroll`, and without a
hint, so the driver keeps the loops. Mesa unrolls a loop for the hint only when
it knows the loop's trip count, which the guards hide (see
[experiments/spirv](../experiments/spirv/README.md#unrolling-rules-in-mesa-and-llpc)).
Without the guards, RADV unrolls every loop by itself, to the same code as the
version unrolled in WGSL.

These are RADV's instruction and branch counts for RDNA3 (`navi31`), from Mesa
26.3.2. A branch count of 3 or so means that the loops are gone.

| kernel | guarded loop, any hint | guarded `let` | unguarded loop | unguarded `DontUnroll` |
| --- | --: | --: | --: | --: |
| array-8 | 474, 35 | 225, 3 | 213, 3 | 451, 33 |
| array-16 | 850, 75 | 401, 3 | 387, 3 | 827, 73 |
| array-32 | 645, 49 | 736, 3 | 723, 3 | 621, 47 |
| filter-8 | 891, 46 | 519, 4 | 503, 6 | 861, 46 |
| kuwahara | 1290, 77 | 785, 7 | 765, 9 | 1255, 75 |
| noise-8 | 151, 5 | 619, 3 | 607, 3 | 133, 4 |
| array-64 | 1169, 97 | - | 2233, 5 | 1145, 95 |

The guarded loops have about the branches of the unguarded `DontUnroll`
versions. The guarded array-32 uses 32 KB of scratch memory and array-64 64 KB,
where the unguarded loops use none and 7.9 KB.

On lavapipe, which also compiles through Mesa, two runs agree. The guards make
the loops of array-8, array-16, array-32, filter-8, and kuwahara 5 to 9 times
as slow. `Unroll` makes the guarded loops at most 1.15 times as fast, and
unrolling in WGSL makes them 4.5 to 8.6 times as fast.

### Maximal reconvergence

Dawn can mark shaders with the `MaximallyReconvergesKHR` execution mode, on a
device with `VK_KHR_shader_maximal_reconvergence` (Dawn commits `5a43118851`
and `6091be7f51`). The mode limits how a compiler may restructure control flow,
so it may change whether a driver unrolls a loop. Dawn's own default platform
turns the mode on, but Chrome leaves it off. Chromium's
`DawnPlatform::IsFeatureEnabled` (`gpu/command_buffer/service/dawn_platform.cc`)
returns false for a feature that it has no flag for, which in December 2026
included `kWebGPUUseSpirvMaximalReconvergence`, the feature that `6091be7f51`
added. Before that commit, Chromium's flag for the mode,
`WebGPUUseSpirvReconvergenceMode`, was disabled by default
(`gpu/config/gpu_finch_features.cc`). Dawn's first commit mentions a future
trial, so Chrome may turn the mode on.

The set with the mode is Tint's set with the extension and the execution mode
added, and `generate.sh` fails if the two differ in anything else. The program
enables the extension and its feature when the device has them, and the report
says when it doesn't. The set's table has a `change` column that says whether
the mode changes each kernel's conclusion. In experiments/spirv, the mode
changed no compiled code on any of the ten AMD and Intel targets. On a
[Pixel 6a](#on-a-pixel-6a) and a [Pixel 8](#on-a-pixel-8) it stops the driver from
unrolling loops.

### Conclusions

Two variants compare by their median times, over 12 rounds.

- A variant is faster or slower than another when the medians differ by 10% or
  more, and the 10th to 90th percentiles of their rounds don't overlap.
- It's about as fast when the medians are within 5%.
- Otherwise the comparison is unclear.

A hint changes the loop when the driver's statistics for the hinted variant
differ from the loop's. On a driver without statistics, the hint changes the
loop when the hinted variant is faster or slower, and changes nothing when it's
about as fast.

If any variant's output differs from Tint's loop, the conclusion is "output
differs". Otherwise the first three columns decide.

| Unroll | WGSL let, against the loop | DontUnroll | Conclusion |
| --- | --- | --- | --- |
| changes the loop, and is faster | any | any | acted on the hint |
| changes the loop, and is slower | any | any | acted, slower |
| changes the loop, and is neither faster nor slower | any | any | acted, same speed |
| unclear | any | any | unclear |
| changes nothing | faster | changes nothing | ignored the hint |
| changes nothing | faster | changes the loop, or unclear | hint didn't help |
| changes nothing | unclear | any | unclear |
| changes nothing | about as fast, slower, or absent | changes the loop | already unrolls |
| changes nothing | about as fast or slower, with the same code | changes nothing, or unclear | already unrolls |
| changes nothing | about as fast or slower, without the same code, or absent | changes nothing | no difference |
| changes nothing | about as fast or slower, without the same code, or absent | unclear | unclear |

On lavapipe, naga's array, filter, and Kuwahara kernels give "hint didn't
help". Mesa unrolls naga's loops by itself, and DontUnroll stops it, but it
keeps naga's counter in every copy, so the version unrolled in WGSL is faster.

The `guards` column of the set for Arm GPUs compares it with its control, by
what the hints change in each. The first of these rules that applies decides.

1. If an output differs, it's "unclear".
2. If `DontUnroll` changes the control's loop and not the guarded loop, it's
   "stop unroll": the driver unrolls the loop by itself only without the
   guards.
3. If `DontUnroll` changes neither loop, it's also "stop unroll" when the
   control's loop matches its version unrolled in WGSL, and the guarded loop is
   slower than both its own unrolled version and the control's loop. This finds
   the guards' effect on a driver that ignores `DontUnroll`, such as Arm's.
4. If `Unroll` changes the control's loop and not the guarded loop, it's
   "stop hint".
5. If whether a hint changes either loop is unclear, it's "unclear".
6. If each hint changes both loops or neither, it's "no change".
7. Otherwise it's "changed".

The sentence for each kernel also gives how much slower the guards make the
loop, and what `Unroll` and unrolling in WGSL do to the guarded loop.

### Timing

The timing follows `web/src/Bench.ts`.

- Each pass is a series of dispatches, sized to take about 10 ms. Calibration
  starts at 64 workgroups and grows by at most 4x a step, up to 32768
  workgroups, and then adds dispatches. A slow GPU never gets a pass of seconds,
  which Windows would answer by resetting the GPU after 2 seconds.
- Each pass has its own command buffer and a pair of timestamps, and a set's
  passes are submitted together, so that the GPU stays busy. An idle GPU lowers
  its clock speed.
- The variants of a set take turns for 14 rounds, and the first 2 are dropped.
  The set for Arm GPUs and its control take turns as one set, so that their
  loops' times compare.
- Each pass waits for the one before, and each dispatch for the one before, as
  WebGPU orders dispatches that write the same buffer.
- Without timestamps, or with `--wall-clock`, each pass is submitted alone and
  timed from submit to finish, in passes of at least 40 ms.

The output check runs each variant over as many threads as the smallest
calibrated pass, up to the 65536 that cover the output, and allows the test
page's tolerance of 1% plus 0.0001.

### Comparing code

Where the driver has `VK_KHR_pipeline_executable_properties`, the program
compiles each variant again with `VK_PIPELINE_CREATE_CAPTURE_STATISTICS_BIT_KHR`
and records the driver's statistics, such as instruction and register counts.
The pipeline that it times is compiled without that flag, as browsers compile
it. Two kinds of statistics don't count: those named as hashes, because drivers
compute some from the SPIR-V, as RADV's `Driver pipeline hash` and ANV's
`Source hash`, and those that differ between two compiles of the loop.

The program also records the size and hash of each pipeline's cache data, but
they decide nothing. On RADV, naga's Kuwahara loop with `Unroll` compiles to the
same code as without it, by RADV's code hash, yet its cache data is 4 bytes
larger. The cache data of Tint's loop and `let` variants, which compile to the
same code, differs in a thousand bytes. lavapipe's cache data is only a header.

### Building

`build.sh` builds into `build/`. It uses Docker for Linux and Windows, and
compiles the program in C11 with Vulkan loaded at run time.

```sh
./build.sh linux     # build/loop-unroll-linux-x86_64, glibc 2.29 or later
./build.sh windows   # build/loop-unroll-windows-x86_64.exe, with MinGW
./build.sh android   # build/loop-unroll-android-arm64 and -arm
./build.sh test      # the conclusion tests, and a short run on lavapipe
./build.sh dist      # build/loop-unroll-vulkan.zip
```

The Android build needs the [Android NDK](https://developer.android.com/ndk/downloads)
in `$ANDROID_NDK_HOME`, with Vulkan headers of version 1.2.131 or later, as in
any recent release. It runs on the host, without Docker. It has been built with
NDK r30, which Homebrew's `android-ndk` puts in
`/opt/homebrew/share/android-ndk`.

`dist` packs whichever binaries are in `build/` with this README, the GPL, and
`source.tar.gz`. The archive holds the source of the program and of the
SPIR-V, from the files that git tracks or doesn't ignore, so commit first.

`test` builds for the Docker host's own architecture, runs `test/verdict_test.c`
with made-up timings for each conclusion, and then runs two kernels on
lavapipe. Timings on lavapipe vary by 5 to 10%, so many of its conclusions are
"unclear".

To rewrite the SPIR-V, build Tint's libraries and SPIRV-Tools as the
[experiments/spirv README](../experiments/spirv/README.md#rerunning) describes,
and then:

```sh
spirv/generate.sh <dawn checkout> <deps dir> <tint build dir> <wgpu checkout> \
  <dir with spirv-val and spirv-dis>
```

The sets for Arm GPUs need Chrome 160's Dawn, which is a branch commit on
dawn.googlesource.com, and its dependencies. `generate-arm.sh` builds that
Dawn's Tint in `<build dir>`.

```sh
git init dawn && cd dawn
git fetch --depth 1 https://dawn.googlesource.com/dawn 483bcc46f0740c10c5285ed68e0ddcab7b899f5d
git checkout FETCH_HEAD
```

Fetch abseil, SPIRV-Headers, and SPIRV-Tools at the revisions in its `DEPS`
into `<deps dir>/abseil/src`, `<deps dir>/spirv-headers/src`, and
`<deps dir>/spirv-tools/src`, and then:

```sh
spirv/generate-arm.sh <dawn checkout> <deps dir> <build dir> \
  <dir with spirv-val and spirv-dis>
```

The program checks the loop controls in each module before it hands the module
to the driver, and stops if they don't match the variant.

### Compiling without a GPU

`--compile-only` compiles every variant and compares the code by the driver's
statistics, without timing. With Mesa's drm-shim, which answers a kernel
driver's calls without a GPU, it shows what RADV compiles for any AMD GPU. Run
it in a Debian sid container for x86_64 with `mesa-vulkan-drivers` and
`mesa-drm-shim`:

```sh
docker run --rm --platform linux/amd64 -v "$PWD/build":/b -w /b \
  -e LD_PRELOAD=/usr/lib/x86_64-linux-gnu/libamdgpu_noop_drm_shim.so \
  -e AMDGPU_GPU_ID=navi31 -e VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/radeon_icd.json \
  <image> ./loop-unroll-linux-x86_64 --compile-only
```

On RADV it gives the results of experiments/spirv. Tint's `Unroll` and `let`
variants compile to the same code as its loop, and `DontUnroll` to different
code. For array-64 with naga's SPIR-V, only `Unroll` changes the code. The
results for the sets for Arm GPUs are in [On RADV](#on-radv). With
`MESA_SPIRV_DUMP_PATH` set to a directory, Mesa writes each module that it
receives there. All 135 match the embedded files byte for byte, with their
hints.

macOS would need MoltenVK. The program enables `VK_KHR_portability_enumeration`
for it, but it hasn't been built or run there.

### Files

- `src/main.c` runs the kernels, and `src/report.c` writes the results.
- `src/verdict.c` decides the conclusions, and `test/verdict_test.c` tests it.
- `src/bench.c` times passes, and `src/compile.c` compiles the variants and
  reads the driver's statistics.
- `src/gpu.c` sets up the device and the buffers, and `src/kernels.c` lists the
  kernels and makes their inputs.
- `src/vk.c` loads Vulkan, `src/platform.c` holds what differs between
  operating systems, and `src/spirv.c` reads SPIR-V.
- `embed.sh` turns `spv/` into C.
- `results/` has the reports from other people's devices, unchanged.
- `spirv/generate.sh` and `spirv/generate-arm.sh` write `spv/`, with the
  generators `spirv/tint-spv.cc`, `spirv/tint-arm-spv.cc`, and
  `spirv/naga-spv/`. `spirv/hint.py` sets the hints in the sets for Arm GPUs,
  and `spirv/guards.py` checks the guards.
- `docker/` has the images for the Linux, Windows, and test builds.

### License

The Kuwahara kernel is compiled from `web/src/Kuwahara.ts`, a port of Blender's
shader, licensed GPL-2.0-or-later. `spv/NOTICE` lists the files derived from
it. The binaries embed them, so the GPL applies to each binary as a whole, and
`--about` says so. The archive that `dist` writes holds the license and the
source.
