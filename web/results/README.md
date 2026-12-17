# Results from the test page

Each file here is the text that [the test page](../README.md) gave on one
device, unchanged. To add a result, save the text as
`<device>-<browser>-<version>.md` and add a column to the table.

These are the speedups from unrolling in WGSL with `let`.

| Kernel | [Pixel 6a, Chrome 160](pixel-6a-chrome-160.md) | [iPhone 14 Pro Max, Chrome 159](iphone-14-pro-max-chrome-159.md) | [iPad Pro M4, Safari 27.2](ipad-pro-13-m4-safari-27.2.md) | M5 Max, Chrome 159 |
| --- | ---: | ---: | ---: | ---: |
| `array-4` | 27.8x | 2.2x | 1.7x | 1.0x |
| `array-8` | 54.2x | 2.3x | 1.6x | 1.0x |
| `array-16` | 18.5x | 16.2x | 4.7x | 4.2x |
| `array-32` | 1.0x | 1.3x | 3.6x | 13.4x |
| `filter-8` | 17.8x | 11.3x | 8.9x | 8.1x |
| `kuwahara` | 7.9x | 14.3x | 13.0x | 11.0x |
| `noise-8` | 1.1x | 1.2x | 1.2x | 1.1x |

- The page reports the Pixel 6a only as "arm valhall", which is the GPU's
  architecture. `chrome://gpu` on the phone gives the model, a Mali-G78 GPU with
  Arm's driver r54p3, Android 17, and Chrome 160.0.8195.60.
- Chrome on an iPhone uses Safari's engine, so the iPhone result is for WebKit.
- Some version numbers in the browser lines aren't real. Chrome always reports
  Android 10, and Safari on the iPad reports iPadOS 18.
- On the phones, unrolling 32 iterations gains little. The unrolled version of
  `array-32` takes 17 times as long as that of `array-16` on the Pixel, and
  30 times as long on the iPhone, for twice the iterations. The likely cause is
  that its arrays no longer fit in registers.

## Why loops are slow in Chrome on Android

Chrome changes every branch in a shader for Arm GPUs, and that probably stops
the driver from unrolling loops. Since December 2026, Dawn combines each `if`
and `switch` condition with a zero that it passes in at run time, to avoid a bug
in Arm's compiler (Dawn commit `dc8b9ca86b`). A loop's exit test is one of these
conditions. `i < 8` becomes `(i < 8) != (zero != 0)`, so the compiler can't tell how many
times the loop runs.

- Chrome 160 does this on every Arm GPU that uses Arm's own driver.
- Dawn commit `4b9a15b31d` does the same for Qualcomm GPUs. It's in Chromium's
  main branch, so it should reach a later Chrome.
- A hint is unlikely to help, because a compiler can't fully unroll a loop of
  unknown length. Mesa's AMD driver unrolls all of these loops without the
  guards. With them it unrolls none, and a hint changes nothing
  ([details](../../native-vulkan/README.md#control-flow-guards)). naga's loop
  counter causes a similar problem on Metal.
- Dawn adds the guards to the loops that the shader's author wrote, and not to
  some that it adds itself later. So Tint could unroll a loop before it adds
  them.

The results here don't prove the cause. A test that does is to run the page
again with Chrome started with
`--disable-dawn-features=vulkan_guard_control_flow_conditions`.

The M5 Max results for Firefox and Safari are in the
[main README](../../README.md#unrolling-in-browsers).
