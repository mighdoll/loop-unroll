### rga-gfx1100

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 170 | 130 | 218, 1 loop, 10 sel | 125 | 246, 2 loops, 68 sel |
| array-8 | 299 | 213 | 372, 1 loop, 10 sel | 209 | 429, 2 loops, 134 sel |
| array-16 | 376 | 376 | 1093, 1 loop, scratch 272, 1 ind | 374 | 154, 2 loops, scratch 272, 3 ind |
| array-32 | 712 | 712 | 997, 1 loop, scratch 528, 1 ind | 710 | 202, 2 loops, scratch 528, 3 ind |
| filter-8 | 582 | 468 | 670, 1 loop, 14 sel | 476 | 755, 2 loops, 200 sel |
| kuwahara | 1901, 2 sel | 721, 2 sel | 2010, 2 sel | 725, 2 sel | 1278, 4 loops, 306 sel |
| noise-8 | 524 | 682 | 659 | 681 | 129, 1 loop |

### rga-gfx1201

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 171 | 128 | 218, 1 loop, 10 sel | 125 | 243, 2 loops, 68 sel |
| array-8 | 298 | 214 | 367, 1 loop, 10 sel | 210 | 447, 2 loops, 134 sel |
| array-16 | 378 | 377 | 1102, 1 loop, scratch 272, 1 ind | 376 | 154, 2 loops, scratch 272, 3 ind |
| array-32 | 728 | 714 | 1025, 1 loop, scratch 528, 1 ind | 713 | 198, 2 loops, scratch 528, 3 ind |
| filter-8 | 627 | 499 | 723, 1 loop, 12 sel | 509 | 828, 2 loops, 166 sel |
| kuwahara | 1870, 2 sel | 732, 2 sel | 1971, 2 sel | 744, 2 sel | 1304, 4 loops, 304 sel |
| noise-8 | 525 | 683 | 661 | 683 | 134, 1 loop |

### radv-polaris10

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 117, same | 117 | 155 | 117 | 201, 2 loops, 70 sel |
| array-8 | 201, same | 201 | 271 | 201 | 372, 2 loops, 140 sel |
| array-16 | 369, same | 369 | 503 | 369 | 686, 2 loops, 280 sel |
| array-32 | 705, same | 705 | 967 | 705 | 598, 2 loops, 80 sel, scratch 32768 |
| filter-8 | 458, same | 458 | 526 | 456 | 702, 2 loops, 244 sel |
| kuwahara | 661, same, 8 sel | 661, 8 sel | 750, 9 sel | 658, 8 sel | 1035, 4 loops, 350 sel |
| noise-8 | 542, same | 542 | 618 | 542 | 109, 1 loop |

### radv-navi21

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 104, same | 104 | 142 | 104 | 186, 2 loops, 70 sel |
| array-8 | 178, same | 178 | 248 | 178 | 347, 2 loops, 140 sel |
| array-16 | 326, same | 326 | 460 | 326 | 641, 2 loops, 280 sel |
| array-32 | 622, same | 622 | 884 | 622 | 451, 2 loops, 80 sel, scratch 32768 |
| filter-8 | 424, same | 424 | 492 | 422 | 667, 2 loops, 244 sel |
| kuwahara | 668, same, 8 sel | 668, 8 sel | 755, 9 sel | 664, 8 sel | 1013, 4 loops, 350 sel |
| noise-8 | 539, same | 539 | 615 | 539 | 106, 1 loop |

### radv-navi31

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 122, same | 122 | 165 | 122 | 235, 2 loops, 70 sel |
| array-8 | 207, same | 207 | 285 | 206 | 442, 2 loops, 140 sel |
| array-16 | 381, same | 381 | 527 | 380 | 818, 2 loops, 280 sel |
| array-32 | 717, same | 717 | 1007 | 716 | 612, 2 loops, 80 sel, scratch 32768 |
| filter-8 | 494, same | 494 | 576 | 493 | 849, 2 loops, 244 sel |
| kuwahara | 748, same, 8 sel | 748, 8 sel | 860, 9 sel | 744, 8 sel | 1236, 4 loops, 350 sel |
| noise-8 | 597, same | 597 | 702 | 596 | 124, 1 loop |

### radv-gfx1201

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 122, same | 122 | 165 | 122 | 242, 2 loops, 70 sel |
| array-8 | 207, same | 207 | 285 | 206 | 459, 2 loops, 140 sel |
| array-16 | 380, same | 380 | 528 | 381 | 841, 2 loops, 280 sel |
| array-32 | 716, same | 716 | 1008 | 717 | 621, 2 loops, 80 sel, scratch 32768 |
| filter-8 | 506, same | 506 | 592 | 504 | 846, 2 loops, 204 sel |
| kuwahara | 750, same, 8 sel | 750, 8 sel | 860, 9 sel | 745, 8 sel | 1274, 4 loops, 350 sel |
| noise-8 | 597, same | 597 | 718 | 597 | 128, 1 loop |

### anv-skl

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 121, 5 sel | 121, 5 sel | 162, 12 sel | 121, 5 sel | 203, 2 loops, 74 sel |
| array-8 | 209, 9 sel | 209, 9 sel | 278, 20 sel | 209, 9 sel | 370, 2 loops, 144 sel |
| array-16 | 384, 17 sel | 384, 17 sel | 509, 36 sel | 384, 17 sel | 698, 2 loops, 284 sel |
| array-32 | 2321, 33 sel, scratch 4096, spills | 2321, 33 sel, scratch 4096, spills | 2848, 68 sel, scratch 2048, spills | 2326, 33 sel, scratch 4096, spills | 1156, 2 loops, 4 sel, scratch 16384, spills |
| filter-8 | 462, 11 sel | 462, 11 sel | 529, 22 sel | 460, 11 sel | 681, 2 loops, 257 sel |
| kuwahara | 791, same, 45 sel, scratch 1024, spills | 791, 45 sel, scratch 1024, spills | 674, 54 sel | 780, 43 sel, scratch 1024, spills | 964, 4 loops, 390 sel |
| noise-8 | 521, same, 1 sel | 521, 1 sel | 596, 12 sel | 521, 1 sel | 114, 1 loop, 1 sel |

### anv-tgl

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 121, 5 sel | 121, 5 sel | 161, 12 sel | 121, 5 sel | 199, 2 loops, 74 sel |
| array-8 | 209, 9 sel | 209, 9 sel | 277, 20 sel | 209, 9 sel | 357, 2 loops, 144 sel |
| array-16 | 384, 17 sel | 384, 17 sel | 508, 36 sel | 384, 17 sel | 664, 2 loops, 284 sel |
| array-32 | 2321, 33 sel, scratch 4096, spills | 2321, 33 sel, scratch 4096, spills | 2847, 68 sel, scratch 2048, spills | 2326, 33 sel, scratch 4096, spills | 1156, 2 loops, 4 sel, scratch 16384, spills |
| filter-8 | 461, 11 sel | 461, 11 sel | 527, 22 sel | 459, 11 sel | 661, 2 loops, 257 sel |
| kuwahara | 798, same, 45 sel, scratch 1024, spills | 798, 45 sel, scratch 1024, spills | 679, 54 sel | 787, 43 sel, scratch 1024, spills | 933, 4 loops, 390 sel |
| noise-8 | 544, same, 1 sel | 544, 1 sel | 618, 12 sel | 544, 1 sel | 116, 1 loop, 1 sel |

### anv-dg2

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 114, 5 sel | 114, 5 sel | 154, 12 sel | 114, 5 sel | 192, 2 loops, 74 sel |
| array-8 | 202, 9 sel | 202, 9 sel | 270, 20 sel | 202, 9 sel | 350, 2 loops, 144 sel |
| array-16 | 378, 17 sel | 378, 17 sel | 502, 36 sel | 378, 17 sel | 658, 2 loops, 284 sel |
| array-32 | 2156, 33 sel, scratch 4096, 317 ind, spills | 2156, 33 sel, scratch 4096, 317 ind, spills | 2591, 68 sel, scratch 2048, 341 ind, spills | 2156, 33 sel, scratch 4096, 317 ind, spills | 616, 2 loops, 4 sel, scratch 16384, 183 ind, spills |
| filter-8 | 456, 11 sel | 456, 11 sel | 522, 22 sel | 454, 11 sel | 656, 2 loops, 257 sel |
| kuwahara | 742, same, 45 sel, scratch 1024, 26 ind, spills | 742, 45 sel, scratch 1024, 26 ind, spills | 673, 54 sel | 729, 43 sel, scratch 1024, 25 ind, spills | 927, 4 loops, 390 sel |
| noise-8 | 538, same, 1 sel | 538, 1 sel | 612, 12 sel | 538, 1 sel | 110, 1 loop, 1 sel |

### anv-bmg

| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |
| --- | --: | --: | --: | --: | --: |
| array-4 | 112, same, 5 sel | 112, 5 sel | 159, 16 sel | 112, 5 sel | 183, 2 loops, 74 sel |
| array-8 | 204, same, 9 sel | 204, 9 sel | 283, 28 sel | 217, 9 sel | 337, 2 loops, 144 sel |
| array-16 | 386, same, 17 sel | 386, 17 sel | 531, 52 sel | 406, 17 sel | 647, 2 loops, 284 sel |
| array-32 | 2055, same, 33 sel, scratch 8192, 411 ind, spills | 2055, 33 sel, scratch 8192, 411 ind, spills | 3739, 100 sel, scratch 8192, 939 ind, spills | 2055, 33 sel, scratch 8192, 411 ind, spills | 966, 2 loops, 4 sel, scratch 32768, 183 ind, spills |
| filter-8 | 465, same, 11 sel | 465, 11 sel | 535, 30 sel | 453, 11 sel | 634, 2 loops, 257 sel |
| kuwahara | 612, same, 47 sel | 612, 47 sel | 683, 66 sel | 610, 46 sel | 925, 4 loops, 392 sel |
| noise-8 | 542, same, 1 sel | 542, 1 sel | 624, 20 sel | 542, 1 sel | 108, 1 loop, 1 sel |

### Longer loops

| target | array-64 tint | array-64 naga | array-256 tint | array-256 naga |
| --- | --- | --- | --- | --- |
| rga-gfx1100 | 0 / 0 / 2 | 1 / 2 / 2 | 0 / 0 / 2 | 2 / 2 / 2 |
| rga-gfx1201 | 0 / 0 / 2 | 1 / 2 / 2 | 0 / 0 / 2 | 2 / 2 / 2 |
| radv-polaris10 | 0 / 0 / 2 | 2 / 0 / 2 | 2 / 0 / 2 | 2 / - / 2 |
| radv-navi21 | 0 / 0 / 2 | 2 / 0 / 2 | 2 / 0 / 2 | 2 / - / 2 |
| radv-navi31 | 0 / 0 / 2 | 2 / 0 / 2 | 2 / 0 / 2 | 2 / - / 2 |
| radv-gfx1201 | 0 / 0 / 2 | 2 / 0 / 2 | 2 / 0 / 2 | 2 / - / 2 |
| anv-skl | 2 / 0 / 2 | 2 / 0 / 2 | 2 / 0 / 2 | 2 / 0 / 2 |
| anv-tgl | 2 / 0 / 2 | 2 / 0 / 2 | 2 / 0 / 2 | 2 / 0 / 2 |
| anv-dg2 | 2 / 0 / 2 | 2 / 0 / 2 | 2 / 0 / 2 | 2 / 0 / 2 |
| anv-bmg | 2 / 0 / 2 | 2 / 0 / 2 | 2 / 0 / 2 | 2 / 0 / 2 |
