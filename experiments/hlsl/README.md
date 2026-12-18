# Unroll hints in HLSL from Tint and naga

This experiment asks two questions about Direct3D 12. Does HLSL's `[unroll]`
attribute do the same job as unrolling a loop in WGSL? And does Microsoft's
shader compiler, DXC, unroll the test page's loops by itself when there is no
attribute? It generates HLSL for the [test page's](../../web/README.md)
kernels with Tint (Chrome) and naga (Firefox), at the settings each browser
uses. It then compiles the HLSL with DXC and the arguments each browser
passes, and reads the DXIL that DXC writes. DXIL is the intermediate code that
Direct3D 12 hands to the GPU driver. No Windows machine or GPU is needed.

## Answer

For Tint's HLSL, `[unroll]` works. Before each counted loop, it makes DXC
unroll the loop and keep the small arrays in registers. The DXIL is identical
to unrolling in WGSL for 6 of the 7 kernels. For the Kuwahara filter, it has
the same instructions, with 5 integer instructions in a different order.

For naga's HLSL as wgpu generates it, the hint does nothing. `[unroll]`,
`[unroll(n)]`, and `[loop]` all compile without an error or a warning, and
the DXIL is unchanged in every kernel. The hint is lost because naga copies
the loop index into a variable declared in the loop body before the exit
test's `break`. When that copy is removed, two more parts of naga's loop form
matter.

- With naga's loop counter, which guards against infinite loops, `[unroll]`
  fails to compile with "Could not unroll loop. Loop bound could not be
  deduced at compile time." `[unroll(n)]` works.
- Without the counter, naga's `loop_init` flag, which skips the loop's
  increment on the first iteration, stops both hints. DXC reports nothing and
  passes the hint on in the DXIL.

On Metal, naga's counter and the same copy each block the hint (see
[experiments/webgpu](../webgpu/README.md)).

Without a hint, DXC leaves every loop of 8 or more iterations rolled. The
small arrays then stay in memory, indexed by the loop variable. Of the three
4-iteration loops in Tint's HLSL, DXC unrolls two. They are the final
reduction loop in `array-4` and the loop in `kuwahara` that sets
`weights_of_sectors`. It unrolls neither in naga's HLSL, because of naga's
loop counter.

The hinted DXIL matches source unrolling with fast math too, so the problem
seen on Metal with the Kuwahara filter doesn't arise. There, Metal's compiler
rewrote the arithmetic before it unrolled the hinted loop, and the hinted
version ended up slower (see [experiments/kuwahara](../kuwahara/README.md)).
DXC unrolls hinted loops in its `dxil-loop-unroll` pass, which runs right
after DXIL generation, before `instcombine` and `reassociate` (from
`dxc -Odump`).

This shows what reaches the driver. The driver compiles DXIL to GPU code, and
it may unroll a loop that DXC left rolled, or keep an array in registers.
Nothing here measures speed. On one laptop with an NVIDIA GPU, the test page's
timings suggest that the driver unrolls Tint's loops and not naga's (see
[web/results](../../web/results/README.md#chrome-and-firefox-on-windows)).

## Results

Each cell gives the loops left in the shader's `main` function, the arrays
left in memory, and the instruction count, from `results/dxil.md`. DXIL
splits an array of vectors into one array per component, so `array<vec4f, 8>`
counts as 4 arrays. Every result with arrays in memory indexes them with
values that aren't constants. `as generated` is the loop as written, and the
attribute columns put the attribute before each counted loop. `let` and
`const` are unrolled in WGSL, with the index of each copy declared by `let` or
`const`.

Tint's HLSL, compiled with Dawn's arguments:

| Kernel | loops (counted) | as generated | `[unroll]` | `[unroll(n)]` | `[loop]` | `let` | `const` |
| --- | --- | --- | --- | --- | --- | --- | --- |
| array-4 | 3 (2) | 2 / 5 / 217 | 1 / 0 / 199 | 1 / 0 / 199 | 3 / 5 / 189 | 1 / 0 / 199 | 1 / 0 / 199 |
| array-8 | 3 (2) | 3 / 5 / 229 | 1 / 0 / 355 | 1 / 0 / 355 | 3 / 5 / 229 | 1 / 0 / 355 | 1 / 0 / 355 |
| array-16 | 3 (2) | 3 / 5 / 309 | 1 / 0 / 667 | 1 / 0 / 667 | 3 / 5 / 309 | 1 / 0 / 667 | 1 / 0 / 667 |
| array-32 | 3 (2) | 3 / 5 / 469 | 1 / 0 / 1291 | 1 / 0 / 1291 | 3 / 5 / 469 | 1 / 0 / 1291 | 1 / 0 / 1291 |
| filter-8 | 4 (2) | 4 / 10 / 503 | 2 / 0 / 822 | 2 / 0 / 822 | 4 / 10 / 503 | 2 / 0 / 822 | 2 / 0 / 822 |
| kuwahara | 6 (4) | 5 / 10 / 679 | 2 / 0 / 1094 | 2 / 0 / 1094 | 6 / 10 / 682 | 2 / 0 / 1094 | 2 / 0 / 1094 |
| noise-8 | 2 (1) | 2 / 0 / 124 | 1 / 0 / 622 | 1 / 0 / 622 | 2 / 0 / 124 | 1 / 0 / 622 | 1 / 0 / 622 |

naga's HLSL, compiled with wgpu's arguments:

| Kernel | loops (counted) | as generated | `[unroll]` | `[unroll(n)]` | `[loop]` | `let` | `const` |
| --- | --- | --- | --- | --- | --- | --- | --- |
| array-4 | 3 (2) | 3 / 5 / 216 | 3 / 5 / 216 | 3 / 5 / 216 | 3 / 5 / 216 | 1 / 0 / 191 | 1 / 0 / 191 |
| array-8 | 3 (2) | 3 / 5 / 256 | 3 / 5 / 256 | 3 / 5 / 256 | 3 / 5 / 256 | 1 / 0 / 347 | 1 / 0 / 347 |
| array-16 | 3 (2) | 3 / 5 / 336 | 3 / 5 / 336 | 3 / 5 / 336 | 3 / 5 / 336 | 1 / 0 / 659 | 1 / 0 / 659 |
| array-32 | 3 (2) | 3 / 5 / 496 | 3 / 5 / 496 | 3 / 5 / 496 | 3 / 5 / 496 | 1 / 0 / 1283 | 1 / 0 / 1283 |
| filter-8 | 4 (2) | 4 / 10 / 527 | 4 / 10 / 527 | 4 / 10 / 527 | 4 / 10 / 527 | 2 / 0 / 817 | 2 / 0 / 817 |
| kuwahara | 6 (4) | 6 / 10 / 716 | 6 / 10 / 716 | 6 / 10 / 716 | 6 / 10 / 716 | 2 / 0 / 1077 | 2 / 0 / 1077 |
| noise-8 | 2 (1) | 2 / 0 / 127 | 2 / 0 / 127 | 2 / 0 / 127 | 2 / 0 / 127 | 1 / 0 / 556 | 1 / 0 / 556 |

The loops that remain after unrolling have bounds from a uniform, which no
compiler can unroll fully. `[loop]` stops DXC's own unrolling of the reduction
loop in `array-4` and the weights loop in `kuwahara`.

`[unroll]` with Tint and `let` give identical DXIL, except for the 5 reordered
instructions in `kuwahara`. That also holds with fast math, which wgpu always
uses, and which Dawn uses with the `d3d_disable_ieee_strictness` toggle (see
[Compiler arguments](#compiler-arguments)). `let` and `const` give the same
instructions in every configuration, sometimes in a different order.

### Hints on rewritten naga loops

`forms.ts` rewrites parts of naga's loop form, to find which ones block a
hint. For the 8-iteration loop in `array-8`, naga writes this:

```hlsl
uint2 loop_bound_1 = uint2(4294967295u, 4294967295u);
bool loop_init_1 = true;
while(true) {
    if (all(loop_bound_1 == uint2(0u, 0u))) { break; }
    loop_bound_1 -= uint2(loop_bound_1.y == 0u, 1u);
    if (!loop_init_1) {
        int _e54 = i;
        i = asint(asuint(_e54) + asuint(int(1)));
    }
    loop_init_1 = false;
    int _e21 = i;
    if ((_e21 < int(8))) {
    } else {
        break;
    }
    ...
}
```

The first line and the first two lines in the loop are the loop counter,
which naga adds when `force_loop_bounding` is on, as it is in wgpu. The exit
test reads `i` through the copy `_e21`, and the rewrite makes it read `i`
directly, as in `if ((i < int(8)))`. The `loop_init_1` flag skips the
increment on the first iteration, and the rewrite moves the increment to the
end of the body in its place. The result is the same in all 7 kernels:

| Loop counter | Exit test | `loop_init` flag | `[unroll]` | `[unroll(n)]` |
| --- | --- | --- | --- | --- |
| yes | copy | yes | no effect | no effect |
| yes | copy | no | no effect | no effect |
| yes | direct | yes | compile error | unrolled |
| yes | direct | no | compile error | unrolled |
| no | copy | yes | no effect | no effect |
| no | copy | no | no effect | no effect |
| no | direct | yes | not unrolled, hint kept in DXIL | not unrolled |
| no | direct | no | unrolled | unrolled |

The first row is naga's output as wgpu generates it. In the form without the
counter and the flag, declaring the copy before the loop, rather than in the
loop body, also makes `[unroll]` work (tried on `array-8` only). So it's the
declaration in the loop body before the `break` that loses the hint, as on
Metal. On Metal, Clang drops the loop's metadata when it simplifies the
cleanup branch for that `break`. I haven't traced where DXC drops it.

Two of the forms that unroll were compared with naga's `let` unrolling, and
both give the same instructions, at most in a different order. They are
`[unroll(n)]` with the counter, the copy removed, and the flag, and
`[unroll]` with all three changed, compared with `let` without the counter.

Tint's counted loops already have the last row's form, with no counter, a
direct exit test, and the increment at the end:

```hlsl
{
  int i = int(0);
  while(true) {
    if ((i < int(8))) {
    } else {
      break;
    }
    ...
    {
      i = asint((asuint(i) + asuint(int(1))));
    }
  }
}
```

Tint adds a loop counter only to loops that it can't prove finite, and so not
to the counted loops.

In the form with no counter, a direct exit test, and the flag, the hint
doesn't unroll the loop, but DXC passes it on in the DXIL. `[unroll]` reaches
the DXIL as `llvm.loop.unroll.full`, and `[unroll(n)]` as
`llvm.loop.unroll.disable`. Tint's `[loop]` also reaches the DXIL, as
`llvm.loop.unroll.disable`. Whether a driver acts on that metadata isn't
known.

## Setup

`wgsl.ts` writes the kernels from `web/src/Kernels.ts` in each style. Tint and
naga then translate them to HLSL, and `variants.ts` adds the attributes. It
puts each attribute on the line before the `while(true)` of each counted loop,
`for (var i = 0; i < n; i++)` in the WGSL, where a generator would put it.
Neither generator emits these attributes today.

### Tint

`tint-hlsl/tint-hlsl.cc` calls Tint's HLSL writer with the options that
`ShaderModule::Compile` in `src/dawn/native/d3d12/ShaderModuleD3D12.cpp` sets,
at Dawn commit `e832cc409215`, with Chrome's defaults:

- robustness on, with integer range analysis, which Chrome enables with
  `kWebGPUEnableRangeAnalysisForRobustness` (`gpu/config/gpu_finch_features.cc`)
- HLSL 2021, which Chrome enables with `kWebGPUUseHLSL2021`
- storage buffers without dynamic offsets left out of the robustness
  transform, as Dawn does on D3D12

It differs from Dawn in register numbers, which Dawn assigns per bind group
layout, and in keeping names, which Dawn strips unless the
`disable_symbol_renaming` toggle is on. Neither affects the loops or the
arrays.

`tint-hlsl/build.sh` builds Tint out of tree from a Dawn checkout, without its
submodules. Tint's HLSL writer needs only Abseil, plus SPIRV-Headers to
configure. The script takes both as arguments, at the commits in Dawn's
`DEPS`, along with the include directory of a DXC release for one header. The
build takes a few minutes and doesn't change the checkout.

### naga

`naga-hlsl/` calls naga with the options that wgpu-hal's DX12 backend sets in
`load_shader` and `create_pipeline_layout` (`wgpu-hal/src/dx12/device.rs`), at
wgpu commit `18da915b3c44`. Indices are restricted to bounds, loop bounding is
on, and workgroup memory is zero initialized. Registers are numbered as
`create_pipeline_layout` numbers them for the page's `layout: "auto"`. The
shader model is 6.6. wgpu-hal uses the lower of the device's highest model
and the highest that its DXC supports (`wgpu-hal/src/dx12/adapter.rs`), which
is 6.9 for DXC 1.10. `--no-loop-bounding` turns the counter off, for the
rewritten forms.

### Compiler arguments

`dxc.sh` runs DXC in an x86_64 Linux container, with these arguments.

| | Dawn (Chrome) | wgpu (Firefox) |
| --- | --- | --- |
| arguments | `-T cs_6_6 -E main -opt-disable structurize-loop-exits-for-unroll -Gis -O3 -Zpr -HV 2021` | `-E main -T cs_6_6 -HV 2018 -no-warnings -Ges` |
| fast math | off, by `-Gis` | on, DXC's default |
| source | `GetDXCArguments` in `src/dawn/native/d3d/ShaderUtils.cpp`, and the flags that `ComputePipeline::InitializeImpl` in `src/dawn/native/d3d12/ComputePipelineD3D12.cpp` sets | `compile_dxc` in `wgpu-hal/src/dx12/shader_compilation.rs` |

Dawn adds `-enable-16bit-types` when the device has `shader-f16`, and wgpu
when it has `SHADER_F16` or `SHADER_I16`. The page doesn't request them.
`-opt-disable structurize-loop-exits-for-unroll` turns off DXC's
restructuring of loops with more than one exit before unrolling
(crbug.com/346595893). Tint's counted loops have one exit, so it doesn't
matter here, but under Dawn it could stop `[unroll]` on a loop with a `break`
in its body. That isn't tested.

The `tint-fast` results use Dawn's arguments without `-Gis`.

Chrome uses DXC on D3D12. Dawn turns it on when it's built with
`DAWN_USE_BUILT_DXC` and the platform enables `kWebGPUUseDXC`
(`SetupBackendAdapterToggles` in
`src/dawn/native/d3d12/PhysicalDeviceD3D12.cpp`), and Chrome's platform always
does (`gpu/command_buffer/service/dawn_platform.cc`, crbug.com/362247692).
Firefox asks wgpu for `Dx12Compiler::DynamicDxc` with `dxcompiler.dll`
(`gfx/wgpu_bindings/src/server.rs`). The Chrome and Firefox files were read on
GitHub's mirrors of their main branches in December 2026.

### DXC version

The results come from DXC v1.10.2611, the latest release. Chrome builds DXC
from the commit in Dawn's `DEPS`, `31576b869893` (July 28, 2026), which is
198 commits older. As a check, `results/dxil-1.9.2607.md` repeats the run with
v1.9.2607, released the next day. It matches `results/dxil.md` except for the
instruction counts of the unrolled Kuwahara kernels (1090 against 1094 for
Tint, and 1074 against 1077 for naga). Of the commits in between, only
[#8822](https://github.com/microsoft/DirectXShaderCompiler/pull/8822)
changes unrolling, and only for HLSL 202x, where `[unroll(n)]` becomes a hint.
Firefox's version of `dxcompiler.dll` wasn't checked.

## FXC

Browsers on Windows can also use FXC, the older compiler that writes DXBC in
place of DXIL. This experiment doesn't run it. From the source:

- Dawn's D3D12 backend uses FXC when the `use_dxc` toggle is off. Dawn forces
  it off when Dawn is built without `DAWN_USE_BUILT_DXC`, or when the GPU's
  highest shader model is below 6.0. FXC gets the profile `cs_5_1`.
- Dawn's D3D11 backend always uses FXC, with the profile `cs_5_0`
  (`src/dawn/native/d3d11/PhysicalDeviceD3D11.cpp`).
- With FXC, Dawn compiles at optimization level 0, unless the
  `fxc_optimizations` toggle is on (off by default, crbug.com/dawn/1203). For
  FXC, Tint writes a counted loop as `for( ; (i < int(8)); i = ...)` in place
  of `while(true)` (`EmitLoop` in
  `src/tint/lang/hlsl/writer/printer/printer.cc`, crbug.com/429187478).
- wgpu uses FXC when the application asks for `Dx12Compiler::Fxc`, or with
  the default, `Dx12Compiler::Auto`, when wgpu isn't built with static DXC and
  can't load `dxcompiler.dll` (`wgpu-hal/src/dx12/instance.rs`). It then uses
  shader model 5.1 and the `D3DCOMPILE_ENABLE_STRICTNESS` flag. Firefox's
  `DynamicDxc` setting makes a missing `dxcompiler.dll` an error rather than a
  fallback to FXC.

## Rerunning

You need Node 24, Rust, Docker with x86_64 emulation, and CMake and Ninja to
build Tint. Put the downloads in a directory of their own.

```sh
dl=/tmp/hlsl-dl
mkdir -p $dl/dxc $dl/abseil $dl/spirv-headers
gh release download v1.10.2611 -R microsoft/DirectXShaderCompiler \
  -p 'linux_dxc_*.tar.gz' -O - | tar -xz -C $dl/dxc
curl -sL https://chromium.googlesource.com/chromium/src/third_party/abseil-cpp/+archive/7a87739142b5581cca89e049ec139a135b338231.tar.gz \
  | tar -xz -C $dl/abseil
curl -sL https://github.com/KhronosGroup/SPIRV-Headers/archive/29981f65241605e08b0ede4cfeb999fe3b723c6a.tar.gz \
  | tar -xz -C $dl/spirv-headers --strip-components=1

tint-hlsl/build.sh <dawn checkout> $dl/abseil $dl/spirv-headers \
  $dl/dxc/include /tmp/tint-build
./run.sh <wgpu checkout> /tmp/tint-build/tint-hlsl $dl/dxc
```

`run.sh` regenerates the WGSL, the HLSL from both generators, the rewritten
naga forms, the attribute variants, and the DXIL, and writes
`results/dxil.md`. It takes a few minutes, mostly running DXC under
emulation. A fourth argument names the results file, as in
`./run.sh ... dxil-1.9.2607` for another DXC. The v1.9.2607 archive unpacks
into a subdirectory, so point `run.sh` at that.

Cargo builds go to `$CARGO_TARGET_DIR` if it's set. Generated files go to
`gen/`, which git ignores: `gen/hlsl/<config>/` and `gen/dxil/<config>/`,
with `<kernel>-<variant>.hlsl`, `.ll` for DXC's disassembly, and `.log` for
its messages. `report.ts` reads the DXIL with `Dxil.ts`, which finds loops as
back edges in the control flow graph.

## Limits

- This is compiler output, not speed. The driver compiles DXIL to GPU code,
  and may unroll loops or move arrays to registers by itself. Comparing the
  test page in Chrome and Firefox on a Windows GPU shows what the driver does
  with each. So far that has been done on one NVIDIA GPU.
- The HLSL wasn't compared with what Chrome and Firefox produce, which would
  need Windows. It comes from the generators' source at the commits above,
  with options copied from the browsers' source. A browser release may run
  other versions.
- The arguments use shader model 6.6 in place of the device's.
- Neither generator emits these attributes. The script inserts them where a
  generator would.
- The rewritten naga forms are text edits for this experiment. The edit that
  moves the increment leaves loops that contain `continue` as they are, and
  only the kernels' uniform-bound loops do.

## Files

- `wgsl.ts`, `naga.sh` and `naga-hlsl/`, `tint-hlsl/`, `forms.ts`,
  `variants.ts`, and `dxc.sh` write the files in `gen/`, in that order.
- `report.ts` and `Dxil.ts` write the tables in `results/`.
- `run.sh` runs all of them.

The generated files whose names start with `kuwahara` are derived from
`web/src/Kuwahara.ts`, a port of Blender's shader, and are licensed
GPL-2.0-or-later. `run.sh` puts the license notice from the WGSL at the top of
each of them, because Tint and naga drop comments. They are all in `gen/`, so
none is committed.
