# rga-gfx1201

Each cell gives the counted loops left in the machine code (L), the instruction count (i), and the VGPRs used (v). sel counts select instructions (v_cndmask, sel, or csel). A loop that indexes an array in registers compares the index with each element's position and selects, so it has many. scratch is scratch memory in bytes, ind counts relative register moves (AMD) or indirectly addressed operands (Intel), and spill gives spills and fills. "=l" means the code is identical to the column whose name starts with l, "=u" to unroll, and so on.

| kernel | generator | loop | unroll | dontunroll | let | const |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | tint | 0L 171i 31v | 0L 171i 31v =l | 2L 243i 33v 68 sel | 0L 128i 31v | 0L 128i 31v =l |
| array-4 | naga | 1L 218i 38v 10 sel | 1L 218i 38v 10 sel =l | 2L 268i 33v 68 sel | 0L 125i 29v | 0L 125i 29v |
| array-4 | naga-nobound | 0L 176i 45v | 0L 176i 45v =l | 2L 252i 33v 68 sel | 0L 141i 29v | 0L 141i 29v |
| array-8 | tint | 0L 298i 51v | 0L 298i 51v =l | 2L 447i 51v 134 sel | 0L 214i 48v | 0L 214i 48v =l |
| array-8 | naga | 1L 367i 74v 10 sel | 1L 367i 74v 10 sel =l | 2L 475i 51v 134 sel | 0L 210i 47v | 0L 209i 47v |
| array-8 | naga-nobound | 0L 338i 50v | 0L 338i 50v =l | 2L 479i 51v 134 sel | 0L 246i 47v | 0L 247i 47v |
| array-16 | tint | 0L 378i 93v | 0L 378i 93v =l | 2L 154i 27v scratch 272 3 ind | 0L 377i 93v | 0L 377i 93v =l |
| array-16 | naga | 1L 1102i 162v scratch 272 1 ind | 1L 1102i 162v scratch 272 1 ind =l | 2L 176i 27v scratch 272 3 ind | 0L 376i 93v | 0L 378i 93v |
| array-16 | naga-nobound | 0L 459i 93v | 0L 459i 93v =l | 2L 180i 43v scratch 272 4 ind | 0L 460i 93v | 0L 460i 93v |
| array-32 | tint | 0L 728i 189v | 0L 728i 189v =l | 2L 198i 43v scratch 528 3 ind | 0L 714i 189v | 0L 714i 189v =l |
| array-32 | naga | 1L 1025i 198v scratch 528 1 ind | 1L 1025i 198v scratch 528 1 ind =l | 2L 223i 43v scratch 528 3 ind | 0L 713i 189v | 0L 715i 189v |
| array-32 | naga-nobound | 0L 875i 189v | 0L 875i 189v =l | 2L 260i 75v scratch 528 4 ind | 0L 876i 189v | 0L 876i 189v |
| filter-8 | tint | 0L 627i 67v | 0L 627i 67v =l | 2L 828i 63v 166 sel | 0L 499i 63v | 0L 499i 63v =l |
| filter-8 | naga | 1L 723i 99v 12 sel | 1L 723i 99v 12 sel =l | 2L 861i 63v 166 sel | 0L 509i 59v | 0L 509i 59v |
| filter-8 | naga-nobound | 0L 656i 66v | 0L 656i 66v =l | 2L 858i 63v 166 sel | 0L 532i 59v | 0L 532i 59v |
| kuwahara | tint | 0L 1870i 107v 2 sel | 0L 1870i 107v 2 sel =l | 4L 1304i 110v 304 sel | 0L 732i 105v 2 sel | 0L 732i 105v 2 sel =l |
| kuwahara | naga | 0L 1971i 119v 2 sel | 0L 1971i 119v 2 sel =l | 4L 1617i 132v 302 sel | 0L 744i 105v 2 sel | 0L 744i 105v 2 sel |
| kuwahara | naga-nobound | 0L 1897i 106v 2 sel | 0L 1897i 106v 2 sel =l | 4L 1289i 110v 303 sel | 0L 761i 103v 2 sel | 0L 761i 103v 2 sel |
| noise-8 | tint | 0L 525i 47v | 0L 525i 47v =l | 1L 134i 16v | 0L 683i 25v | 0L 683i 25v =l |
| noise-8 | naga | 0L 661i 17v | 0L 661i 17v =l | 1L 153i 16v | 0L 683i 24v | 0L 683i 24v =l |
| noise-8 | naga-nobound | 0L 679i 16v | 0L 679i 16v =l | 1L 124i 16v | 0L 678i 24v | 0L 678i 24v =l |
| array-64 | tint | 0L 2606i 256v scratch 608 | 0L 2606i 256v scratch 608 =l | 2L 186i 11v scratch 1296 |  |  |
| array-64 | naga | 1L 2157i 256v scratch 1584 | 2L 622i 11v scratch 1296 | 2L 210i 11v scratch 1296 |  |  |
| array-64 | naga-nobound | 0L 3062i 256v scratch 576 | 0L 3062i 256v scratch 576 =l | 2L 177i 11v scratch 1296 |  |  |
| array-256 | tint | 0L 14467i 256v scratch 4944 | 0L 14467i 256v scratch 4944 =l | 2L 434i 11v scratch 5136 |  |  |
| array-256 | naga | 2L 569i 11v scratch 5136 | 2L 702i 11v scratch 5136 | 2L 457i 11v scratch 5136 |  |  |
| array-256 | naga-nobound | 2L 559i 45v scratch 5136 | 2L 3260i 45v scratch 5136 | 2L 425i 11v scratch 5136 |  |  |
