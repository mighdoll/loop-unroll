GPU: RTX 4060 Laptop GPU
Browser: Mozilla/5.0 (Windows NT 10.0; Win64; x64; rv:162.0) Gecko/20100101 Firefox/162.0
Timed with: GPU timestamps

| kernel | loop | unrolled let | unrolled const | speedup | loop p10 to p90 | output |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | 5.17 | 0.968 | 0.930 | 5.34x | 35.6 | ok |
| array-8 | 16.7 | 1.42 | 1.38 | 11.75x | 0.0335 | ok |
| array-16 | 47.6 | 2.35 | 2.22 | 20.27x | 144 | ok |
| array-32 | 110 | 4.12 | 4.12 | 26.62x | 179 | ok |
| filter-8 | 46.2 | 3.52 | 3.53 | 13.12x | 127 | ok |
| kuwahara | 96.9 | 8.01 | 8.01 | 12.10x | 62.6 | ok |
| noise-8 | 2.10 | 1.77 | 1.77 | 1.19x | 0.00293 | ok |

Times are median ms per million threads. The speedup is loop / unrolled let.
