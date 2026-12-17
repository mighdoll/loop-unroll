GPU: iPhone 14 Pro max, apple
Browser: Mozilla/5.0 (iPhone; CPU iPhone OS 27_2_1 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) CriOS/159.0.8154.57 Mobile/15E148 Safari/604.1
Timed with: GPU timestamps

| kernel | loop | unrolled let | unrolled const | speedup | loop p10 to p90 | output |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | 13.6 | 6.27 | 6.14 | 2.17x | 0.0240 | ok |
| array-8 | 24.6 | 10.9 | 11.0 | 2.25x | 0.0463 | ok |
| array-16 | 330 | 20.5 | 20.4 | 16.15x | 3.70 | ok |
| array-32 | 759 | 606 | 734 | 1.25x | 10.3 | ok |
| filter-8 | 303 | 26.8 | 26.7 | 11.33x | 0.788 | ok |
| kuwahara | 964 | 67.7 | 69.3 | 14.25x | 19.5 | ok |
| noise-8 | 15.6 | 12.9 | 12.9 | 1.20x | 0.0388 | ok |

Times are median ms per million threads. The speedup is loop / unrolled let.
