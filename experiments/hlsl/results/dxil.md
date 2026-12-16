DXC: `libdxcompiler.so: 1.10(5607-b6a4228f)(1.10.2611.19)`

## Loops left / arrays in memory / instructions

### Tint's HLSL, compiled with Dawn's arguments

| Kernel | loops | as generated | `[unroll]` | `[unroll(n)]` | `[loop]` | `let` | `const` |
| --- | --- | --- | --- | --- | --- | --- | --- |
| array-4 | 3 (2 counted) | 2 / 5 / 217 | 1 / 0 / 199 | 1 / 0 / 199 | 3 / 5 / 189 | 1 / 0 / 199 | 1 / 0 / 199 |
| array-8 | 3 (2 counted) | 3 / 5 / 229 | 1 / 0 / 355 | 1 / 0 / 355 | 3 / 5 / 229 | 1 / 0 / 355 | 1 / 0 / 355 |
| array-16 | 3 (2 counted) | 3 / 5 / 309 | 1 / 0 / 667 | 1 / 0 / 667 | 3 / 5 / 309 | 1 / 0 / 667 | 1 / 0 / 667 |
| array-32 | 3 (2 counted) | 3 / 5 / 469 | 1 / 0 / 1291 | 1 / 0 / 1291 | 3 / 5 / 469 | 1 / 0 / 1291 | 1 / 0 / 1291 |
| filter-8 | 4 (2 counted) | 4 / 10 / 503 | 2 / 0 / 822 | 2 / 0 / 822 | 4 / 10 / 503 | 2 / 0 / 822 | 2 / 0 / 822 |
| kuwahara | 6 (4 counted) | 5 / 10 / 679 | 2 / 0 / 1094 | 2 / 0 / 1094 | 6 / 10 / 682 | 2 / 0 / 1094 | 2 / 0 / 1094 |
| noise-8 | 2 (1 counted) | 2 / 0 / 124 | 1 / 0 / 622 | 1 / 0 / 622 | 2 / 0 / 124 | 1 / 0 / 622 | 1 / 0 / 622 |

### naga's HLSL, compiled with wgpu's arguments

| Kernel | loops | as generated | `[unroll]` | `[unroll(n)]` | `[loop]` | `let` | `const` |
| --- | --- | --- | --- | --- | --- | --- | --- |
| array-4 | 3 (2 counted) | 3 / 5 / 216 | 3 / 5 / 216 | 3 / 5 / 216 | 3 / 5 / 216 | 1 / 0 / 191 | 1 / 0 / 191 |
| array-8 | 3 (2 counted) | 3 / 5 / 256 | 3 / 5 / 256 | 3 / 5 / 256 | 3 / 5 / 256 | 1 / 0 / 347 | 1 / 0 / 347 |
| array-16 | 3 (2 counted) | 3 / 5 / 336 | 3 / 5 / 336 | 3 / 5 / 336 | 3 / 5 / 336 | 1 / 0 / 659 | 1 / 0 / 659 |
| array-32 | 3 (2 counted) | 3 / 5 / 496 | 3 / 5 / 496 | 3 / 5 / 496 | 3 / 5 / 496 | 1 / 0 / 1283 | 1 / 0 / 1283 |
| filter-8 | 4 (2 counted) | 4 / 10 / 527 | 4 / 10 / 527 | 4 / 10 / 527 | 4 / 10 / 527 | 2 / 0 / 817 | 2 / 0 / 817 |
| kuwahara | 6 (4 counted) | 6 / 10 / 716 | 6 / 10 / 716 | 6 / 10 / 716 | 6 / 10 / 716 | 2 / 0 / 1077 | 2 / 0 / 1077 |
| noise-8 | 2 (1 counted) | 2 / 0 / 127 | 2 / 0 / 127 | 2 / 0 / 127 | 2 / 0 / 127 | 1 / 0 / 556 | 1 / 0 / 556 |

## Counted loops that DXC unrolled without a hint

| Kernel | Tint, Dawn | naga, wgpu | naga without counter |
| --- | --- | --- | --- |
| array-4 | 1 of 2 | 0 of 2 | 1 of 2 |
| array-8 | 0 of 2 | 0 of 2 | 0 of 2 |
| array-16 | 0 of 2 | 0 of 2 | 0 of 2 |
| array-32 | 0 of 2 | 0 of 2 | 0 of 2 |
| filter-8 | 0 of 2 | 0 of 2 | 0 of 2 |
| kuwahara | 1 of 4 | 0 of 4 | 1 of 4 |
| noise-8 | 0 of 1 | 0 of 1 | 0 of 1 |

## Hints on rewritten naga loops

| Loop counter | Exit test | `loop_init` flag | `[unroll]` | `[unroll(n)]` |
| --- | --- | --- | --- | --- |
| yes | copy | yes | no effect (7) | no effect (7) |
| yes | copy | no | no effect (7) | no effect (7) |
| yes | direct | yes | compile error (7) | unrolled (7) |
| yes | direct | no | compile error (7) | unrolled (7) |
| no | copy | yes | no effect (7) | no effect (7) |
| no | copy | no | no effect (7) | no effect (7) |
| no | direct | yes | not unrolled, code changed, DXIL keeps unroll.full (7) | not unrolled, code changed, DXIL keeps unroll.disable (7) |
| no | direct | no | unrolled (7) | unrolled (7) |

## Hinted against unrolled in WGSL

| Kernel | Tint, Dawn: `[unroll]` | Tint, fast math: `[unroll]` | naga, exit test direct: `[unroll(n)]` | naga, all three rewritten: `[unroll]` |
| --- | --- | --- | --- | --- |
| array-4 | identical | identical | identical | identical |
| array-8 | identical | identical | identical | identical |
| array-16 | identical | identical | identical | identical |
| array-32 | identical | identical | identical | identical |
| filter-8 | identical | identical | identical | same instructions, reordered |
| kuwahara | same instructions, reordered | same instructions, reordered | same instructions, reordered | same instructions, reordered |
| noise-8 | identical | identical | identical | identical |

## Arrays in memory

Every result with an `alloca` also indexes it dynamically.
