# First probe

This prototype tried unroll hints on one synthetic Metal kernel. `run.sh` reruns
it, and needs only Xcode. `harness/` replaced it for later work. The kernel
accumulates into two small arrays indexed by the loop variable, which is the
pattern that was slow in
[Aras Pranckevicius's post](https://aras-p.info/blog/2026/10/05/Unroll-a-loop-make-shader-10x-faster/).
Three loops index the arrays: one clears them, one accumulates, and one sums.

Median GPU time in ms on an M5 Max with macOS 27.2.1, by number of loop
iterations:

| Variant                                | 8     | 16   | 24   | 32   |
| -------------------------------------- | ----- | ---- | ---- | ---- |
| `for` loop, no hint                    | 0.75  | 6.37 | 32.2 | 70.9 |
| `unroll(full)` on accumulate loop only | 0.75  | 1.52 | 6.99 | 48.3 |
| `unroll(full)` on all three loops      | 0.75  | 1.52 | 2.57 | 4.55 |
| manual, accumulate loop only           | 0.74  | 1.52 | 2.27 | 5.28 |
| manual, all three loops                | 0.76  | 1.50 | 2.53 | 4.34 |
| Tint loop form, no hint                | 0.75  | 6.42 | 30.5 | 71.0 |
| Tint loop form, all hinted             | 0.75  | 1.51 | 2.56 | 4.50 |
| naga loop form, no hint                | 11.7  | 9.61 | 32.5 | 76.0 |
| naga loop form, all hinted             | 11.7  | 9.58 | 35.3 | 73.1 |
| WebKit loop guard, no hint             | 1.25  | 7.68 | 37.4 | 70.4 |
| WebKit loop guard, all hinted          | 1.25  | 2.52 | 4.36 | 8.94 |

- Without a hint, the compiler fully unrolls this loop at 8 iterations but not
  at 12 or more. The loop in the post has 8 iterations and wasn't unrolled, so
  the limit probably depends on the size of the body too.
- `unroll(enable)` produces the same machine code as no hint. Only
  `unroll(full)` helps. `unroll(disable)` is also obeyed, and at 8 iterations it
  is 15x slower.
- Every loop that indexes the array needs the hint. At 32 iterations, hinting
  only the accumulate loop gives 48 ms, and hinting all three gives 4.6 ms.
  Manually unrolling only the accumulate loop gives 5.3 ms, so manual unrolling
  is less sensitive to this.
- naga adds a counter to each loop so that the compiler can't assume an infinite
  loop. With that counter the hint has no effect (the machine code is
  identical), and the compiler no longer unrolls the 8 iteration loop by
  itself. naga's `loop_init` flag does no harm. Real naga output also has a
  second cause that this hand copy missed. See
  [experiments/webgpu](../experiments/webgpu/README.md).
- Tint adds a similar counter only to loops that it can't prove finite, so a
  plain counted loop doesn't get one.
- At 64 iterations every variant is slow (100 ms or more).
- At 32 iterations the slow rows vary by 10 to 20% between runs. The gap there
  between the plain `for` loop and naga's form (70.9 and 76.0 ms) is noise. A
  later run gave 62.9 and 62.7 ms.

The Tint, naga, and WebKit rows use loop forms copied by hand into the probe
kernel. The Tint and naga forms were checked against their output for one small
shader. The WebKit form comes from reading its source.
[experiments/webgpu](../experiments/webgpu/README.md) repeats these rows with
each generator's real output.
