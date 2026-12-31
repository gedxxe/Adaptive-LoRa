# Iteration 100: random faults in the complete firmware

2026-12-31. Evidence class `HOST_SM`: the complete firmware of one Gateway and 1 to 12 Clients on virtual boards. On air: NOT MEASURED.

**Result.** 72 runs with random faults, seeds 903201 to 903272, Adaptive Mode. No accepted record was lost, no Client used a nonce twice, no DATA lay outside the slot that its Beacon announced, and each Client was heard in the last hour. 30 more runs in Rotation Mode, seeds 903331 to 903360, gave the same.

## Method

| Item | Value |
|---|---|
| Firmware | `src/` of `cf534d5d` |
| Test | `random_faults` in `test/test_virtual_bench/test_main.cpp`, committed as `49366237` |
| Platform | macOS on arm64, Apple clang, `-O2`, compiled with a script and not with PlatformIO |
| Command | The program ran with `ADAPTIVE_LORA_RANDOM_FAULTS=903201,903224` and two more parts of 24 seeds. With PlatformIO, not run here: `ADAPTIVE_LORA_RANDOM_FAULTS=903201,903272 .pio/build/native/program` after `pio test -e native -f test_virtual_bench --without-testing` |
| Length | 4 h of simulated time: 2 h with faults, then 2 h without |
| Faults | By `seed % 5`: restart (14 runs), outage (15 runs), loss (15 runs), all three (14 runs), restart and outage (14 runs). Restarts of any board, some of them within 20 s of each other. Outages of one Client or of all, in both directions, 30 s to 1 h. Loss up to 40 % of the Beacons and of the DATA |
| Queue | Flash queue in each board, the default |

At the end each record that a Client accepted must be at the application or in the flash of that Client. Each DATA is checked when it goes on air: owner, SF, start and end of its slot, and the nonce of its key.

**One run did not pass at first.** The runs used the test shortly before its commit. It then allowed no late or missing completion, and seed 903271 had one. A Gateway that hears nobody restarts its radio after 4,200 s. That is 560 frames, so the restart met a Beacon on air. `radio_supervisor.h` allows this loss of one packet. The committed test allows at most one such event for each radio restart of the Gateway. Seed 903271 was run again with it and passed. The other 71 passed with the stricter test.

**Allowed overlaps.** After a restart of the Gateway a Client that heard no new Beacon goes on in the frames of the old session (ERR-292). `grid_overlaps` counts packets of two sessions that met outside the open slots: 7 in 5 runs. An overlap within one session stops the test, and none occurred.

**Limits.** A radio model without capture, a flash without faults, and clocks that differ by at most 49 ppm each. The seeds are used now.

## Adaptive Mode

`beacon_loss` and `data_loss` are in 1/1000. `in_flash` counts accepted records that still waited at the end, `refused` samples that a full queue refused, `repeats` records that the application got once more, and `last_heard_s` the longest time since the last new record of a Client. In sum: 89,002 DATA, 78,643 records at the application, 246 restarts and 116 outages.

| seed | kind | live | resets | outages | beacon_loss | data_loss | data | rescues | records | repeats | in_flash | refused | grid_overlaps | last_heard_s | late |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 903201 | outage | 1 | 0 | 5 | 0 | 0 | 343 | 28 | 304 | 0 | 6 | 172 | 0 | 29 | 0 |
| 903202 | loss | 5 | 0 | 0 | 337 | 21 | 548 | 3 | 406 | 0 | 0 | 0 | 0 | 494 | 0 |
| 903203 | all three | 2 | 13 | 1 | 286 | 104 | 143 | 3 | 96 | 6 | 0 | 0 | 2 | 248 | 0 |
| 903204 | restart, outage | 12 | 10 | 5 | 0 | 0 | 2151 | 251 | 1780 | 0 | 2 | 1121 | 0 | 120 | 0 |
| 903205 | restart | 3 | 10 | 0 | 0 | 0 | 434 | 0 | 398 | 4 | 23 | 606 | 0 | 15 | 0 |
| 903206 | outage | 12 | 0 | 1 | 0 | 0 | 784 | 11 | 757 | 0 | 1 | 10 | 0 | 592 | 0 |
| 903207 | loss | 8 | 0 | 0 | 151 | 384 | 1986 | 0 | 1581 | 0 | 37 | 1846 | 0 | 57 | 0 |
| 903208 | all three | 9 | 4 | 5 | 175 | 214 | 1459 | 75 | 1165 | 0 | 0 | 517 | 0 | 292 | 0 |
| 903209 | restart, outage | 5 | 5 | 1 | 0 | 0 | 1956 | 1 | 1898 | 7 | 2 | 157 | 2 | 47 | 0 |
| 903210 | restart | 4 | 6 | 0 | 0 | 0 | 367 | 0 | 354 | 0 | 6 | 249 | 1 | 526 | 0 |
| 903211 | outage | 1 | 0 | 2 | 0 | 0 | 65 | 15 | 48 | 0 | 0 | 1 | 0 | 89 | 0 |
| 903212 | loss | 7 | 0 | 0 | 235 | 258 | 873 | 0 | 615 | 0 | 1 | 10 | 0 | 284 | 0 |
| 903213 | all three | 4 | 3 | 1 | 213 | 233 | 528 | 22 | 402 | 0 | 1 | 57 | 0 | 149 | 0 |
| 903214 | restart, outage | 5 | 6 | 3 | 0 | 0 | 387 | 20 | 333 | 1 | 0 | 7 | 1 | 234 | 0 |
| 903215 | restart | 5 | 5 | 0 | 0 | 0 | 1099 | 0 | 1065 | 1 | 0 | 16 | 0 | 73 | 0 |
| 903216 | outage | 9 | 0 | 1 | 0 | 0 | 1933 | 0 | 1881 | 0 | 3 | 70 | 0 | 224 | 0 |
| 903217 | loss | 10 | 0 | 0 | 259 | 327 | 1503 | 0 | 1105 | 0 | 22 | 955 | 0 | 284 | 0 |
| 903218 | all three | 9 | 7 | 1 | 333 | 361 | 1213 | 1 | 848 | 20 | 2 | 345 | 0 | 268 | 0 |
| 903219 | restart, outage | 12 | 3 | 3 | 0 | 0 | 494 | 2 | 478 | 0 | 0 | 0 | 0 | 524 | 0 |
| 903220 | restart | 12 | 3 | 0 | 0 | 0 | 2459 | 0 | 2440 | 0 | 2 | 55 | 0 | 547 | 0 |
| 903221 | outage | 1 | 0 | 3 | 0 | 0 | 120 | 15 | 99 | 0 | 0 | 22 | 0 | 97 | 0 |
| 903222 | loss | 3 | 0 | 0 | 328 | 392 | 416 | 0 | 290 | 0 | 16 | 581 | 0 | 96 | 0 |
| 903223 | all three | 2 | 3 | 4 | 67 | 85 | 170 | 10 | 131 | 1 | 0 | 14 | 0 | 205 | 0 |
| 903224 | restart, outage | 7 | 7 | 1 | 0 | 0 | 625 | 63 | 553 | 0 | 0 | 122 | 0 | 532 | 0 |
| 903225 | restart | 7 | 9 | 0 | 0 | 0 | 1884 | 0 | 1754 | 17 | 0 | 186 | 0 | 81 | 0 |
| 903226 | outage | 12 | 0 | 1 | 0 | 0 | 2052 | 7 | 1985 | 0 | 1 | 137 | 0 | 547 | 0 |
| 903227 | loss | 5 | 0 | 0 | 332 | 132 | 698 | 0 | 522 | 0 | 0 | 12 | 0 | 540 | 0 |
| 903228 | all three | 10 | 5 | 3 | 139 | 274 | 652 | 75 | 446 | 0 | 22 | 466 | 0 | 576 | 0 |
| 903229 | restart, outage | 9 | 8 | 4 | 0 | 0 | 1191 | 60 | 1008 | 0 | 2 | 234 | 0 | 254 | 0 |
| 903230 | restart | 11 | 4 | 0 | 0 | 0 | 1432 | 0 | 1411 | 0 | 1 | 9 | 0 | 531 | 0 |
| 903231 | outage | 11 | 0 | 2 | 0 | 0 | 440 | 43 | 359 | 0 | 0 | 0 | 0 | 569 | 0 |
| 903232 | loss | 10 | 0 | 0 | 64 | 282 | 1106 | 0 | 924 | 0 | 0 | 155 | 0 | 284 | 0 |
| 903233 | all three | 12 | 9 | 3 | 195 | 228 | 4831 | 15 | 4036 | 0 | 60 | 1899 | 0 | 29 | 0 |
| 903234 | restart, outage | 5 | 6 | 5 | 0 | 0 | 333 | 29 | 277 | 2 | 0 | 60 | 0 | 568 | 0 |
| 903235 | restart | 3 | 3 | 0 | 0 | 0 | 562 | 0 | 533 | 3 | 8 | 268 | 0 | 205 | 0 |
| 903236 | outage | 12 | 0 | 2 | 0 | 0 | 2335 | 180 | 2046 | 0 | 0 | 369 | 0 | 104 | 0 |
| 903237 | loss | 9 | 0 | 0 | 155 | 204 | 2020 | 0 | 1678 | 0 | 0 | 229 | 0 | 397 | 0 |
| 903238 | all three | 8 | 8 | 4 | 319 | 179 | 937 | 44 | 683 | 0 | 0 | 252 | 0 | 566 | 0 |
| 903239 | restart, outage | 10 | 2 | 4 | 0 | 0 | 2314 | 77 | 2076 | 0 | 1 | 369 | 0 | 269 | 0 |
| 903240 | restart | 9 | 3 | 0 | 0 | 0 | 1060 | 0 | 997 | 1 | 0 | 14 | 0 | 228 | 0 |
| 903241 | outage | 2 | 0 | 1 | 0 | 0 | 906 | 10 | 876 | 0 | 0 | 88 | 0 | 29 | 0 |
| 903242 | loss | 2 | 0 | 0 | 390 | 340 | 657 | 1 | 456 | 0 | 0 | 158 | 0 | 22 | 0 |
| 903243 | all three | 10 | 4 | 4 | 22 | 258 | 2888 | 180 | 2421 | 0 | 2 | 1068 | 0 | 360 | 0 |
| 903244 | restart, outage | 12 | 2 | 5 | 0 | 0 | 1138 | 202 | 861 | 0 | 1 | 201 | 0 | 472 | 0 |
| 903245 | restart | 2 | 3 | 0 | 0 | 0 | 74 | 0 | 72 | 1 | 0 | 0 | 0 | 329 | 0 |
| 903246 | outage | 12 | 0 | 3 | 0 | 0 | 1607 | 32 | 1534 | 0 | 0 | 102 | 0 | 269 | 0 |
| 903247 | loss | 11 | 0 | 0 | 254 | 286 | 836 | 0 | 626 | 2 | 32 | 1531 | 0 | 591 | 0 |
| 903248 | all three | 12 | 7 | 5 | 327 | 11 | 1007 | 115 | 694 | 0 | 0 | 193 | 0 | 254 | 0 |
| 903249 | restart, outage | 10 | 8 | 1 | 0 | 0 | 2041 | 8 | 1999 | 0 | 0 | 45 | 0 | 112 | 0 |
| 903250 | restart | 12 | 4 | 0 | 0 | 0 | 3839 | 0 | 3821 | 0 | 4 | 131 | 0 | 322 | 0 |
| 903251 | outage | 9 | 0 | 4 | 0 | 0 | 1673 | 137 | 1472 | 0 | 1 | 407 | 0 | 562 | 0 |
| 903252 | loss | 11 | 0 | 0 | 140 | 157 | 1136 | 0 | 974 | 0 | 22 | 830 | 0 | 592 | 0 |
| 903253 | all three | 6 | 4 | 1 | 318 | 242 | 228 | 4 | 142 | 0 | 0 | 0 | 0 | 592 | 0 |
| 903254 | restart, outage | 5 | 6 | 2 | 0 | 0 | 625 | 8 | 600 | 0 | 0 | 2 | 0 | 560 | 0 |
| 903255 | restart | 1 | 10 | 0 | 0 | 0 | 26 | 0 | 24 | 1 | 0 | 0 | 0 | 552 | 0 |
| 903256 | outage | 10 | 0 | 2 | 0 | 0 | 3071 | 113 | 2860 | 0 | 0 | 511 | 0 | 112 | 0 |
| 903257 | loss | 6 | 0 | 0 | 256 | 337 | 1155 | 0 | 833 | 3 | 15 | 662 | 0 | 119 | 0 |
| 903258 | all three | 8 | 8 | 1 | 224 | 61 | 459 | 1 | 384 | 0 | 0 | 0 | 0 | 254 | 0 |
| 903259 | restart, outage | 12 | 7 | 1 | 0 | 0 | 4665 | 0 | 4521 | 20 | 2 | 314 | 0 | 50 | 0 |
| 903260 | restart | 9 | 8 | 0 | 0 | 0 | 1568 | 0 | 1524 | 3 | 16 | 129 | 0 | 516 | 0 |
| 903261 | outage | 8 | 0 | 4 | 0 | 0 | 1898 | 82 | 1750 | 0 | 2 | 319 | 0 | 291 | 0 |
| 903262 | loss | 2 | 0 | 0 | 236 | 202 | 489 | 0 | 409 | 0 | 8 | 346 | 0 | 59 | 0 |
| 903263 | all three | 5 | 9 | 1 | 87 | 315 | 610 | 34 | 462 | 2 | 14 | 632 | 1 | 309 | 0 |
| 903264 | restart, outage | 10 | 7 | 4 | 0 | 0 | 1086 | 18 | 1003 | 0 | 46 | 673 | 0 | 276 | 0 |
| 903265 | restart | 10 | 2 | 0 | 0 | 0 | 3642 | 0 | 3613 | 0 | 2 | 113 | 0 | 112 | 0 |
| 903266 | outage | 5 | 0 | 2 | 0 | 0 | 190 | 14 | 168 | 0 | 0 | 0 | 0 | 524 | 0 |
| 903267 | loss | 5 | 0 | 0 | 317 | 221 | 568 | 3 | 447 | 0 | 32 | 587 | 0 | 329 | 0 |
| 903268 | all three | 10 | 4 | 4 | 377 | 302 | 1040 | 57 | 745 | 3 | 56 | 2778 | 0 | 509 | 0 |
| 903269 | restart, outage | 1 | 8 | 3 | 0 | 0 | 324 | 0 | 309 | 2 | 0 | 176 | 0 | 6 | 0 |
| 903270 | restart | 12 | 3 | 0 | 0 | 0 | 1356 | 0 | 1345 | 0 | 28 | 991 | 0 | 322 | 0 |
| 903271 | outage | 9 | 0 | 3 | 0 | 0 | 1183 | 117 | 1040 | 0 | 0 | 408 | 0 | 82 | 1 |
| 903272 | loss | 8 | 0 | 0 | 291 | 18 | 1114 | 1 | 896 | 0 | 20 | 881 | 0 | 292 | 0 |

## Rotation Mode

| seed | kind | live | resets | outages | beacon_loss | data_loss | data | rescues | records | repeats | in_flash | refused | grid_overlaps | last_heard_s | late |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 903331 | outage | 5 | 0 | 3 | 0 | 0 | 264 | 0 | 236 | 0 | 7 | 402 | 0 | 288 | 0 |
| 903332 | loss | 6 | 0 | 0 | 13 | 17 | 387 | 0 | 373 | 0 | 11 | 0 | 0 | 171 | 0 |
| 903333 | all three | 12 | 8 | 1 | 62 | 355 | 380 | 0 | 286 | 8 | 2 | 0 | 0 | 550 | 0 |
| 903334 | restart, outage | 2 | 7 | 5 | 0 | 0 | 154 | 0 | 138 | 4 | 14 | 222 | 0 | 52 | 0 |
| 903335 | restart | 5 | 7 | 0 | 0 | 0 | 316 | 0 | 298 | 3 | 6 | 7 | 0 | 252 | 0 |
| 903336 | outage | 6 | 0 | 5 | 0 | 0 | 250 | 0 | 232 | 0 | 14 | 99 | 0 | 291 | 0 |
| 903337 | loss | 9 | 0 | 0 | 15 | 79 | 586 | 0 | 547 | 0 | 23 | 431 | 0 | 530 | 0 |
| 903338 | all three | 10 | 6 | 3 | 345 | 278 | 574 | 0 | 432 | 14 | 22 | 566 | 0 | 470 | 0 |
| 903339 | restart, outage | 11 | 4 | 2 | 0 | 0 | 543 | 0 | 509 | 0 | 20 | 26 | 0 | 531 | 0 |
| 903340 | restart | 10 | 5 | 0 | 0 | 0 | 1161 | 0 | 1152 | 0 | 55 | 422 | 0 | 59 | 0 |
| 903341 | outage | 9 | 0 | 5 | 0 | 0 | 277 | 0 | 276 | 0 | 2 | 14 | 0 | 417 | 0 |
| 903342 | loss | 10 | 0 | 0 | 346 | 248 | 572 | 0 | 384 | 0 | 0 | 0 | 0 | 402 | 0 |
| 903343 | all three | 8 | 4 | 1 | 374 | 107 | 365 | 0 | 263 | 0 | 1 | 0 | 0 | 288 | 0 |
| 903344 | restart, outage | 4 | 6 | 2 | 0 | 0 | 398 | 0 | 360 | 4 | 29 | 1227 | 0 | 50 | 0 |
| 903345 | restart | 7 | 6 | 0 | 0 | 0 | 830 | 0 | 766 | 13 | 49 | 2654 | 0 | 32 | 0 |
| 903346 | outage | 1 | 0 | 2 | 0 | 0 | 103 | 0 | 88 | 0 | 7 | 403 | 0 | 66 | 0 |
| 903347 | loss | 10 | 0 | 0 | 358 | 173 | 828 | 0 | 547 | 0 | 25 | 458 | 0 | 539 | 0 |
| 903348 | all three | 11 | 7 | 1 | 399 | 292 | 1388 | 0 | 829 | 0 | 55 | 806 | 0 | 284 | 0 |
| 903349 | restart, outage | 6 | 4 | 1 | 0 | 0 | 382 | 0 | 368 | 3 | 15 | 0 | 0 | 454 | 0 |
| 903350 | restart | 2 | 9 | 0 | 0 | 0 | 78 | 0 | 72 | 4 | 0 | 0 | 0 | 159 | 0 |
| 903351 | outage | 11 | 0 | 1 | 0 | 0 | 804 | 0 | 798 | 0 | 27 | 563 | 0 | 171 | 0 |
| 903352 | loss | 9 | 0 | 0 | 92 | 277 | 957 | 0 | 761 | 0 | 40 | 1213 | 0 | 177 | 0 |
| 903353 | all three | 12 | 10 | 3 | 354 | 382 | 1051 | 0 | 736 | 0 | 58 | 2402 | 0 | 170 | 0 |
| 903354 | restart, outage | 9 | 6 | 5 | 0 | 0 | 644 | 0 | 568 | 2 | 41 | 988 | 0 | 404 | 0 |
| 903355 | restart | 2 | 10 | 0 | 0 | 0 | 139 | 0 | 123 | 6 | 7 | 394 | 0 | 133 | 0 |
| 903356 | outage | 12 | 0 | 4 | 0 | 0 | 1045 | 0 | 968 | 0 | 59 | 2159 | 0 | 297 | 0 |
| 903357 | loss | 1 | 0 | 0 | 307 | 127 | 148 | 0 | 121 | 0 | 7 | 137 | 0 | 58 | 0 |
| 903358 | all three | 4 | 7 | 2 | 55 | 73 | 298 | 0 | 261 | 4 | 17 | 796 | 0 | 328 | 0 |
| 903359 | restart, outage | 5 | 9 | 5 | 0 | 0 | 234 | 0 | 211 | 0 | 0 | 9 | 0 | 179 | 0 |
| 903360 | restart | 6 | 10 | 0 | 0 | 0 | 321 | 0 | 309 | 4 | 15 | 757 | 0 | 571 | 0 |
