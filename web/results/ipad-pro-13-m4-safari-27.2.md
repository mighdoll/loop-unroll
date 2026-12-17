GPU: iPad Pro 13-inch (M4), apple
Browser: Mozilla/5.0 (iPad; CPU OS 18_7 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/27.2 Mobile/15E148 Safari/604.1
Timed with: GPU timestamps

| kernel | loop | unrolled let | unrolled const | speedup | loop p10 to p90 | output |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | 3.38 | 1.95 | 2.00 | 1.73x | 0.00600 | ok |
| array-8 | 5.92 | 3.65 | 3.74 | 1.62x | 0.00628 | ok |
| array-16 | 43.4 | 9.28 | 9.29 | 4.68x | 0.392 | ok |
| array-32 | 167 | 46.3 | 51.0 | 3.60x | 3.04 | ok |
| filter-8 | 92.5 | 10.4 | 10.4 | 8.90x | 0.105 | ok |
| kuwahara | 319 | 24.5 | 24.6 | 12.99x | 17.2 | ok |
| noise-8 | 5.33 | 4.57 | 4.57 | 1.17x | 0.00256 | ok |

Times are median ms per million threads. The speedup is loop / unrolled let.
