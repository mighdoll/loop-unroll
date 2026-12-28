GPU: Pixel 8a, arm valhall
Browser: Mozilla/5.0 (Linux; Android 10; K) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/159.0.0.0 Mobile Safari/537.36
Timed with: wall clock

| kernel | loop | unrolled let | unrolled const | speedup | loop p10 to p90 | output |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | 232 | 9.94 | 9.82 | 23.38x | 12.5 | ok |
| array-8 | 432 | 15.6 | 15.2 | 27.71x | 34.8 | ok |
| array-16 | 1081 | 89.5 | 91.2 | 12.08x | 95.0 | ok |
| array-32 | 4554 | 641 | 656 | 7.11x | 193 | ok |
| while-8 | 450 | 15.8 | 15.6 | 28.45x | 41.2 | ok |
| filter-8 | 1168 | 80.1 | 80.5 | 14.59x | 42.2 | ok |
| kuwahara | 1525 | 202 | 197 | 7.56x | 112 | ok |
| noise-8 | 20.5 | 18.1 | 18.3 | 1.13x | 0.798 | ok |

Times are median ms per million threads. The speedup is loop / unrolled let.
