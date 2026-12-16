# anv-bmg

Driver: Intel open-source Mesa driver Mesa 26.3.2-2

Each cell gives the counted loops left in the machine code (L), the instruction count (i), and the compiler's cycle estimate (c). sel counts select instructions (v_cndmask, sel, or csel). A loop that indexes an array in registers compares the index with each element's position and selects, so it has many. scratch is scratch memory in bytes, ind counts relative register moves (AMD) or indirectly addressed operands (Intel), and spill gives spills and fills. "=l" means the code is identical to the column whose name starts with l, "=u" to unroll, and so on.

| kernel | generator | loop | unroll | dontunroll | let | const |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | tint | 0L 112i 3350c 5 sel | 0L 112i 3350c 5 sel =l | 2L 183i 26801c 74 sel | 0L 112i 3350c 5 sel =l | 0L 112i 3350c 5 sel =l |
| array-4 | naga | 0L 159i 2424c 16 sel | 0L 159i 2424c 16 sel =l | 2L 205i 31455c 79 sel | 0L 112i 3600c 5 sel | 0L 112i 3579c 5 sel |
| array-4 | naga-nobound | 0L 103i 3327c 4 sel | 0L 103i 3327c 4 sel =l | 2L 177i 28239c 76 sel | 0L 103i 3348c 4 sel | 0L 103i 3327c 4 sel =l |
| array-8 | tint | 0L 204i 4330c 9 sel | 0L 204i 4330c 9 sel =l | 2L 337i 37151c 144 sel | 0L 204i 4330c 9 sel =l | 0L 204i 4330c 9 sel =l |
| array-8 | naga | 0L 283i 2588c 28 sel | 0L 283i 2588c 28 sel =l | 2L 359i 42065c 149 sel | 0L 217i 4863c 9 sel | 0L 210i 4658c 9 sel |
| array-8 | naga-nobound | 0L 209i 4702c 8 sel | 0L 209i 4702c 8 sel =l | 2L 331i 38889c 146 sel | 0L 206i 4622c 8 sel | 0L 209i 4702c 8 sel =l |
| array-16 | tint | 0L 386i 4760c 17 sel | 0L 386i 4760c 17 sel =l | 2L 647i 41438c 284 sel | 0L 386i 4760c 17 sel =l | 0L 386i 4760c 17 sel =l |
| array-16 | naga | 0L 531i 2522c 52 sel | 0L 531i 2522c 52 sel =l | 2L 669i 46262c 289 sel | 0L 406i 5423c 17 sel | 0L 410i 5490c 17 sel |
| array-16 | naga-nobound | 0L 412i 5268c 16 sel | 0L 412i 5268c 16 sel =l | 2L 641i 43076c 286 sel | 0L 412i 5272c 16 sel | 0L 412i 5268c 16 sel =l |
| array-32 | tint | 0L 2055i 233275c 33 sel scratch 8192 411 ind spill 201/210 | 0L 2055i 233275c 33 sel scratch 8192 411 ind spill 201/210 =l | 2L 966i 102794c 4 sel scratch 32768 183 ind spill 169/14 | 0L 2055i 233275c 33 sel scratch 8192 411 ind spill 201/210 =l | 0L 2055i 233275c 33 sel scratch 8192 411 ind spill 201/210 =l |
| array-32 | naga | 0L 3739i 64684c 100 sel scratch 8192 939 ind spill 268/671 | 0L 3739i 64684c 100 sel scratch 8192 939 ind spill 268/671 =l | 2L 988i 108458c 9 sel scratch 32768 183 ind spill 169/14 | 0L 2055i 232755c 33 sel scratch 8192 411 ind spill 201/210 | 0L 2965i 348714c 33 sel scratch 8192 601 ind spill 295/306 |
| array-32 | naga-nobound | 0L 1862i 218395c 32 sel scratch 8192 470 ind spill 231/239 | 0L 1862i 218395c 32 sel scratch 8192 470 ind spill 231/239 =l | 2L 960i 104310c 6 sel scratch 32768 183 ind spill 169/14 | 0L 1522i 156897c 32 sel scratch 8192 304 ind spill 149/155 | 0L 1862i 218395c 32 sel scratch 8192 470 ind spill 231/239 =l |
| filter-8 | tint | 0L 465i 52794c 11 sel | 0L 465i 52794c 11 sel =l | 2L 634i 556805c 257 sel | 0L 465i 52794c 11 sel =l | 0L 468i 54451c 11 sel |
| filter-8 | naga | 0L 535i 27354c 30 sel | 0L 535i 27354c 30 sel =l | 2L 651i 589584c 262 sel | 0L 453i 62651c 11 sel | 0L 453i 62651c 11 sel =l |
| filter-8 | naga-nobound | 0L 435i 58587c 9 sel | 0L 435i 58587c 9 sel =l | 2L 616i 571800c 258 sel | 0L 435i 58587c 9 sel =l | 0L 435i 58587c 9 sel =l |
| kuwahara | tint | 0L 612i 32135c 47 sel | 0L 612i 32135c 47 sel =l | 4L 925i 236828c 392 sel | 0L 612i 32135c 47 sel =l | 0L 612i 32135c 47 sel =l |
| kuwahara | naga | 0L 683i 22701c 66 sel | 0L 683i 22701c 66 sel =l | 4L 967i 259867c 403 sel | 0L 610i 25804c 46 sel | 0L 609i 26303c 46 sel |
| kuwahara | naga-nobound | 0L 589i 23721c 43 sel | 0L 589i 23721c 43 sel =l | 4L 907i 246071c 395 sel | 0L 589i 23721c 43 sel =l | 0L 589i 23721c 43 sel =l |
| noise-8 | tint | 0L 542i 13271c 1 sel | 0L 542i 13271c 1 sel =l | 1L 108i 25333c 1 sel | 0L 542i 13271c 1 sel =l | 0L 542i 13271c 1 sel =l |
| noise-8 | naga | 0L 624i 3965c 20 sel | 0L 624i 3965c 20 sel =l | 1L 118i 28020c 2 sel | 0L 542i 13961c 1 sel | 0L 542i 13961c 1 sel =l |
| noise-8 | naga-nobound | 0L 532i 13222c | 0L 532i 13222c =l | 1L 99i 24874c | 0L 532i 13222c =l | 0L 532i 13222c =l |
| array-64 | tint | 2L 1766i 105464c 4 sel scratch 65536 343 ind spill 329/14 | 0L 5629i 1121186c 65 sel scratch 32768 1865 ind spill 909/956 | 2L 1766i 105464c 4 sel scratch 65536 343 ind spill 329/14 =l |  |  |
| array-64 | naga | 2L 1788i 111128c 9 sel scratch 65536 343 ind spill 329/14 | 0L 11378i 129571c 196 sel scratch 32768 3731 ind spill 982/2749 | 2L 1788i 111128c 9 sel scratch 65536 343 ind spill 329/14 =l |  |  |
| array-64 | naga-nobound | 2L 1760i 106980c 6 sel scratch 65536 343 ind spill 329/14 | 0L 5093i 981726c 64 sel scratch 32768 1786 ind spill 881/905 | 2L 1760i 106980c 6 sel scratch 65536 343 ind spill 329/14 =l |  |  |
| array-256 | tint | 2L 6566i 118554c 4 sel scratch 262144 1303 ind spill 1289/14 | 0L 20794i 5554218c 257 sel scratch 131072 8029 ind spill 3984/4045 | 2L 6566i 118554c 4 sel scratch 262144 1303 ind spill 1289/14 =l |  |  |
| array-256 | naga | 2L 6588i 124428c 9 sel scratch 262144 1303 ind spill 1289/14 | 0L 47706i 289615c 772 sel scratch 131072 17633 ind spill 3957/13676 | 2L 6588i 124428c 9 sel scratch 262144 1303 ind spill 1289/14 =l |  |  |
| array-256 | naga-nobound | 2L 6560i 120060c 6 sel scratch 262144 1303 ind spill 1289/14 | 0L 20904i 5428655c 256 sel scratch 131072 8064 ind spill 3996/4068 | 2L 6560i 120060c 6 sel scratch 262144 1303 ind spill 1289/14 =l |  |  |
