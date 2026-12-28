GPU: Pixel 8a, arm valhall
Browser: Mozilla/5.0 (Linux; Android 10; K) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/159.0.0.0 Mobile Safari/537.36
Timed with: wall clock

| body | iterations | speedup | loop | unrolled | compile loop | compile unrolled | result |
| --- | --- | --- | --- | --- | --- | --- | --- |
| small-arrays | 8 | 30.2x | 69.8 | 2.31 | 36 + 4 | 23 + 4 | ok |
| small-arrays | 16 | 9.6x | 117 | 12.2 | 35 + 24 | 67 + 11 | ok |
| small-arrays | 32 | 10.2x | 657 | 64.5 | 35 + 25 | 104 + 6 | ok |
| small-arrays | 64 | 1.8x | 1579 | 861 | 42 + 40 | 224 + 15 | ok |
| small-arrays | 128 | 1.4x | 3174 | 2271 | 60 + 50 | 551 + 15 | ok |
| small-arrays | 256 | 1.1x | 6689 | 5856 | 138 + 148 | 1379 + 23 | ok |
| large | 8 | 1.0x | 36.6 | 37.0 | 35 + 10 | 77 + 4 | ok |
| large | 16 | 1.0x | 75.2 | 76.6 | 31 + 6 | 159 + 6 | ok |
| large | 32 | 0.8x | 147 | 183 | 35 + 9 | 527 + 9 | ok |
| large | 64 | 0.3x | 285 | 1097 | 44 + 9 | 1516 + 14 | ok |
| large | 128 | 0.2x | 560 | 2363 | 37 + 9 | 4239 + 25 | ok |
| large | 256 | 0.3x | 1178 | 4671 | 32 + 13 | 14206 + 45 | ok |
| large-arrays | 8 | 1.3x | 59.1 | 46.5 | 46 + 10 | 98 + 8 | ok |
| large-arrays | 16 | 0.9x | 127 | 134 | 41 + 8 | 234 + 7 | ok |
| large-arrays | 32 | 0.9x | 734 | 862 | 43 + 5 | 989 + 29 | ok |
| large-arrays | 64 | 0.7x | 1587 | 2218 | 50 + 6 | 2869 + 31 | ok |
| large-arrays | 128 | 0.9x | 3371 | 3606 | 78 + 7 | 4742 + 38 | ok |
| large-arrays | 256 | 0.8x | 6470 | 8130 | 174 + 16 | 21531 + 518 | ok |

Run times are median ms per million threads. Compile times are ms to create the
pipeline + ms for a first small dispatch. The speedup is loop / unrolled.
