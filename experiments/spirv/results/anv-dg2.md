# anv-dg2

Driver: Intel open-source Mesa driver Mesa 26.3.2-2

Each cell gives the counted loops left in the machine code (L), the instruction count (i), and the compiler's cycle estimate (c). sel counts select instructions (v_cndmask, sel, or csel). A loop that indexes an array in registers compares the index with each element's position and selects, so it has many. scratch is scratch memory in bytes, ind counts relative register moves (AMD) or indirectly addressed operands (Intel), and spill gives spills and fills. "=l" means the code is identical to the column whose name starts with l, "=u" to unroll, and so on.

| kernel | generator | loop | unroll | dontunroll | let | const |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | tint | 0L 114i 4740c 5 sel | 0L 114i 4740c 5 sel =l | 2L 192i 95094c 74 sel | 0L 114i 4740c 5 sel | 0L 114i 4740c 5 sel |
| array-4 | naga | 0L 154i 7434c 12 sel | 0L 154i 7434c 12 sel =l | 2L 213i 95014c 79 sel | 0L 114i 4740c 5 sel | 0L 114i 4740c 5 sel |
| array-4 | naga-nobound | 0L 106i 4576c 4 sel | 0L 106i 4576c 4 sel =l | 2L 187i 97244c 76 sel | 0L 106i 4576c 4 sel | 0L 106i 4576c 4 sel |
| array-8 | tint | 0L 202i 9834c 9 sel | 0L 202i 9834c 9 sel =l | 2L 350i 190012c 144 sel | 0L 202i 9834c 9 sel | 0L 202i 9834c 9 sel |
| array-8 | naga | 0L 270i 11286c 20 sel | 0L 270i 11286c 20 sel =l | 2L 371i 152768c 149 sel | 0L 202i 9438c 9 sel | 0L 202i 9438c 9 sel |
| array-8 | naga-nobound | 0L 194i 9524c 8 sel | 0L 194i 9524c 8 sel =l | 2L 345i 192504c 146 sel | 0L 194i 9524c 8 sel | 0L 194i 9524c 8 sel |
| array-16 | tint | 0L 378i 6882c 17 sel | 0L 378i 6882c 17 sel =l | 2L 658i 302020c 284 sel | 0L 378i 6882c 17 sel | 0L 378i 6880c 17 sel |
| array-16 | naga | 0L 502i 14720c 36 sel | 0L 502i 14720c 36 sel =l | 2L 679i 301210c 289 sel | 0L 378i 6896c 17 sel | 0L 378i 6896c 17 sel |
| array-16 | naga-nobound | 0L 370i 6732c 16 sel | 0L 370i 6732c 16 sel =l | 2L 653i 304336c 286 sel | 0L 370i 6734c 16 sel | 0L 370i 6732c 16 sel |
| array-32 | tint | 0L 2156i 132271c 33 sel scratch 4096 317 ind spill 158/159 | 0L 2156i 132271c 33 sel scratch 4096 317 ind spill 158/159 =l | 2L 616i 130586c 4 sel scratch 16384 183 ind spill 169/14 | 0L 2156i 132271c 33 sel scratch 4096 317 ind spill 158/159 | 0L 2156i 132761c 33 sel scratch 4096 317 ind spill 158/159 |
| array-32 | naga | 0L 2591i 195062c 68 sel scratch 2048 341 ind spill 164/177 | 0L 2591i 195062c 68 sel scratch 2048 341 ind spill 164/177 =l | 2L 638i 118308c 9 sel scratch 16384 183 ind spill 169/14 | 0L 2156i 132385c 33 sel scratch 4096 317 ind spill 158/159 | 0L 2156i 132307c 33 sel scratch 4096 317 ind spill 158/159 |
| array-32 | naga-nobound | 0L 2148i 132459c 32 sel scratch 4096 317 ind spill 158/159 | 0L 2148i 132459c 32 sel scratch 4096 317 ind spill 158/159 =l | 2L 611i 116662c 6 sel scratch 16384 183 ind spill 169/14 | 0L 2148i 132326c 32 sel scratch 4096 317 ind spill 158/159 | 0L 2148i 132455c 32 sel scratch 4096 317 ind spill 158/159 |
| filter-8 | tint | 0L 456i 48654c 11 sel | 0L 456i 48654c 11 sel =l | 2L 656i 2552546c 257 sel | 0L 456i 48654c 11 sel | 0L 456i 48654c 11 sel |
| filter-8 | naga | 0L 522i 95362c 22 sel | 0L 522i 95362c 22 sel =l | 2L 675i 2612552c 262 sel | 0L 454i 49554c 11 sel | 0L 454i 49554c 11 sel |
| filter-8 | naga-nobound | 0L 438i 45642c 9 sel | 0L 438i 45642c 9 sel =l | 2L 641i 2571994c 258 sel | 0L 438i 45642c 9 sel | 0L 438i 45642c 9 sel |
| kuwahara | tint | 0L 742i 149847c 45 sel scratch 1024 26 ind spill 9/17 | 0L 742i 149847c 45 sel scratch 1024 26 ind spill 9/17 =l | 4L 927i 2267056c 390 sel | 0L 742i 149847c 45 sel scratch 1024 26 ind spill 9/17 =l | 0L 742i 149847c 45 sel scratch 1024 26 ind spill 9/17 |
| kuwahara | naga | 0L 673i 175651c 54 sel | 0L 673i 175651c 54 sel =l | 4L 968i 2330376c 399 sel | 0L 729i 147178c 43 sel scratch 1024 25 ind spill 8/17 | 0L 729i 147178c 43 sel scratch 1024 25 ind spill 8/17 |
| kuwahara | naga-nobound | 0L 660i 141099c 41 sel scratch 1024 16 ind spill 5/11 | 0L 660i 141099c 41 sel scratch 1024 16 ind spill 5/11 =l | 4L 912i 2293704c 393 sel | 0L 660i 141099c 41 sel scratch 1024 16 ind spill 5/11 =l | 0L 660i 141099c 41 sel scratch 1024 16 ind spill 5/11 |
| noise-8 | tint | 0L 538i 28448c 1 sel | 0L 538i 28448c 1 sel =l | 1L 110i 39682c 1 sel | 0L 538i 28448c 1 sel =l | 0L 538i 28448c 1 sel =l |
| noise-8 | naga | 0L 612i 30082c 12 sel | 0L 612i 30082c 12 sel =l | 1L 119i 47182c 2 sel | 0L 538i 28144c 1 sel | 0L 538i 28144c 1 sel =l |
| noise-8 | naga-nobound | 0L 530i 27816c | 0L 530i 27816c =l | 1L 102i 39008c | 0L 530i 27816c =l | 0L 530i 27816c =l |
| array-64 | tint | 2L 1096i 134074c 4 sel scratch 32768 343 ind spill 329/14 | 0L 6379i 407257c 65 sel scratch 16384 1097 ind spill 546/551 | 2L 1096i 134074c 4 sel scratch 32768 343 ind spill 329/14 =l |  |  |
| array-64 | naga | 2L 1118i 133486c 9 sel scratch 32768 343 ind spill 329/14 | 0L 7746i 655910c 132 sel scratch 8192 1276 ind spill 620/656 | 2L 1118i 133486c 9 sel scratch 32768 343 ind spill 329/14 =l |  |  |
| array-64 | naga-nobound | 2L 1091i 137746c 6 sel scratch 32768 343 ind spill 329/14 | 0L 6429i 404577c 64 sel scratch 16384 1107 ind spill 549/558 | 2L 1091i 137746c 6 sel scratch 32768 343 ind spill 329/14 =l |  |  |
| array-256 | tint | 2L 3976i 162806c 4 sel scratch 131072 1303 ind spill 1289/14 | 0L 50617i 4328180c 257 sel scratch 65536 9519 ind spill 4440/5079 | 2L 3976i 162806c 4 sel scratch 131072 1303 ind spill 1289/14 =l |  |  |
| array-256 | naga | 2L 4000i 172088c 9 sel scratch 131072 1303 ind spill 1289/14 | 0L 40212i 3504126c 516 sel scratch 65536 7139 ind spill 3446/3693 | 2L 4000i 172088c 9 sel scratch 131072 1303 ind spill 1289/14 =l |  |  |
| array-256 | naga-nobound | 2L 3973i 167850c 6 sel scratch 131072 1303 ind spill 1289/14 | 0L 61868i 4978055c 256 sel scratch 65536 12101 ind spill 4597/7504 | 2L 3973i 167850c 6 sel scratch 131072 1303 ind spill 1289/14 =l |  |  |
