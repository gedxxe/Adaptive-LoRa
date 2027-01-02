# Independent stable-periodic model

This standard-library Python simulator checks whether the age comparison survives a separate implementation. It models one LoRa Gateway, 64 or 128 periodic Clients and a latest-value queue. With matched 0.75 dB decoding curves and a detailed static TDMA baseline, the ratio with 128 Clients at 0.7 % is 0.992 [0.968, 1.017]. The result leaves the comparison open where the main engine shows younger data with adaptive TDMA. The simulator covers stable traffic. Network performance on air is NOT MEASURED. The archived filenames use calendar for static TDMA. [Matched-curve follow-up](../../logs/test/iteration-102-calendar-retuned.md)

## Provenance

The [frozen simulator](simulator_before_engine.py) and four-seed tuning procedure were written from Sections 3–5 and 8 of the report and scheduled-link specification at `a32f0ac`, before inspecting the study engine or selector headers. The three 64-Client comparisons and the 128-Client comparison at 0.5 % were saved before inspection. The other cells ran from the frozen source, SHA-256 `3e3120000729eacdf2e38d655ff0187fb3602a33e40c63db0d175cc3b77fc94b`. The active simulator simplifies that source and agrees byte for byte in the smoke outputs. The recorded run used Python 3.11.18. [Archived specification](https://github.com/gedxxe/Adaptive-LoRa/blob/a32f0ac/docs/en/SCHEDULED_LINK.md)

## Run from the repository root

```sh
python tools/independent_model/simulator.py > first.csv
python tools/independent_model/tune.py --initial first.csv > tuned.csv
python tools/independent_model/compare.py logs/test/iteration-090-wire-v9-runs.csv.gz tuned.csv
```

The simulator writes 70 paired rows across seven cells, using seeds 50100–50109 and measuring 20 h after a 4 h warm-up. Use `--size 64 --duty 0.01` to select one cell or `--hours .3 --warm .05 --seeds 1` for a smoke run. The tuner keeps the adaptive ages and chooses from 36 static TDMA settings per cell on seeds 50000–50003. It evaluates each winner on the 10 comparison seeds. The comparison also reads the 40 seeds from the wire v9 archive. It reports arithmetic mean ages and paired geometric age ratios, with two-sided 95 % t intervals on the corresponding scales. [Commands and expected output](../../docs/research/EXPERIMENTS.md#independent-stable-periodic-model)

The adaptive arm rounds pacing to frames and models acknowledgments, boot echoes and per-span open-slot backoff. The static table packs slots by link class and period into the time between syncs. A Client consults its sample phase when its slot starts. Both arms assume Gaussian per-link fading, a 1 dB decode scale, a common 1.168 s pacing deduction and a fixed first sync. [Study engine assumptions](../experiments/engine/README.md#model-rules-that-the-report-leaves-out)

## Recorded rows

- **Original comparison.** With independent tuning, the adaptive age was 3.2 % to 8.9 % lower in six cells and 11.3 % higher at 128 Clients and 0.5 %. The original baseline interval in that last cell includes 1. [Original baseline](../../logs/test/iteration-092-independent-model-first.csv) · [Tuned baseline](../../logs/test/iteration-092-independent-model-tuned.csv)
- **Static TDMA sensitivity.** Ten seeds per cell after engine inspection. The changes are cumulative: 0.75 dB decoding, published weights and SF steps with two repeats, a 15 s grid with a 32-slot cap and control overhead, token credit in place of frame spacing, and repeat admission that protects the next sample. At 64 Clients and 1 %, the ratio is 1.003 [0.996, 1.009] with decoding widths of 1.0 dB for adaptive TDMA and 0.75 dB for static TDMA. With 0.75 dB on both sides it is 0.990 [0.984, 0.997]. With 128 Clients, the matched-curve ratios are 1.117 at 0.5 %, 0.992 at 0.7 %, 0.930 at 1 %, 0.917 at 2 % and 0.898 without a limit. [Sensitivity rows](../../logs/test/iteration-092-independent-model-calendar-sensitivity.csv) · [Matched curves](../../logs/test/iteration-102-calendar-retuned.md)
- **Adaptive sensitivity.** Seeds 50100–50103 at 128 Clients and 0.5 % and 1 %. Change one rule at a time: the decode scale to 0.75 dB, phase preservation after an overdue slot, or separate burst depths for Gateway and Client spacing. [Rows](../../logs/test/iteration-092-independent-model-adaptive-sensitivity.csv)

The files are licensed GPL-3.0-only.
