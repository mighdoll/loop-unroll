# radv-gfx1201

Driver: radv Mesa 26.3.2-2

Each cell gives the counted loops left in the machine code (L), the instruction count (i), the VGPRs used (v), and ACO's estimate of inverse throughput in cycles (t). sel counts select instructions (v_cndmask, sel, or csel). A loop that indexes an array in registers compares the index with each element's position and selects, so it has many. scratch is scratch memory in bytes, ind counts relative register moves (AMD) or indirectly addressed operands (Intel), and spill gives spills and fills. "=l" means the code is identical to the column whose name starts with l, "=u" to unroll, and so on.

| kernel | generator | loop | unroll | dontunroll | let | const |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | tint | 0L 122i 36v 414t | 0L 122i 36v 414t =l | 2L 242i 36v 1758t 70 sel | 0L 122i 36v 414t =l | 0L 122i 36v 414t =l |
| array-4 | naga | 0L 165i 36v 157t | 0L 165i 36v 157t =l | 2L 269i 36v 1758t 70 sel | 0L 122i 36v 414t | 0L 122i 36v 414t |
| array-4 | naga-nobound | 0L 112i 36v 414t | 0L 112i 36v 414t =l | 2L 240i 36v 1758t 70 sel | 0L 112i 36v 414t | 0L 112i 36v 414t =l |
| array-8 | tint | 0L 207i 48v 782t | 0L 207i 48v 782t =l | 2L 459i 60v 1778t 140 sel | 0L 207i 48v 782t =l | 0L 207i 48v 782t =l |
| array-8 | naga | 0L 285i 48v 210t | 0L 285i 48v 210t =l | 2L 484i 60v 1867t 140 sel | 0L 206i 48v 782t | 0L 206i 48v 782t |
| array-8 | naga-nobound | 0L 196i 48v 782t | 0L 196i 48v 782t =l | 2L 455i 60v 1778t 140 sel | 0L 196i 48v 782t | 0L 196i 48v 782t =l |
| array-16 | tint | 0L 380i 96v 1518t | 0L 380i 96v 1518t =l | 2L 841i 96v 1920t 280 sel | 0L 380i 96v 1518t =l | 0L 380i 96v 1518t =l |
| array-16 | naga | 0L 528i 96v 313t | 0L 528i 96v 313t =l | 2L 866i 96v 2115t 280 sel | 0L 381i 96v 1518t | 0L 381i 96v 1518t |
| array-16 | naga-nobound | 0L 372i 96v 1518t | 0L 372i 96v 1518t =l | 2L 837i 96v 1917t 280 sel | 0L 372i 96v 1518t | 0L 372i 96v 1518t =l |
| array-32 | tint | 0L 716i 192v 2990t | 0L 716i 192v 2990t =l | 2L 621i 48v 1703t 80 sel scratch 32768 | 0L 716i 192v 2990t =l | 0L 716i 192v 2990t =l |
| array-32 | naga | 0L 1008i 168v 688t | 0L 1008i 168v 688t =l | 2L 649i 48v 1710t 80 sel scratch 32768 | 0L 717i 192v 2990t | 0L 717i 192v 2990t |
| array-32 | naga-nobound | 0L 709i 192v 2990t | 0L 709i 192v 2990t =l | 2L 620i 48v 1701t 80 sel scratch 32768 | 0L 709i 192v 2990t | 0L 709i 192v 2990t =l |
| filter-8 | tint | 0L 506i 72v 4197t | 0L 506i 72v 4197t =l | 2L 846i 72v 8829t 204 sel | 0L 506i 72v 4197t =l | 0L 506i 72v 4197t |
| filter-8 | naga | 0L 592i 72v 1966t | 0L 592i 72v 1966t =l | 2L 871i 72v 9320t 204 sel | 0L 504i 72v 4197t | 0L 506i 72v 4197t |
| filter-8 | naga-nobound | 0L 488i 72v 4197t | 0L 488i 72v 4197t =l | 2L 832i 72v 8740t 204 sel | 0L 488i 72v 4197t =l | 0L 488i 72v 4197t =l |
| kuwahara | tint | 0L 750i 96v 2888t 8 sel | 0L 750i 96v 2888t 8 sel =l | 4L 1274i 108v 3458t 350 sel | 0L 750i 96v 2888t 8 sel =l | 0L 750i 96v 2888t 8 sel =l |
| kuwahara | naga | 0L 860i 108v 2398t 9 sel | 0L 860i 108v 2398t 9 sel =l | 4L 1335i 120v 3865t 350 sel | 0L 745i 108v 3029t 8 sel | 0L 745i 108v 3029t 8 sel |
| kuwahara | naga-nobound | 0L 723i 108v 2868t 8 sel | 0L 723i 108v 2868t 8 sel =l | 4L 1259i 108v 3438t 350 sel | 0L 723i 108v 2868t 8 sel =l | 0L 723i 108v 2868t 8 sel |
| noise-8 | tint | 0L 597i 48v 4842t | 0L 597i 48v 4842t =l | 1L 128i 24v 2490t | 0L 597i 48v 4842t =l | 0L 597i 48v 4842t =l |
| noise-8 | naga | 0L 718i 24v 632t | 0L 718i 24v 632t =l | 1L 136i 24v 2490t | 0L 597i 48v 4842t | 0L 597i 48v 4842t =l |
| noise-8 | naga-nobound | 0L 591i 48v 4842t | 0L 591i 48v 4842t =l | 1L 118i 24v 2490t | 0L 591i 48v 4842t =l | 0L 591i 48v 4842t =l |
| array-64 | tint | 0L 2219i 256v 71624t scratch 7936 | 0L 2219i 256v 71624t scratch 7936 =l | 2L 1153i 84v 3070t 160 sel scratch 65536 |  |  |
| array-64 | naga | 2L 1181i 84v 3085t 160 sel scratch 65536 | 0L 8143i 256v 17291t scratch 15872 | 2L 1181i 84v 3085t 160 sel scratch 65536 =l |  |  |
| array-64 | naga-nobound | 0L 2184i 256v 55114t scratch 5888 | 0L 2184i 256v 55114t scratch 5888 =l | 2L 1152i 84v 3068t 160 sel scratch 65536 |  |  |
| array-256 | tint | 2L 432i 12v 2327t scratch 327680 | 0L 14550i 256v 2560457t scratch 248064 | 2L 432i 12v 2327t scratch 327680 =l |  |  |
| array-256 | naga | 2L 461i 12v 2352t scratch 327680 |  | 2L 461i 12v 2352t scratch 327680 =l |  |  |
| array-256 | naga-nobound | 2L 429i 12v 2329t scratch 327680 | 0L 14248i 256v 2492570t scratch 280576 | 2L 429i 12v 2329t scratch 327680 =l |  |  |
