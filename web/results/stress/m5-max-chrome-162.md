GPU: M5 Max, apple metal-3 0x0000 Apple M5 Max
Browser: Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/162.0.0.0 Safari/537.36
Timed with: GPU timestamps

| body | iterations | speedup | loop | unrolled | compile loop | compile unrolled | result |
| --- | --- | --- | --- | --- | --- | --- | --- |
| small-arrays | 8 | 1.0x | 0.101 | 0.0996 | 27 + 2 | 21 + 2 | ok |
| small-arrays | 16 | 4.0x | 0.774 | 0.196 | 18 + 1 | 23 + 1 | ok |
| small-arrays | 32 | 11.9x | 7.16 | 0.599 | 18 + 2 | 43 + 1 | ok |
| small-arrays | 64 | 2.4x | 36.6 | 15.1 | 20 + 3 | 105 + 1 | ok |
| small-arrays | 128 | 1.1x | 78.3 | 74.2 | 27 + 5 | 212 + 1 | ok |
| small-arrays | 256 | 0.9x | 261 | 274 | 46 + 6 | 511 + 5 | ok |
| large | 8 | 1.0x | 1.89 | 1.91 | 17 + 1 | 40 + 1 | ok |
| large | 16 | 1.0x | 3.80 | 3.93 | 17 + 1 | 70 + 1 | ok |
| large | 32 | 0.9x | 7.55 | 8.59 | 18 + 1 | 129 + 1 | ok |
| large | 64 | 0.6x | 15.4 | 25.3 | 17 + 2 | 351 + 2 | ok |
| large | 128 | 0.5x | 30.9 | 63.6 | 18 + 1 | 930 + 5 | ok |
| large | 256 | 0.4x | 64.2 | 150 | 18 + 1 | 2886 + 20 | ok |
| large-arrays | 8 | 1.0x | 2.05 | 2.04 | 42 + 1 | 50 + 1 | ok |
| large-arrays | 16 | 0.9x | 4.20 | 4.55 | 24 + 1 | 108 + 1 | ok |
| large-arrays | 32 | 0.5x | 8.57 | 17.0 | 29 + 1 | 246 + 1 | ok |
| large-arrays | 64 | 0.4x | 35.5 | 79.7 | 25 + 1 | 602 + 4 | ok |
| large-arrays | 128 | 0.3x | 79.6 | 235 | 35 + 1 | 1703 + 17 | ok |
| large-arrays | 256 | 0.4x | 263 | 706 | 52 + 4 | 5863 + 32 | ok |

Run times are median ms per million threads. Compile times are ms to create the
pipeline + ms for a first small dispatch. The speedup is loop / unrolled.
