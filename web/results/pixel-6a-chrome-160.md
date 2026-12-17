GPU: arm valhall
Browser: Mozilla/5.0 (Linux; Android 10; K) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/160.0.0.0 Mobile Safari/537.36
Timed with: GPU timestamps

| kernel | loop | unrolled let | unrolled const | speedup | loop p10 to p90 | output |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | 249 | 8.94 | 9.02 | 27.82x | 14.8 | ok |
| array-8 | 744 | 13.7 | 13.5 | 54.21x | 20.0 | ok |
| array-16 | 2908 | 157 | 200 | 18.54x | 88.0 | ok |
| array-32 | 2800 | 2693 | 2852 | 1.04x | 128 | ok |
| filter-8 | 2701 | 152 | 152 | 17.77x | 99.6 | ok |
| kuwahara | 2272 | 287 | 356 | 7.91x | 67.8 | ok |
| noise-8 | 19.1 | 17.6 | 17.6 | 1.09x | 0.269 | ok |

Times are median ms per million threads. The speedup is loop / unrolled let.
