# Results from the test page

Each file here is the text that [the test page](../README.md) gave on one
device, unchanged. To add a result, save the text as
`<device>-<browser>-<version>.md` and add a column to the table.

These are the speedups from unrolling in WGSL with `let`.

| Kernel | [Arm phone, Chrome 160](arm-valhall-chrome-160.md) | [iPhone 14 Pro Max, Chrome 159](iphone-14-pro-max-chrome-159.md) | [iPad Pro M4, Safari 27.2](ipad-pro-13-m4-safari-27.2.md) | M5 Max, Chrome 159 |
| --- | ---: | ---: | ---: | ---: |
| `array-4` | 27.8x | 2.2x | 1.7x | 1.0x |
| `array-8` | 54.2x | 2.3x | 1.6x | 1.0x |
| `array-16` | 18.5x | 16.2x | 4.7x | 4.2x |
| `array-32` | 1.0x | 1.3x | 3.6x | 13.4x |
| `filter-8` | 17.8x | 11.3x | 8.9x | 8.1x |
| `kuwahara` | 7.9x | 14.3x | 13.0x | 11.0x |
| `noise-8` | 1.1x | 1.2x | 1.2x | 1.1x |

- The Arm phone is probably a Pixel 6a. The page reports only "arm valhall",
  which is the GPU's architecture.
- Chrome on an iPhone uses Safari's engine, so the iPhone result is for WebKit.
- Some version numbers in the browser lines aren't real. Chrome always reports
  Android 10, and Safari on the iPad reports iPadOS 18.
- On the phones, unrolling 32 iterations gains little. The unrolled version of
  `array-32` takes 17 times as long as that of `array-16` on the Arm phone, and
  30 times as long on the iPhone, for twice the iterations. The likely cause is
  that its arrays no longer fit in registers.

The M5 Max results for Firefox and Safari are in the
[main README](../../README.md#unrolling-in-browsers).
