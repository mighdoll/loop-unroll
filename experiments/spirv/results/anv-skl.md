# anv-skl

Driver: Intel open-source Mesa driver Mesa 26.3.2-2

Each cell gives the counted loops left in the machine code (L), the instruction count (i), and the compiler's cycle estimate (c). sel counts select instructions (v_cndmask, sel, or csel). A loop that indexes an array in registers compares the index with each element's position and selects, so it has many. scratch is scratch memory in bytes, ind counts relative register moves (AMD) or indirectly addressed operands (Intel), and spill gives spills and fills. "=l" means the code is identical to the column whose name starts with l, "=u" to unroll, and so on.

| kernel | generator | loop | unroll | dontunroll | let | const |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | tint | 0L 121i 4442c 5 sel | 0L 121i 4442c 5 sel =l | 2L 203i 88512c 74 sel | 0L 121i 4442c 5 sel | 0L 121i 4442c 5 sel |
| array-4 | naga | 0L 162i 6848c 12 sel | 0L 162i 6848c 12 sel =l | 2L 224i 88812c 79 sel | 0L 121i 4402c 5 sel | 0L 121i 4402c 5 sel |
| array-4 | naga-nobound | 0L 112i 4266c 4 sel | 0L 112i 4266c 4 sel =l | 2L 197i 90822c 76 sel | 0L 112i 4266c 4 sel | 0L 112i 4266c 4 sel |
| array-8 | tint | 0L 209i 9650c 9 sel | 0L 209i 9650c 9 sel =l | 2L 370i 140952c 144 sel | 0L 209i 9650c 9 sel | 0L 209i 9650c 9 sel |
| array-8 | naga | 0L 278i 10396c 20 sel | 0L 278i 10396c 20 sel =l | 2L 391i 141142c 149 sel | 0L 209i 9312c 9 sel | 0L 209i 9312c 9 sel |
| array-8 | naga-nobound | 0L 200i 8834c 8 sel | 0L 200i 8834c 8 sel =l | 2L 366i 180024c 146 sel | 0L 200i 8834c 8 sel | 0L 200i 8834c 8 sel |
| array-16 | tint | 0L 384i 6450c 17 sel | 0L 384i 6450c 17 sel =l | 2L 698i 278792c 284 sel | 0L 384i 6450c 17 sel | 0L 384i 6450c 17 sel |
| array-16 | naga | 0L 509i 13262c 36 sel | 0L 509i 13262c 36 sel =l | 2L 719i 278382c 289 sel | 0L 384i 6316c 17 sel | 0L 384i 6316c 17 sel |
| array-16 | naga-nobound | 0L 375i 6264c 16 sel | 0L 375i 6264c 16 sel =l | 2L 693i 280768c 286 sel | 0L 375i 6264c 16 sel | 0L 375i 6264c 16 sel |
| array-32 | tint | 0L 2321i 129072c 33 sel scratch 4096 spill 158/159 | 0L 2321i 129072c 33 sel scratch 4096 spill 158/159 =l | 2L 1156i 114258c 4 sel scratch 16384 spill 169/14 | 0L 2321i 129072c 33 sel scratch 4096 spill 158/159 | 0L 2331i 130500c 33 sel scratch 4096 spill 159/160 |
| array-32 | naga | 0L 2848i 191222c 68 sel scratch 2048 spill 156/219 | 0L 2848i 191222c 68 sel scratch 2048 spill 156/219 =l | 2L 1177i 120142c 9 sel scratch 16384 spill 169/14 | 0L 2326i 128926c 33 sel scratch 4096 spill 159/159 | 0L 2326i 128676c 33 sel scratch 4096 spill 159/159 |
| array-32 | naga-nobound | 0L 2317i 128695c 32 sel scratch 4096 spill 159/159 | 0L 2317i 128695c 32 sel scratch 4096 spill 159/159 =l | 2L 1149i 114420c 6 sel scratch 16384 spill 169/14 | 0L 2317i 129126c 32 sel scratch 4096 spill 159/159 | 0L 2317i 128898c 32 sel scratch 4096 spill 159/159 |
| filter-8 | tint | 0L 462i 46064c 11 sel | 0L 462i 46064c 11 sel =l | 2L 681i 2327384c 257 sel | 0L 462i 46064c 11 sel | 0L 462i 46064c 11 sel |
| filter-8 | naga | 0L 529i 88592c 22 sel | 0L 529i 88592c 22 sel =l | 2L 700i 2379636c 262 sel | 0L 460i 49488c 11 sel | 0L 460i 49488c 11 sel |
| filter-8 | naga-nobound | 0L 443i 44738c 9 sel | 0L 443i 44738c 9 sel =l | 2L 666i 2341758c 258 sel | 0L 443i 44738c 9 sel | 0L 443i 44738c 9 sel |
| kuwahara | tint | 0L 791i 218024c 45 sel scratch 1024 spill 9/28 | 0L 791i 218024c 45 sel scratch 1024 spill 9/28 =l | 4L 964i 2093218c 390 sel | 0L 791i 218024c 45 sel scratch 1024 spill 9/28 =l | 0L 791i 218024c 45 sel scratch 1024 spill 9/28 |
| kuwahara | naga | 0L 674i 168151c 54 sel | 0L 674i 168151c 54 sel =l | 4L 1020i 2150474c 399 sel scratch 1024 spill 1/2 | 0L 780i 143394c 43 sel scratch 1024 spill 9/27 | 0L 780i 143394c 43 sel scratch 1024 spill 9/27 |
| kuwahara | naga-nobound | 0L 679i 134440c 41 sel scratch 1024 spill 5/14 | 0L 679i 134440c 41 sel scratch 1024 spill 5/14 =l | 4L 949i 2117760c 393 sel | 0L 679i 134440c 41 sel scratch 1024 spill 5/14 =l | 0L 679i 134440c 41 sel scratch 1024 spill 5/14 =l |
| noise-8 | tint | 0L 521i 26206c 1 sel | 0L 521i 26206c 1 sel =l | 1L 114i 37088c 1 sel | 0L 521i 26206c 1 sel =l | 0L 521i 26206c 1 sel =l |
| noise-8 | naga | 0L 596i 29192c 12 sel | 0L 596i 29192c 12 sel =l | 1L 123i 42972c 2 sel | 0L 521i 26622c 1 sel | 0L 521i 26622c 1 sel =l |
| noise-8 | naga-nobound | 0L 512i 25676c | 0L 512i 25676c =l | 1L 105i 36474c | 0L 512i 25676c =l | 0L 512i 25676c =l |
| array-64 | tint | 2L 2116i 119684c 4 sel scratch 32768 spill 329/14 | 0L 6965i 391537c 65 sel scratch 16384 spill 547/558 | 2L 2116i 119684c 4 sel scratch 32768 spill 329/14 =l |  |  |
| array-64 | naga | 2L 2137i 127086c 9 sel scratch 32768 spill 329/14 | 0L 8836i 641722c 132 sel scratch 8192 spill 622/765 | 2L 2137i 127086c 9 sel scratch 32768 spill 329/14 =l |  |  |
| array-64 | naga-nobound | 2L 2109i 116222c 6 sel scratch 32768 spill 329/14 | 0L 7096i 414041c 64 sel scratch 16384 spill 550/583 | 2L 2109i 116222c 6 sel scratch 32768 spill 329/14 =l |  |  |
| array-256 | tint | 2L 7876i 158924c 4 sel scratch 131072 spill 1289/14 | 0L 80819i 5003516c 257 sel scratch 65536 spill 4607/10424 | 2L 7876i 158924c 4 sel scratch 131072 spill 1289/14 =l |  |  |
| array-256 | naga | 2L 7897i 168796c 9 sel scratch 131072 spill 1289/14 | 0L 46854i 3317774c 516 sel scratch 65536 spill 3446/4431 | 2L 7897i 168796c 9 sel scratch 131072 spill 1289/14 =l |  |  |
| array-256 | naga-nobound | 2L 7869i 153694c 6 sel scratch 131072 spill 1289/14 | 0L 64155i 4372415c 256 sel scratch 65536 spill 4441/7259 | 2L 7869i 153694c 6 sel scratch 131072 spill 1289/14 =l |  |  |
