# Results from the test page

Each file here is the text that [the test page](../README.md) gave on one
device, unchanged. To add a result, save the text as
`<device>-<browser>-<version>.md` and add a column to the table.

These are the speedups from unrolling in WGSL with `let`.

| Kernel | [Pixel 6a, Chrome 160](pixel-6a-chrome-160.md) | [Pixel 8a, Chrome 159](pixel-8a-chrome-159.md) | [Pixel 8a, Chrome 159, guards off](pixel-8a-chrome-159-guards-off-1.md) | [iPhone 14 Pro Max, Chrome 159](iphone-14-pro-max-chrome-159.md) | [iPad Pro M4, Safari 27.2](ipad-pro-13-m4-safari-27.2.md) | M5 Max, Chrome 159 | [RTX 4060 laptop, Chrome 155](rtx-4060-laptop-chrome-155.md) | [RTX 4060 laptop, Firefox 162](rtx-4060-laptop-firefox-162.md) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `array-4` | 27.8x | 23.4x | 1.0x | 2.2x | 1.7x | 1.0x | 1.0x | 5.3x |
| `array-8` | 54.2x | 27.7x | 1.0x | 2.3x | 1.6x | 1.0x | 1.0x | 11.8x |
| `array-16` | 18.5x | 12.1x | 1.0x | 16.2x | 4.7x | 4.2x | 1.0x | 20.3x |
| `array-32` | 1.0x | 7.1x | 1.0x | 1.3x | 3.6x | 13.4x | 1.0x | 26.6x |
| `while-8` | - | 28.5x | 10.0x | - | - | - | - | - |
| `filter-8` | 17.8x | 14.6x | 1.0x | 11.3x | 8.9x | 8.1x | 1.0x | 13.1x |
| `kuwahara` | 7.9x | 7.6x | 1.0x | 14.3x | 13.0x | 11.0x | 0.9x | 12.1x |
| `noise-8` | 1.1x | 1.1x | 1.0x | 1.2x | 1.2x | 1.1x | 1.1x | 1.2x |

- The page reports the Pixel 6a only as "arm valhall", which is the GPU's
  architecture. `chrome://gpu` on the phone gives the model, a Mali-G78 GPU with
  Arm's driver r54p3, Android 17, and Chrome 160.0.8195.60.
- "Guards off" is Chrome started without the branch guards that
  [the next section](#why-loops-are-slow-in-chrome-on-android) describes. A
  [second run](pixel-8a-chrome-159-guards-off-2.md) agrees with the first. The
  Pixel 8a has a Mali-G715 GPU with Arm's driver r54p3, Android 17, and Chrome
  159.0.8154.112.
- `while-8` was added to the page later, so the other devices have no result.
- Chrome on an iPhone uses Safari's engine, so the iPhone result is for WebKit.
- WebKit adds a counter to every loop, in a form that depends on the GPU. On
  the iPad's M4 and on the M5 the counter is `volatile`, which makes a short
  loop 1.6x to 1.7x slower than its unrolled version. For the iPhone's A16,
  WebKit's source gives a plain variable
  ([experiments/webgpu](../../experiments/webgpu/README.md)).
- Some version numbers in the browser lines aren't real. Chrome always reports
  Android 10, and Safari on the iPad reports iPadOS 18.
- On the Pixel 6a and the iPhone, unrolling 32 iterations gains little. The
  unrolled version of `array-32` takes 17 times as long as that of `array-16` on
  the Pixel 6a, and 30 times as long on the iPhone, for twice the iterations. The
  likely cause is that its arrays no longer fit in registers.
- The M5 Max results for Firefox and Safari are in the
  [main README](../../README.md#unrolling-in-browsers).

## Why loops are slow in Chrome on Android

Chrome changes every branch in a shader for Arm GPUs, and that stops the driver
from unrolling loops. Since December 2026, Dawn combines each `if`
and `switch` condition with a zero that it passes in at run time, to avoid a bug
in Arm's compiler (Dawn commit `dc8b9ca86b`). A loop's exit test is one of these
conditions. `i < 8` becomes `(i < 8) != (zero != 0)`, so the compiler can't tell
how many times the loop runs.

- The guards apply to every Arm GPU with Arm's own driver, whatever the driver's
  version. They cover every `if` and `switch` whose condition isn't a constant.
  The bug is a use-after-free in Arm's compiler, and the change was also made to
  release branches. It's in Chrome 160, and in late releases of Chrome 159
  (159.0.8154.112 and 159.0.8154.115, but not 159.0.8154.59).
- Dawn has since added the guards for PowerVR GPUs (`9fab07c532`) and Qualcomm
  GPUs (`4b9a15b31d`). Those are in the release branch for Chrome 161, and not in
  Chrome 160.
- They haven't been narrowed, as of Dawn `5dab2ad9bf` on 2026-12-16. Comments in
  the source say to limit them to old drivers once the drivers are fixed.
- A hint doesn't help. Arm's driver on the Pixel ignores it, with or without the
  guards. Mesa's AMD driver unrolls all of these loops without the
  guards. With them it unrolls none, and a hint changes nothing
  ([details](../../native-vulkan/README.md#control-flow-guards)). naga's loop
  counter causes a similar problem on Metal.
- Dawn adds the guards to the loops that the shader's author wrote, and not to
  some that it adds itself later. So Tint could unroll a loop before it adds
  them.

A native Vulkan test on a Pixel 6a shows the guards' effect on Arm's driver
([details](../../native-vulkan/README.md#on-a-pixel-6a)). It ran SPIR-V from
Chrome 160's version of Tint with and without the guards. With them, `array-8`,
`array-16`, `filter-8`, and `kuwahara` take 6 to 77 times as long, and without
them the driver unrolls those loops by itself. A Pixel 8 gives the same result
([details](../../native-vulkan/README.md#on-a-pixel-8)).

Chrome itself shows the same on a Pixel 8a. With the guards, the `for` loops of
the kernels with arrays take 8 to 28 times as long as without them. Without them,
every `for` loop on the page is as fast as its unrolled version. The guards were
turned off by starting Chrome with
`--disable-dawn-features=vulkan_guard_control_flow_conditions`.

### Loop counters

A loop counter seems to stop Arm's driver too, even without the guards.
`while-8` is `array-8` with its loops written as `while`. Tint can't prove that
those loops end, so it adds a counter to them. These are ms per million threads
on the Pixel 8a with the guards off, from the two runs.

| Kernel | Loop | Unrolled |
| --- | ---: | ---: |
| `array-8` | 15.6, 15.4 | 15.5, 15.7 |
| `while-8` | 157, 149 | 15.7, 15.5 |

Tint also clamps the array indices in the `while` form, so the test can't
separate the counter from the clamps. naga adds both to the `for` loops that the
page uses, which probably explains why its loops are slow on Arm GPUs.

## Chrome and Firefox on Windows

On a laptop with an NVIDIA RTX 4060, unrolling makes no difference in Chrome,
and makes six of the seven kernels 5x to 27x faster in Firefox. The GPU and the
driver are the same, so the difference comes from the code that each browser
generates.

- Firefox's loops take 5 to 18 times as long as Chrome's loops, in the six
  kernels with arrays. Unrolled, Firefox is as fast as Chrome or faster (0.97
  against 0.99 ms for `array-4`, and 4.12 against 6.24 for `array-32`).
- DXC leaves these loops in place, with their arrays in memory, in both
  browsers' code ([experiments/hlsl](../../experiments/hlsl/README.md)). So
  NVIDIA's driver probably unrolls Tint's loops, and doesn't unroll naga's.
- naga's loop counter is the likely cause. naga adds a counter to every loop to
  guard against infinite loops. Tint adds one only to a loop that it can't
  prove finite, and so to none of the loops that the page unrolls. On Metal,
  the counter stops the compiler from unrolling an 8 iteration loop that it
  unrolls in Tint's code
  ([experiments/webgpu](../../experiments/webgpu/README.md)). naga's loops also
  differ from Tint's in their exit test, and in a flag that skips the first
  increment. None of the three has been tested on this driver.
- In Chrome, the unrolled kernels are 1 to 4% slower than the loops, and 10%
  slower for `kuwahara`. Only `noise-8` is faster unrolled, by 5%.
- In Firefox, the loop times of five kernels vary a lot between rounds. For
  `array-4`, the 10th to 90th percentiles are 35.6 ms apart, around a median
  of 5.17 ms. We don't know why. `array-8` has a range of only 0.03 ms and a
  speedup of 11.8x, so the slow loops aren't an effect of that variation.
- The page doesn't report the graphics API. Both browsers use Direct3D 12 with
  DXC by default on Windows.
- Chrome reports the GPU only as "nvidia lovelace", which is the architecture
  of the RTX 40 series.
