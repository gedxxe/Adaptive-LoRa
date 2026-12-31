# Independent stable-periodic model

This Python model checks normalized age for stable periodic reporting with one LoRa Gateway, 64 or 128 Clients and a latest-value queue. It uses the Python standard library and was run with Python 3.11.18.

## Provenance

[simulator_before_engine.py](simulator_before_engine.py) was written from Sections 3–5 and 8 of the [research report](../../docs/research/README.md) and [SCHEDULED_LINK.md](../../docs/en/SCHEDULED_LINK.md) at `a32f0ac`, before opening the study engine or its selector headers. The first paired results for the three 64-Client cells and the 128-Client 0.5% cell were saved before engine inspection. The remaining cells ran from the frozen source. Its SHA-256 is `3e3120000729eacdf2e38d655ff0187fb3602a33e40c63db0d175cc3b77fc94b`. The active simulator removes unused names and simplifies equivalent expressions. The smoke outputs agree byte for byte. The separate four-seed calendar tuning procedure was also fixed before engine inspection.

## Run from the repository root

```sh
python tools/independent_model/simulator.py > first.csv
python tools/independent_model/tune.py --initial first.csv > tuned.csv
python tools/independent_model/compare.py logs/test/iteration-090-wire-v9-runs.csv.gz tuned.csv
```

The first command uses seeds 50100–50109 and measures 20 h after a 4 h warm-up. It outputs 70 paired rows in reporting periods across seven cells. Use `--size 64 --duty 0.01` to select one cell, or `--hours .3 --warm .05 --seeds 1` for a short smoke run. The tuner keeps the Adaptive ages and evaluates 36 fixed-calendar settings per cell on development seeds 50000–50003. It evaluates only the winning setting on the 10 comparison seeds. The comparison uses 40 published seeds and reports arithmetic mean ages with two-sided 95% t intervals and paired geometric age ratios with intervals on the log scale. [Commands and expected output](../../docs/research/EXPERIMENTS.md#independent-stable-periodic-model)

The adaptive arm uses frame-rounded pacing, modeled acknowledgments and boot echoes, one pending record per Client, and per-span open-slot backoff. The fixed arm packs weighted tickets into continuous airtime between syncs. Placement uses link class and period. A Client consults its phase when the slot starts. Assumptions include Gaussian per-link fading, a 1 dB decode scale, a common 1.168 s pacing deduction and a fixed first sync. RF timing and range are NOT MEASURED.

## Recorded rows

- [First calendar](../../logs/test/iteration-092-independent-model-first.csv) and [independently tuned calendar](../../logs/test/iteration-092-independent-model-tuned.csv) use the frozen Adaptive results. With the tuned calendar, the adaptive age is 3.2% to 8.9% lower in six cells and 11.3% higher at 128 Clients and 0.5%. The first calendar's interval includes equality at 128 Clients and 0.5%.
- [Calendar sensitivity](../../logs/test/iteration-092-independent-model-calendar-sensitivity.csv) was run after engine inspection on ten seeds per cell. Columns are cumulative. After the original calendar, reduce the decode scale to 0.75 dB, set published weights and SF steps and use two repeats, use a 15 s grid with a 32-slot cap and fixed per-frame control overhead, switch from frame spacing to actual token credit, then protect the next sample when admitting repeats. The last calendar gives an adaptive/calendar ratio of 1.003 [0.996, 1.009] at 64 Clients and 1% when the initial adaptive ages are held fixed. That ratio has a decode scale of 1.0 dB on the adaptive side and 0.75 dB on the other. With 0.75 dB on both sides it is 0.990 [0.984, 0.997]. The same comparison at 128 Clients gives 0.930 at 1%, 0.917 at 2%, 0.898 without a limit, no difference at 0.7% (0.992 [0.968, 1.017]) and 1.117 at 0.5% ([iteration 102](../../logs/test/iteration-102-calendar-retuned.md)).
- [Adaptive sensitivity](../../logs/test/iteration-092-independent-model-adaptive-sensitivity.csv) was run after engine inspection on seeds 50100–50103 at 128 Clients and 0.5% and 1%. Each variant changes one rule from the original. The variants use a 0.75 dB decode scale, preserve the sample phase when advancing an overdue due time, or use separate Gateway and Client burst depths in the spacing forecast.

The [published engine rules](../experiments/engine/README.md#model-rules-that-the-report-leaves-out) specify the reference parameters. The sensitivity rows capture the effect of selected changes to the independent simulation. The first and tuned rows retain the text-only assumptions.

The files are licensed GPL-3.0-only.
