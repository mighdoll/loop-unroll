# rga-gfx1100

Each cell gives the counted loops left in the machine code (L), the instruction count (i), and the VGPRs used (v). sel counts select instructions (v_cndmask, sel, or csel). A loop that indexes an array in registers compares the index with each element's position and selects, so it has many. scratch is scratch memory in bytes, ind counts relative register moves (AMD) or indirectly addressed operands (Intel), and spill gives spills and fills. "=l" means the code is identical to the column whose name starts with l, "=u" to unroll, and so on.

| kernel | generator | loop | unroll | dontunroll | let | const |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | tint | 0L 170i 31v | 0L 170i 31v =l | 2L 246i 33v 68 sel | 0L 130i 31v | 0L 130i 31v =l |
| array-4 | naga | 1L 218i 38v 10 sel | 1L 218i 38v 10 sel =l | 2L 268i 33v 68 sel | 0L 125i 29v | 0L 125i 29v |
| array-4 | naga-nobound | 0L 175i 45v | 0L 175i 45v =l | 2L 250i 33v 68 sel | 0L 140i 29v | 0L 140i 29v |
| array-8 | tint | 0L 299i 51v | 0L 299i 51v =l | 2L 429i 51v 134 sel | 0L 213i 48v | 0L 213i 48v =l |
| array-8 | naga | 1L 372i 74v 10 sel | 1L 372i 74v 10 sel =l | 2L 456i 51v 134 sel | 0L 209i 47v | 0L 212i 47v |
| array-8 | naga-nobound | 0L 339i 50v | 0L 339i 50v =l | 2L 464i 51v 134 sel | 0L 245i 47v | 0L 246i 47v |
| array-16 | tint | 0L 376i 93v | 0L 376i 93v =l | 2L 154i 27v scratch 272 3 ind | 0L 376i 93v | 0L 376i 93v =l |
| array-16 | naga | 1L 1093i 162v scratch 272 1 ind | 1L 1093i 162v scratch 272 1 ind =l | 2L 182i 27v scratch 272 3 ind | 0L 374i 93v | 0L 374i 93v |
| array-16 | naga-nobound | 0L 460i 93v | 0L 460i 93v =l | 2L 173i 43v scratch 272 4 ind | 0L 462i 93v | 0L 462i 93v |
| array-32 | tint | 0L 712i 189v | 0L 712i 189v =l | 2L 202i 43v scratch 528 3 ind | 0L 712i 189v | 0L 712i 189v =l |
| array-32 | naga | 1L 997i 198v scratch 528 1 ind | 1L 997i 198v scratch 528 1 ind =l | 2L 230i 43v scratch 528 3 ind | 0L 710i 189v | 0L 710i 189v |
| array-32 | naga-nobound | 0L 876i 189v | 0L 876i 189v =l | 2L 253i 75v scratch 528 4 ind | 0L 878i 189v | 0L 878i 189v |
| filter-8 | tint | 0L 582i 79v | 0L 582i 79v =l | 2L 755i 81v 200 sel | 0L 468i 83v | 0L 468i 83v =l |
| filter-8 | naga | 1L 670i 109v 14 sel | 1L 670i 109v 14 sel =l | 2L 784i 81v 200 sel | 0L 476i 84v | 0L 476i 84v |
| filter-8 | naga-nobound | 0L 625i 78v | 0L 625i 78v =l | 2L 802i 81v 200 sel | 0L 512i 83v | 0L 512i 83v |
| kuwahara | tint | 0L 1901i 109v 2 sel | 0L 1901i 109v 2 sel =l | 4L 1278i 110v 306 sel | 0L 721i 108v 2 sel | 0L 721i 108v 2 sel =l |
| kuwahara | naga | 0L 2010i 117v 2 sel | 0L 2010i 117v 2 sel =l | 4L 1582i 133v 305 sel | 0L 725i 108v 2 sel | 0L 725i 108v 2 sel |
| kuwahara | naga-nobound | 0L 1914i 160v 2 sel | 0L 1914i 160v 2 sel =l | 4L 1262i 110v 305 sel | 0L 746i 107v 2 sel | 0L 744i 107v 2 sel |
| noise-8 | tint | 0L 524i 47v | 0L 524i 47v =l | 1L 129i 17v | 0L 682i 25v | 0L 682i 25v =l |
| noise-8 | naga | 0L 659i 17v | 0L 659i 17v =l | 1L 146i 17v | 0L 681i 24v | 0L 681i 24v =l |
| noise-8 | naga-nobound | 0L 678i 16v | 0L 678i 16v =l | 1L 121i 17v | 0L 677i 24v | 0L 677i 24v =l |
| array-64 | tint | 0L 2636i 256v scratch 608 | 0L 2636i 256v scratch 608 =l | 2L 196i 11v scratch 1296 |  |  |
| array-64 | naga | 1L 2095i 256v scratch 1584 | 2L 614i 11v scratch 1296 | 2L 212i 11v scratch 1296 |  |  |
| array-64 | naga-nobound | 0L 3070i 256v scratch 576 | 0L 3070i 256v scratch 576 =l | 2L 183i 11v scratch 1296 |  |  |
| array-256 | tint | 0L 14711i 256v scratch 4944 | 0L 14711i 256v scratch 4944 =l | 2L 451i 11v scratch 5136 |  |  |
| array-256 | naga | 2L 564i 11v scratch 5136 | 2L 696i 11v scratch 5136 | 2L 467i 11v scratch 5136 |  |  |
| array-256 | naga-nobound | 2L 563i 45v scratch 5136 | 2L 3360i 49v scratch 5136 | 2L 438i 11v scratch 5136 |  |  |
