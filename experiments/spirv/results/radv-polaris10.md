# radv-polaris10

Driver: radv Mesa 26.3.2-2

Each cell gives the counted loops left in the machine code (L), the instruction count (i), the VGPRs used (v), and ACO's estimate of inverse throughput in cycles (t). sel counts select instructions (v_cndmask, sel, or csel). A loop that indexes an array in registers compares the index with each element's position and selects, so it has many. scratch is scratch memory in bytes, ind counts relative register moves (AMD) or indirectly addressed operands (Intel), and spill gives spills and fills. "=l" means the code is identical to the column whose name starts with l, "=u" to unroll, and so on.

| kernel | generator | loop | unroll | dontunroll | let | const |
| --- | --- | --- | --- | --- | --- | --- |
| array-4 | tint | 0L 117i 32v 1580t | 0L 117i 32v 1580t =l | 2L 201i 36v 7116t 70 sel | 0L 117i 32v 1580t =l | 0L 117i 32v 1580t =l |
| array-4 | naga | 0L 155i 28v 584t | 0L 155i 28v 584t =l | 2L 222i 36v 7116t 70 sel | 0L 117i 32v 1580t | 0L 117i 32v 1580t |
| array-4 | naga-nobound | 0L 110i 32v 1580t | 0L 110i 32v 1580t =l | 2L 197i 36v 7116t 70 sel | 0L 110i 32v 1580t | 0L 110i 32v 1580t =l |
| array-8 | tint | 0L 201i 48v 3084t | 0L 201i 48v 3084t =l | 2L 372i 56v 7196t 140 sel | 0L 201i 48v 3084t =l | 0L 201i 48v 3084t =l |
| array-8 | naga | 0L 271i 48v 827t | 0L 271i 48v 827t =l | 2L 393i 56v 7344t 140 sel | 0L 201i 48v 3084t | 0L 201i 48v 3084t |
| array-8 | naga-nobound | 0L 194i 48v 3084t | 0L 194i 48v 3084t =l | 2L 368i 56v 7196t 140 sel | 0L 194i 48v 3084t | 0L 194i 48v 3084t =l |
| array-16 | tint | 0L 369i 104v 6092t | 0L 369i 104v 6092t =l | 2L 686i 96v 9922t 280 sel | 0L 369i 104v 6092t =l | 0L 369i 104v 6092t =l |
| array-16 | naga | 0L 503i 88v 1880t | 0L 503i 88v 1880t =l | 2L 707i 96v 10080t 280 sel | 0L 369i 104v 6092t | 0L 369i 104v 6092t |
| array-16 | naga-nobound | 0L 362i 104v 6092t | 0L 362i 104v 6092t =l | 2L 682i 96v 9918t 280 sel | 0L 362i 104v 6092t | 0L 362i 104v 6092t =l |
| array-32 | tint | 0L 705i 200v 15524t | 0L 705i 200v 15524t =l | 2L 598i 48v 7400t 80 sel scratch 32768 | 0L 705i 200v 15524t =l | 0L 705i 200v 15524t =l |
| array-32 | naga | 0L 967i 168v 4656t | 0L 967i 168v 4656t =l | 2L 619i 48v 7458t 80 sel scratch 32768 | 0L 705i 200v 15588t | 0L 705i 200v 15588t |
| array-32 | naga-nobound | 0L 698i 200v 15456t | 0L 698i 200v 15456t =l | 2L 593i 48v 7373t 80 sel scratch 32768 | 0L 698i 200v 15456t | 0L 698i 200v 15456t =l |
| filter-8 | tint | 0L 458i 84v 25676t | 0L 458i 84v 25676t =l | 2L 702i 92v 34560t 244 sel | 0L 458i 84v 25676t =l | 0L 458i 84v 25676t =l |
| filter-8 | naga | 0L 526i 84v 9604t | 0L 526i 84v 9604t =l | 2L 722i 84v 35328t 244 sel | 0L 456i 84v 25676t | 0L 456i 84v 25676t =l |
| filter-8 | naga-nobound | 0L 442i 84v 25676t | 0L 442i 84v 25676t =l | 2L 689i 92v 34560t 244 sel | 0L 442i 84v 25676t | 0L 442i 84v 25676t =l |
| kuwahara | tint | 0L 661i 108v 11448t 8 sel | 0L 661i 108v 11448t 8 sel =l | 4L 1035i 108v 13746t 350 sel | 0L 661i 108v 11448t 8 sel =l | 0L 661i 108v 11448t 8 sel =l |
| kuwahara | naga | 0L 750i 108v 8448t 9 sel | 0L 750i 108v 8448t 9 sel =l | 4L 1085i 112v 14610t 350 sel | 0L 658i 112v 11730t 8 sel | 0L 658i 112v 11730t 8 sel |
| kuwahara | naga-nobound | 0L 641i 108v 11406t 8 sel | 0L 641i 108v 11406t 8 sel =l | 4L 1022i 108v 13704t 350 sel | 0L 641i 108v 11406t 8 sel =l | 0L 641i 108v 11406t 8 sel |
| noise-8 | tint | 0L 542i 32v 16188t | 0L 542i 32v 16188t =l | 1L 109i 24v 8956t | 0L 542i 32v 16188t =l | 0L 542i 32v 16188t =l |
| noise-8 | naga | 0L 618i 20v 2068t | 0L 618i 20v 2068t =l | 1L 117i 24v 8956t | 0L 542i 32v 16188t | 0L 542i 32v 16188t =l |
| noise-8 | naga-nobound | 0L 535i 32v 16188t | 0L 535i 32v 16188t =l | 1L 102i 24v 8956t | 0L 535i 32v 16188t =l | 0L 535i 32v 16188t =l |
| array-64 | tint | 0L 2121i 256v 485952t scratch 24576 | 0L 2121i 256v 485952t scratch 24576 =l | 2L 1086i 84v 13522t 160 sel scratch 65536 |  |  |
| array-64 | naga | 2L 1107i 84v 13629t 160 sel scratch 65536 | 0L 8933i 256v 86322t scratch 32768 | 2L 1107i 84v 13629t 160 sel scratch 65536 =l |  |  |
| array-64 | naga-nobound | 0L 2100i 256v 438632t scratch 22528 | 0L 2100i 256v 438632t scratch 22528 =l | 2L 1081i 84v 13477t 160 sel scratch 65536 |  |  |
| array-256 | tint | 2L 1469i 32v 8368t scratch 327680 | 0L 19995i 256v 5668676t scratch 265216 | 2L 1469i 32v 8368t scratch 327680 =l |  |  |
| array-256 | naga | 2L 1491i 32v 8513t scratch 327680 |  | 2L 1491i 32v 8513t scratch 327680 =l |  |  |
| array-256 | naga-nobound | 2L 1465i 32v 8368t scratch 327680 | 0L 19902i 256v 5542452t scratch 296960 | 2L 1465i 32v 8368t scratch 327680 =l |  |  |
