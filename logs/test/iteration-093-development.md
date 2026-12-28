# Wave 093, development of the schedule for wire v10

Exploration before the confirming run. Unless a line says otherwise the evidence class is `MODEL`. Nothing here was measured on air.

## Corrections to earlier logs

Dated 2026-12-29. The logs themselves stay as they were written. Each point was checked against the archived source or output that it names.

| Log | It says | Correction |
|---|---|---|
| [Fairness review](iteration-092-fairness-review.md), packet length | Reception probability to the power of length / 81 B | Two scales. Scheduled DATA uses bytes / 81. The adaptive Beacon uses its airtime over that of 32 B DATA at SF9. A control packet without a given length, the sync of the calendar, uses a fixed exponent of 1.4. Source: `tools/experiments/exploration-092/fairness/patch.py` at `9e9f41b`. The ratio 0.938 is against the calendar of the study, tuned again (`a3.out`, same commit). |
| [Repeat filter and flash store](iteration-092-record-filter-and-store.md), column "Offered twice" | Records offered twice | The program counts every offer after the first, so the column is "Repeat offers". With 4 Clients and 3 s the six outputs hold 14 repeat offers and 10,671 distinct records, with 15 s the four outputs hold 0 and 7,256. Source: `test/exploration-092/vb2.cpp` at `0c74b3b`. |
| The same, cut erase | "serial 70, 2,000 trials" | The fixture labeled 70 makes 70 alternating appends and removals and appends once more to the empty store. It ran 2,000 trials for each probability. The archive has the program but not its raw output, so the percentages could not be checked again. Source: `poc2.cpp`, same commit. |
