# anv-tgl

Driver: Intel open-source Mesa driver Mesa 26.3.2-2

Each cell gives the counted loops left in the machine code (L), the instruction count (i), and the compiler's cycle estimate (c). sel counts select instructions (v_cndmask, sel, or csel). A loop that indexes an array in registers compares the index with each element's position and selects, so it has many. scratch is scratch memory in bytes, ind counts relative register moves (AMD) or indirectly addressed operands (Intel), and spill gives spills and fills. "=l" means the code is identical to the column whose name starts with l, "=u" to unroll, and so on.

| kernel | generator | loop | unroll | dontunroll | let | const |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | tint | 0L 121i 4364c 5 sel | 0L 121i 4364c 5 sel =l | 2L 199i 94808c 74 sel | 0L 121i 4364c 5 sel | 0L 121i 4364c 5 sel |
| array-4 | naga | 0L 161i 7192c 12 sel | 0L 161i 7192c 12 sel =l | 2L 220i 94668c 79 sel | 0L 121i 4456c 5 sel | 0L 121i 4456c 5 sel |
| array-4 | naga-nobound | 0L 113i 4350c 4 sel | 0L 113i 4350c 4 sel =l | 2L 194i 97460c 76 sel | 0L 113i 4350c 4 sel | 0L 113i 4350c 4 sel |
| array-8 | tint | 0L 209i 10342c 9 sel | 0L 209i 10342c 9 sel =l | 2L 357i 189266c 144 sel | 0L 209i 10342c 9 sel | 0L 209i 10342c 9 sel |
| array-8 | naga | 0L 277i 11066c 20 sel | 0L 277i 11066c 20 sel =l | 2L 377i 152734c 149 sel | 0L 209i 9952c 9 sel | 0L 209i 9952c 9 sel |
| array-8 | naga-nobound | 0L 201i 9530c 8 sel | 0L 201i 9530c 8 sel =l | 2L 352i 191998c 146 sel | 0L 201i 9530c 8 sel | 0L 201i 9530c 8 sel |
| array-16 | tint | 0L 384i 6528c 17 sel | 0L 384i 6528c 17 sel =l | 2L 664i 301122c 284 sel | 0L 384i 6528c 17 sel | 0L 384i 6528c 17 sel |
| array-16 | naga | 0L 508i 14724c 36 sel | 0L 508i 14724c 36 sel =l | 2L 685i 302716c 289 sel | 0L 384i 6554c 17 sel | 0L 384i 6554c 17 sel |
| array-16 | naga-nobound | 0L 376i 6328c 16 sel | 0L 376i 6328c 16 sel =l | 2L 659i 303422c 286 sel | 0L 376i 6328c 16 sel | 0L 376i 6328c 16 sel |
| array-32 | tint | 0L 2321i 137754c 33 sel scratch 4096 spill 158/159 | 0L 2321i 137754c 33 sel scratch 4096 spill 158/159 =l | 2L 1156i 138140c 4 sel scratch 16384 spill 169/14 | 0L 2321i 137754c 33 sel scratch 4096 spill 158/159 | 0L 2331i 139793c 33 sel scratch 4096 spill 159/160 |
| array-32 | naga | 0L 2847i 204614c 68 sel scratch 2048 spill 156/219 | 0L 2847i 204614c 68 sel scratch 2048 spill 156/219 =l | 2L 1177i 136120c 9 sel scratch 16384 spill 169/14 | 0L 2326i 137866c 33 sel scratch 4096 spill 159/159 | 0L 2326i 137945c 33 sel scratch 4096 spill 159/159 |
| array-32 | naga-nobound | 0L 2318i 137719c 32 sel scratch 4096 spill 159/159 | 0L 2318i 137719c 32 sel scratch 4096 spill 159/159 =l | 2L 1150i 131998c 6 sel scratch 16384 spill 169/14 | 0L 2318i 138386c 32 sel scratch 4096 spill 159/159 | 0L 2318i 137781c 32 sel scratch 4096 spill 159/159 |
| filter-8 | tint | 0L 461i 47272c 11 sel | 0L 461i 47272c 11 sel =l | 2L 661i 2548750c 257 sel | 0L 461i 47272c 11 sel | 0L 461i 47272c 11 sel |
| filter-8 | naga | 0L 527i 94360c 22 sel | 0L 527i 94360c 22 sel =l | 2L 680i 2607402c 262 sel | 0L 459i 49652c 11 sel | 0L 459i 49652c 11 sel |
| filter-8 | naga-nobound | 0L 443i 45747c 9 sel | 0L 443i 45747c 9 sel =l | 2L 646i 2563092c 258 sel | 0L 443i 45747c 9 sel | 0L 443i 45747c 9 sel |
| kuwahara | tint | 0L 798i 148935c 45 sel scratch 1024 spill 9/28 | 0L 798i 148935c 45 sel scratch 1024 spill 9/28 =l | 4L 933i 2263568c 390 sel | 0L 798i 148935c 45 sel scratch 1024 spill 9/28 =l | 0L 798i 148935c 45 sel scratch 1024 spill 9/28 |
| kuwahara | naga | 0L 679i 176387c 54 sel | 0L 679i 176387c 54 sel =l | 4L 989i 2330000c 399 sel scratch 1024 spill 1/2 | 0L 787i 149051c 43 sel scratch 1024 spill 9/27 | 0L 787i 149051c 43 sel scratch 1024 spill 9/27 |
| kuwahara | naga-nobound | 0L 686i 142656c 41 sel scratch 1024 spill 5/14 | 0L 686i 142656c 41 sel scratch 1024 spill 5/14 =l | 4L 918i 2293318c 393 sel | 0L 686i 142656c 41 sel scratch 1024 spill 5/14 =l | 0L 686i 142656c 41 sel scratch 1024 spill 5/14 |
| noise-8 | tint | 0L 544i 28156c 1 sel | 0L 544i 28156c 1 sel =l | 1L 116i 38600c 1 sel | 0L 544i 28156c 1 sel =l | 0L 544i 28156c 1 sel =l |
| noise-8 | naga | 0L 618i 29582c 12 sel | 0L 618i 29582c 12 sel =l | 1L 125i 45862c 2 sel | 0L 544i 27690c 1 sel | 0L 544i 27690c 1 sel =l |
| noise-8 | naga-nobound | 0L 536i 27808c | 0L 536i 27808c =l | 1L 108i 38308c | 0L 536i 27808c =l | 0L 536i 27808c =l |
| array-64 | tint | 2L 2116i 127978c 4 sel scratch 32768 spill 329/14 | 0L 6965i 408757c 65 sel scratch 16384 spill 547/558 | 2L 2116i 127978c 4 sel scratch 32768 spill 329/14 =l |  |  |
| array-64 | naga | 2L 2137i 152340c 9 sel scratch 32768 spill 329/14 | 0L 8835i 676096c 132 sel scratch 8192 spill 622/765 | 2L 2137i 152340c 9 sel scratch 32768 spill 329/14 =l |  |  |
| array-64 | naga-nobound | 2L 2110i 138842c 6 sel scratch 32768 spill 329/14 | 0L 7097i 436331c 64 sel scratch 16384 spill 550/583 | 2L 2110i 138842c 6 sel scratch 32768 spill 329/14 =l |  |  |
| array-256 | tint | 2L 7876i 164334c 4 sel scratch 131072 spill 1289/14 | 0L 80809i 5169008c 257 sel scratch 65536 spill 4606/10423 | 2L 7876i 164334c 4 sel scratch 131072 spill 1289/14 =l |  |  |
| array-256 | naga | 2L 7897i 182424c 9 sel scratch 131072 spill 1289/14 | 0L 46568i 3474990c 516 sel scratch 65536 spill 3478/4342 | 2L 7897i 182424c 9 sel scratch 131072 spill 1289/14 =l |  |  |
| array-256 | naga-nobound | 2L 7870i 168082c 6 sel scratch 131072 spill 1289/14 | 0L 64156i 4510729c 256 sel scratch 65536 spill 4441/7259 | 2L 7870i 168082c 6 sel scratch 131072 spill 1289/14 =l |  |  |
