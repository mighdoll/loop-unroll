GPU: Pixel 8a, guards off, arm valhall
Browser: Mozilla/5.0 (Linux; Android 10; K) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/159.0.0.0 Mobile Safari/537.36
Timed with: wall clock

| kernel | loop | unrolled let | unrolled const | speedup | loop p10 to p90 | output |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | 9.51 | 9.49 | 9.39 | 1.00x | 0.691 | ok |
| array-8 | 15.6 | 15.5 | 15.6 | 1.01x | 0.858 | ok |
| array-16 | 92.7 | 90.7 | 91.1 | 1.02x | 3.20 | ok |
| array-32 | 557 | 550 | 593 | 1.01x | 47.5 | ok |
| while-8 | 157 | 15.7 | 15.3 | 9.97x | 7.45 | ok |
| filter-8 | 76.3 | 74.4 | 76.0 | 1.03x | 4.44 | ok |
| kuwahara | 187 | 185 | 195 | 1.01x | 8.12 | ok |
| noise-8 | 17.9 | 17.5 | 17.4 | 1.02x | 1.13 | ok |

Times are median ms per million threads. The speedup is loop / unrolled let.
