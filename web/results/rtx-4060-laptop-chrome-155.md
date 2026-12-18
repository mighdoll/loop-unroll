GPU: nvidia lovelace
Browser: Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/155.0.0.0 Safari/537.36
Timed with: GPU timestamps

| kernel | loop | unrolled let | unrolled const | speedup | loop p10 to p90 | output |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | 0.961 | 0.992 | 1.00 | 0.97x | 0.156 | ok |
| array-8 | 1.66 | 1.70 | 1.70 | 0.98x | 0.0104 | ok |
| array-16 | 3.09 | 3.14 | 3.14 | 0.99x | 0.0156 | ok |
| array-32 | 5.99 | 6.24 | 6.23 | 0.96x | 0.0389 | ok |
| filter-8 | 3.84 | 3.91 | 3.97 | 0.98x | 0.0313 | ok |
| kuwahara | 8.00 | 8.88 | 8.81 | 0.90x | 0.0625 | ok |
| noise-8 | 1.99 | 1.90 | 1.90 | 1.05x | 0.0104 | ok |

Times are median ms per million threads. The speedup is loop / unrolled let.
