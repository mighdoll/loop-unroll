GPU: Pixel 8a, guards off, arm valhall
Browser: Mozilla/5.0 (Linux; Android 10; K) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/159.0.0.0 Mobile Safari/537.36
Timed with: wall clock

| kernel | loop | unrolled let | unrolled const | speedup | loop p10 to p90 | output |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | 9.58 | 9.51 | 9.47 | 1.01x | 0.358 | ok |
| array-8 | 15.4 | 15.7 | 15.8 | 0.98x | 1.05 | ok |
| array-16 | 91.0 | 89.8 | 90.6 | 1.01x | 2.64 | ok |
| array-32 | 490 | 489 | 483 | 1.00x | 15.8 | ok |
| while-8 | 149 | 15.5 | 15.8 | 9.61x | 7.32 | ok |
| filter-8 | 76.3 | 75.3 | 76.0 | 1.01x | 3.57 | ok |
| kuwahara | 185 | 189 | 198 | 0.98x | 11.7 | ok |
| noise-8 | 17.4 | 17.2 | 17.6 | 1.01x | 0.819 | ok |

Times are median ms per million threads. The speedup is loop / unrolled let.
