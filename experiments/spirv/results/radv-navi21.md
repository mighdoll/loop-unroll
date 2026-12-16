# radv-navi21

Driver: radv Mesa 26.3.2-2

Each cell gives the counted loops left in the machine code (L), the instruction count (i), the VGPRs used (v), and ACO's estimate of inverse throughput in cycles (t). sel counts select instructions (v_cndmask, sel, or csel). A loop that indexes an array in registers compares the index with each element's position and selects, so it has many. scratch is scratch memory in bytes, ind counts relative register moves (AMD) or indirectly addressed operands (Intel), and spill gives spills and fills. "=l" means the code is identical to the column whose name starts with l, "=u" to unroll, and so on.

| kernel | generator | loop | unroll | dontunroll | let | const |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | tint | 0L 104i 32v 748t | 0L 104i 32v 748t =l | 2L 186i 40v 3492t 70 sel | 0L 104i 32v 748t =l | 0L 104i 32v 748t =l |
| array-4 | naga | 0L 142i 32v 258t | 0L 142i 32v 258t =l | 2L 207i 40v 3492t 70 sel | 0L 104i 32v 748t | 0L 104i 32v 748t |
| array-4 | naga-nobound | 0L 97i 32v 748t | 0L 97i 32v 748t =l | 2L 182i 40v 3492t 70 sel | 0L 97i 32v 748t | 0L 97i 32v 748t =l |
| array-8 | tint | 0L 178i 48v 1476t | 0L 178i 48v 1476t =l | 2L 347i 56v 3532t 140 sel | 0L 178i 48v 1476t =l | 0L 178i 48v 1476t =l |
| array-8 | naga | 0L 248i 48v 355t | 0L 248i 48v 355t =l | 2L 368i 56v 3532t 140 sel | 0L 178i 48v 1476t | 0L 178i 48v 1476t |
| array-8 | naga-nobound | 0L 171i 48v 1476t | 0L 171i 48v 1476t =l | 2L 343i 56v 3532t 140 sel | 0L 171i 48v 1476t | 0L 171i 48v 1476t =l |
| array-16 | tint | 0L 326i 96v 2932t | 0L 326i 96v 2932t =l | 2L 641i 96v 3612t 280 sel | 0L 326i 96v 2932t =l | 0L 326i 96v 2932t =l |
| array-16 | naga | 0L 460i 88v 543t | 0L 460i 88v 543t =l | 2L 662i 96v 3612t 280 sel | 0L 326i 96v 2932t | 0L 326i 96v 2932t |
| array-16 | naga-nobound | 0L 319i 96v 2932t | 0L 319i 96v 2932t =l | 2L 637i 96v 3612t 280 sel | 0L 319i 96v 2932t | 0L 319i 96v 2932t =l |
| array-32 | tint | 0L 622i 168v 5844t | 0L 622i 168v 5844t =l | 2L 451i 48v 2771t 80 sel scratch 32768 | 0L 622i 168v 5844t =l | 0L 622i 168v 5844t =l |
| array-32 | naga | 0L 884i 168v 1038t | 0L 884i 168v 1038t =l | 2L 472i 48v 2780t 80 sel scratch 32768 | 0L 622i 168v 5844t | 0L 622i 168v 5844t |
| array-32 | naga-nobound | 0L 615i 168v 5844t | 0L 615i 168v 5844t =l | 2L 447i 48v 2767t 80 sel scratch 32768 | 0L 615i 168v 5844t | 0L 615i 168v 5844t =l |
| filter-8 | tint | 0L 424i 80v 12094t | 0L 424i 80v 12094t =l | 2L 667i 96v 16536t 244 sel | 0L 424i 80v 12094t =l | 0L 424i 80v 12094t =l |
| filter-8 | naga | 0L 492i 80v 4154t | 0L 492i 80v 4154t =l | 2L 687i 80v 16920t 244 sel | 0L 422i 80v 12094t | 0L 422i 80v 12094t =l |
| filter-8 | naga-nobound | 0L 408i 80v 12094t | 0L 408i 80v 12094t =l | 2L 654i 96v 16536t 244 sel | 0L 408i 80v 12094t | 0L 408i 80v 12094t =l |
| kuwahara | tint | 0L 668i 112v 5446t 8 sel | 0L 668i 112v 5446t 8 sel =l | 4L 1013i 112v 6583t 350 sel | 0L 668i 112v 5446t 8 sel =l | 0L 668i 112v 5446t 8 sel =l |
| kuwahara | naga | 0L 755i 112v 3944t 9 sel | 0L 755i 112v 3944t 9 sel =l | 4L 1061i 112v 7013t 350 sel | 0L 664i 112v 5585t 8 sel | 0L 663i 112v 5585t 8 sel |
| kuwahara | naga-nobound | 0L 647i 112v 5423t 8 sel | 0L 647i 112v 5423t 8 sel =l | 4L 1000i 112v 6560t 350 sel | 0L 647i 112v 5423t 8 sel =l | 0L 647i 112v 5423t 8 sel |
| noise-8 | tint | 0L 539i 32v 8076t | 0L 539i 32v 8076t =l | 1L 106i 24v 4268t | 0L 539i 32v 8076t =l | 0L 539i 32v 8076t =l |
| noise-8 | naga | 0L 615i 24v 1024t | 0L 615i 24v 1024t =l | 1L 114i 24v 4268t | 0L 539i 32v 8076t | 0L 539i 32v 8076t =l |
| noise-8 | naga-nobound | 0L 532i 32v 8076t | 0L 532i 32v 8076t =l | 1L 99i 24v 4268t | 0L 532i 32v 8076t =l | 0L 532i 32v 8076t =l |
| array-64 | tint | 0L 2152i 256v 74560t scratch 8192 | 0L 2152i 256v 74560t scratch 8192 =l | 2L 827i 80v 4689t 160 sel scratch 65536 |  |  |
| array-64 | naga | 2L 848i 80v 4707t 160 sel scratch 65536 | 0L 7749i 256v 17543t scratch 16384 | 2L 848i 80v 4707t 160 sel scratch 65536 =l |  |  |
| array-64 | naga-nobound | 0L 2143i 256v 56960t scratch 6144 | 0L 2143i 256v 56960t scratch 6144 =l | 2L 823i 80v 4682t 160 sel scratch 65536 |  |  |
| array-256 | tint | 2L 410i 16v 2346t scratch 327680 | 0L 14245i 256v 2571690t scratch 248832 | 2L 410i 16v 2346t scratch 327680 =l |  |  |
| array-256 | naga | 2L 432i 16v 2373t scratch 327680 |  | 2L 432i 16v 2373t scratch 327680 =l |  |  |
| array-256 | naga-nobound | 2L 407i 16v 2347t scratch 327680 | 0L 19623i 256v 2518372t scratch 280576 | 2L 407i 16v 2347t scratch 327680 =l |  |  |
