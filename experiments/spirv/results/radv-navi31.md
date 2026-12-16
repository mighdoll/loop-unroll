# radv-navi31

Driver: radv Mesa 26.3.2-2

Each cell gives the counted loops left in the machine code (L), the instruction count (i), the VGPRs used (v), and ACO's estimate of inverse throughput in cycles (t). sel counts select instructions (v_cndmask, sel, or csel). A loop that indexes an array in registers compares the index with each element's position and selects, so it has many. scratch is scratch memory in bytes, ind counts relative register moves (AMD) or indirectly addressed operands (Intel), and spill gives spills and fills. "=l" means the code is identical to the column whose name starts with l, "=u" to unroll, and so on.

| kernel | generator | loop | unroll | dontunroll | let | const |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | tint | 0L 122i 36v 414t | 0L 122i 36v 414t =l | 2L 235i 36v 1822t 70 sel | 0L 122i 36v 414t =l | 0L 122i 36v 414t =l |
| array-4 | naga | 0L 165i 36v 157t | 0L 165i 36v 157t =l | 2L 256i 36v 1822t 70 sel | 0L 122i 36v 414t | 0L 122i 36v 414t |
| array-4 | naga-nobound | 0L 112i 36v 414t | 0L 112i 36v 414t =l | 2L 229i 36v 1822t 70 sel | 0L 112i 36v 414t | 0L 112i 36v 414t =l |
| array-8 | tint | 0L 207i 48v 782t | 0L 207i 48v 782t =l | 2L 442i 60v 1842t 140 sel | 0L 207i 48v 782t =l | 0L 207i 48v 782t =l |
| array-8 | naga | 0L 285i 48v 210t | 0L 285i 48v 210t =l | 2L 464i 60v 1842t 140 sel | 0L 206i 48v 782t | 0L 206i 48v 782t |
| array-8 | naga-nobound | 0L 196i 48v 782t | 0L 196i 48v 782t =l | 2L 437i 60v 1842t 140 sel | 0L 196i 48v 782t | 0L 196i 48v 782t =l |
| array-16 | tint | 0L 381i 96v 1518t | 0L 381i 96v 1518t =l | 2L 818i 96v 1920t 280 sel | 0L 381i 96v 1518t =l | 0L 381i 96v 1518t =l |
| array-16 | naga | 0L 527i 96v 312t | 0L 527i 96v 312t =l | 2L 840i 96v 2115t 280 sel | 0L 380i 96v 1518t | 0L 380i 96v 1518t |
| array-16 | naga-nobound | 0L 371i 96v 1518t | 0L 371i 96v 1518t =l | 2L 813i 96v 1917t 280 sel | 0L 371i 96v 1518t | 0L 371i 96v 1518t =l |
| array-32 | tint | 0L 717i 192v 2990t | 0L 717i 192v 2990t =l | 2L 612i 48v 1700t 80 sel scratch 32768 | 0L 717i 192v 2990t =l | 0L 717i 192v 2990t =l |
| array-32 | naga | 0L 1007i 168v 686t | 0L 1007i 168v 686t =l | 2L 635i 48v 1705t 80 sel scratch 32768 | 0L 716i 192v 2990t | 0L 716i 192v 2990t |
| array-32 | naga-nobound | 0L 708i 192v 2990t | 0L 708i 192v 2990t =l | 2L 608i 48v 1698t 80 sel scratch 32768 | 0L 708i 192v 2990t | 0L 708i 192v 2990t =l |
| filter-8 | tint | 0L 494i 84v 6677t | 0L 494i 84v 6677t =l | 2L 849i 96v 8898t 244 sel | 0L 494i 84v 6677t =l | 0L 494i 84v 6677t =l |
| filter-8 | naga | 0L 576i 84v 2659t | 0L 576i 84v 2659t =l | 2L 870i 84v 9090t 244 sel | 0L 493i 84v 6677t | 0L 493i 84v 6677t =l |
| filter-8 | naga-nobound | 0L 475i 84v 6677t | 0L 475i 84v 6677t =l | 2L 835i 96v 8898t 244 sel | 0L 475i 84v 6677t | 0L 475i 84v 6677t =l |
| kuwahara | tint | 0L 748i 108v 2925t 8 sel | 0L 748i 108v 2925t 8 sel =l | 4L 1236i 108v 3495t 350 sel | 0L 748i 108v 2925t 8 sel =l | 0L 748i 108v 2925t 8 sel =l |
| kuwahara | naga | 0L 860i 108v 2435t 9 sel | 0L 860i 108v 2435t 9 sel =l | 4L 1285i 120v 3902t 350 sel | 0L 744i 108v 3066t 8 sel | 0L 743i 108v 3066t 8 sel |
| kuwahara | naga-nobound | 0L 725i 108v 2905t 8 sel | 0L 725i 108v 2905t 8 sel =l | 4L 1222i 108v 3475t 350 sel | 0L 725i 108v 2905t 8 sel =l | 0L 725i 108v 2905t 8 sel |
| noise-8 | tint | 0L 597i 48v 4842t | 0L 597i 48v 4842t =l | 1L 124i 24v 2650t | 0L 597i 48v 4842t =l | 0L 597i 48v 4842t =l |
| noise-8 | naga | 0L 702i 24v 632t | 0L 702i 24v 632t =l | 1L 134i 24v 2650t | 0L 596i 48v 4842t | 0L 596i 48v 4842t =l |
| noise-8 | naga-nobound | 0L 590i 48v 4842t | 0L 590i 48v 4842t =l | 1L 115i 24v 2650t | 0L 590i 48v 4842t =l | 0L 590i 48v 4842t =l |
| array-64 | tint | 0L 2220i 256v 71629t scratch 7936 | 0L 2220i 256v 71629t scratch 7936 =l | 2L 1136i 84v 3063t 160 sel scratch 65536 |  |  |
| array-64 | naga | 2L 1158i 84v 3075t 160 sel scratch 65536 | 0L 8058i 256v 17116t scratch 15872 | 2L 1158i 84v 3075t 160 sel scratch 65536 =l |  |  |
| array-64 | naga-nobound | 0L 2188i 256v 55119t scratch 5888 | 0L 2188i 256v 55119t scratch 5888 =l | 2L 1132i 84v 3061t 160 sel scratch 65536 |  |  |
| array-256 | tint | 2L 434i 12v 2327t scratch 327680 | 0L 14553i 256v 2560459t scratch 248064 | 2L 434i 12v 2327t scratch 327680 =l |  |  |
| array-256 | naga | 2L 457i 12v 2351t scratch 327680 |  | 2L 457i 12v 2351t scratch 327680 =l |  |  |
| array-256 | naga-nobound | 2L 430i 12v 2328t scratch 327680 | 0L 14272i 256v 2492571t scratch 280576 | 2L 430i 12v 2328t scratch 327680 =l |  |  |
