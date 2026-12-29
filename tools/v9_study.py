# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""# Plan 6. When feedback pays under a Gateway airtime limit

Evidence class MODEL. Radio timing and range are NOT MEASURED.

## Question and design

Under what combinations of airtime limit, load and link conditions does a
feedback schedule give younger data at a single-radio Gateway? The result is
the cellwise ratio map, including cells where the calendar or random access wins.

The main plane has 16, 64 and 128 Clients at 0.5%, 0.7%, 1%, 2%, 5%, 10% and
without a transmit-time limit. The 0.7% point resolves the transition between
0.5% and 1% seen in development. The 21 cells use periodic traffic (20% at 60 s
and 80% at 900 s in expectation), permanent power and one pending record
replaced by each new sample. The nominal link mix over SF7–10 is
(0.55, 0.25, 0.15, 0.05).

Eight anchors get seven one-factor changes each. The anchors, written as
(Client count, limit in percent), are (16, 0.7), (16, 2), (64, 0.5), (64, 1),
(64, 2), (128, 0.7), (128, 2) and (128, no limit). These span the anticipated
crossing, the load extremes and the high-load unlimited case. The 77 cells
separate the effect of each change and keep the study short. They cannot
estimate interactions between changes.

- Periodic log-uniform periods from 60 to 2,860 s, matched to the expected
  rate of 15.2 samples per Client-hour.
- Poisson arrivals with unchanged configured periods. The engine supports
  jitter on radio launch and lacks jitter on sample arrivals.
- Weaker links with mix (0.15, 0.15, 0.25, 0.45).
- Half of the Clients assigned to eight power groups with mean 4 h on and 4 h
  off and up to 60 s boot spread.
- Link drift of 1 dB per square root hour via the random-walk channel.
- Extra Beacon loss 0.1 plus temporary blockage (0.25 events/h, 900 s mean, 25 dB).
- A queue of eight. Wire v9 sends the newest record first, then older records.
  Wire v8 uses FIFO. Queues start empty and clear on Client power loss.

Each run simulates 24 hours and discards the first four. All arms share the
traffic, link and power seeds, 32 B payload, airtime limit for each role,
2 s watchdog reserve and paced duty accounting. The limits are model
parameters. The unlimited cell uses the engine's no-duty profile.
Comparisons use common seeds. Each format uses its own frame and launch grid,
so decode draws at equal wall time can differ. The v9 open-slot model
treats every collision as a loss. The ALOHA baselines can capture the
stronger packet, which favors those baselines under contention. The
handshake-format ALOHA DATA is 80 B for a 32 B payload. Scheduled DATA
is 81 B. At SF9 the resulting airtimes are 451.584 and 472.064 ms.

## Arms and tuning

| Arm | Rule |
|---|---|
| v9 | Adaptive table, open slots and feedback |
| request | Same frame with `v9_order=request`, a CFDAMA-inspired due-time and revisit-order reference |
| no-open | v9 with open access disabled, retaining the reserved layout |
| fixed-span | v9 with a 16-frame table and idle time when airtime requires it |
| no-repeat | v9 with one slot for each table entry |
| short-span | no-repeat with spans of at most 16 frames |
| no-hint | v9 without next-sample announcements, so every Client is served as one with irregular samples |
| no-outer-loop | v9 with OUTER_LOOP bias updates disabled, retaining SNR-based SF selection |
| v8 | Adaptive Mode and OUTER_LOOP |
| calendar | Free-running fixed TDMA with known initial modeled links, known report periods and paced sync |
| even-calendar | The same without the periods: every Client gets the same number of slots |
| aloha | Pure ALOHA without Gateway transmission |
| slotted | ALOHA with the engine's paced sync Beacon and unslotted fallback without a valid reference |

Tune calendar, pure ALOHA and slotted ALOHA independently in every cell.
Every setting runs the full 24 h. The calendar has repeats 0–2, fixed SF
steps 0–2 (0–3 for drift) and slots in proportion to period^0, period^-0.5
or period^-1. The even calendar has the same without the periods. Each ALOHA
arm has SF7–10, delay bounds 0, 5 and 15 s, one to four sends and gaps of 5,
20 and 60 s between sends. In the queue-of-eight cells the search includes
both orders. For ALOHA, disabling newest-first uses the engine's unqueued
implementation. In one-record cells use each baseline's default behavior.

Rank all settings by geometric mean normalized age with seeds 1–4, the best
eight with seeds 1–16 and the best three with seeds 1–60. Break ties by the
numeric setting tuple. Commit the winners in FROZEN_SETTINGS before confirmation.

The first confirming run (seeds 9600–9639, commit c68729b) used an ALOHA
search that ranked runs of 6 h with a 20 s gap only. It dropped the best
settings of some cells, and ALOHA was up to 23 % too old there (ERR-229).
The second run (seeds 9700–9739, commit e486901) had new settings, new seeds
and a family for drifting links. Its figure showed the adaptive schedule older
at 5 % than at 2 % with 128 Clients: the code could prefer a short table that
left known samples out (ERR-232). The third run has the corrected rule and new
seeds. Settings of the baselines, cells, arms, tests and hypotheses are those
of the second run. The earlier results were known.

Exploration uses seeds 1–20, which overlap the tuning set. Benchmarking
uses seeds 1 and 2 for the complete design and scales elapsed time by 20.
Confirmation uses paired seeds 9800–9839 and requires `--confirm`. Keep
held-out seeds out of every setting or hypothesis decision.

## Outcomes and hypotheses

The primary outcome is normalized age from equation (4), over the time with
power and reset at power-on. Secondary metrics are the geometric mean over the
Clients of their normalized age (a few Clients out of range cannot decide it),
distinct delivered share,
the 95th percentile across Clients of their mean powered normalized age,
Gateway transmit seconds per hour and mean Client transmit seconds per hour.

For each cell and comparator, subtract the log of comparator age from the
log of v9 age within each seed. Report the exponential of the mean difference
and its paired two-sided 95% Student interval. One-sided tests compare the
mean difference to zero. Apply Holm correction within each family at 0.05.
A family prediction holds only if every listed comparison passes its
adjusted test. Other ratios describe the map.

Hypotheses are specified after exploration and before the confirming run.

## Reproduction

Build the engine as stated in tools/experiments/engine/README.md.
On a host with six logical cores use up to four jobs. Each study command
writes its own output directory.

```sh
lockf -k /tmp/al-heavy.lock python -m tools.v9_study .pio/engine/lora_experiment --tune --out .pio/v9-tune --jobs 4
lockf -k /tmp/al-heavy.lock python -m tools.v9_study .pio/engine/lora_experiment --benchmark --out .pio/v9-benchmark --jobs 4
lockf -k /tmp/al-heavy.lock python -m tools.v9_study .pio/engine/lora_experiment --explore --out .pio/v9-explore --jobs 4
```

After the supervisor freezes the plan, the confirming command uses the
same embedded table and replaces `--explore --out .pio/v9-explore` with
`--confirm --out .pio/v9-confirm`. The runner records seed rows, paired
ratios, within-family tests and run metadata. Keep the confirming run
separate from exploration and tuning.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import gzip
import hashlib
import itertools
import json
import math
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile
import time

from tools.experiments.stats import holm_bonferroni
from tools.v8_study import directional_p, pool_ratios, ratio_interval, read_row


TUNE_SEEDS = range(1, 61)
EXPLORE_SEEDS = range(1, 21)
BENCHMARK_SEEDS = range(1, 3)
HELD_OUT_SEEDS = range(9800, 9840)  # The first run used 9600 to 9639, the second 9700 to 9739.
LIMITS = {"05": 5000, "07": 7000, "1": 10000, "2": 20000, "5": 50000,
          "10": 100000, "none": None}
HOURS = 24
TUNE_STAGES = (("screen", range(1, 5), 8), ("narrow", range(1, 17), 3), ("final", TUNE_SEEDS, 1))
ANCHORS = ("16-07", "16-2", "64-05", "64-1", "64-2", "128-07", "128-2", "128-none")
VARIANTS = {
    "log": {"period_mix": "log_uniform:60:2860"},
    "poisson": {"traffic": "poisson"},
    "weak": {"rf": "sf_mix:0.15:0.15:0.25:0.45"},
    "outage": {"machine_power": "8:0.5:4:4:60"},
    "drift": {"link_dynamics": "random_walk:1.0"},
    "loss": {"control_loss": 0.1, "blockage": "temporary:0.25:900:25"},
    "queue8": {"queue_depth": 8, "count_refused": 1},
}
COMMON = {
    "hours": HOURS, "warmup_fraction": 1 / 6, "payload": "fixed:32", "payload_ceiling": 32,
    "period_mix": "two_class:60:900:0.2", "rf": "sf_mix:0.55:0.25:0.15:0.05",
    "traffic": "periodic", "machine_power": "1:0:4:4:0", "power_detail": 1,
    "paced_duty": 1, "tx_watchdog_reserve": 1, "queue_depth": 0,
}
CELLS = {}
for clients, (limit, ppm) in itertools.product((16, 64, 128), LIMITS.items()):
    profile = {"profile": "US_FCC_15_249"} if ppm is None else {
        "profile": "MODEL_DUTY", "model_duty_ppm": ppm,
    }
    CELLS[f"{clients}-{limit}"] = {**COMMON, "clients": clients, **profile}
PLANE = tuple(CELLS)
for anchor, (name, changes) in itertools.product(ANCHORS, VARIANTS.items()):
    CELLS[f"{anchor}-{name}"] = CELLS[anchor] | changes

ARMS = {
    "v9": ("ADAPTIVE", "OUTER_LOOP", {"frame_format": "v9"}),
    "request": ("ADAPTIVE", "OUTER_LOOP", {"frame_format": "v9", "v9_order": "request"}),
    "no-open": ("ADAPTIVE", "OUTER_LOOP", {"frame_format": "v9", "v9_open": 0}),
    "fixed-span": ("ADAPTIVE", "OUTER_LOOP",
                   {"frame_format": "v9", "v9_frames_min": 16, "v9_frames_max": 16}),
    "no-repeat": ("ADAPTIVE", "OUTER_LOOP", {"frame_format": "v9", "v9_repeat": 0}),
    "short-span": ("ADAPTIVE", "OUTER_LOOP", {"frame_format": "v9", "v9_repeat": 0, "v9_frames_max": 16}),
    "no-hint": ("ADAPTIVE", "OUTER_LOOP", {"frame_format": "v9", "v8_next_hint": 0}),
    "no-outer-loop": ("ADAPTIVE", "OUTER_LOOP", {"frame_format": "v9", "v8_outer_loop": 0}),
    "v8": ("ADAPTIVE", "OUTER_LOOP", {"frame_format": "v8"}),
    "calendar": ("FIXED_TDMA", "FIXED_LINK", {"frame_format": "v8"}),
    "even-calendar": ("FIXED_TDMA", "FIXED_LINK", {"frame_format": "v8"}),
    "aloha": ("ALOHA", "FIXED_LINK", {"frame_format": "handshake"}),
    "slotted": ("ALOHA", "FIXED_LINK", {"frame_format": "handshake", "aloha_slotted": 1}),
}
BASELINES = ("calendar", "even-calendar", "aloha", "slotted")
POISSON = tuple(f"{anchor}-poisson" for anchor in ANCHORS)
DRIFT = tuple(f"{anchor}-drift" for anchor in ANCHORS)
CROWDED = tuple(f"{n}-{limit}" for n in (64, 128) for limit in ("1", "2", "5", "10", "none"))
STRICT = ("64-05", "128-05", "128-07")  # Here a Beacon has to serve many samples.
CHANGED = tuple(f"{anchor}-{change}" for anchor in ("64-2", "128-2", "128-none") for change in ("log", "outage", "loss"))
POOLED = {PLANE: "plane-pooled", POISSON: "poisson-pooled", STRICT: "strict-pooled"}
# (cell labels, comparator arm, direction of v9 against comparator). Each family has its own Holm correction.
# Written from the exploring seeds 1 to 20, before a run with a held-out seed.
HYPOTHESES = {
    # With 64 or more Clients and a limit of 1 % or more, or 0.7 % with 128 Clients, the feedback pays for its
    # Beacons, although the calendar knows all links and periods. At 0.5 % it does not.
    "calendar": tuple(((cell,), "calendar", "younger") for cell in (*CROWDED, "128-07")) +
                tuple(((cell,), "calendar", "older") for cell in ("64-05", "128-05")),
    # The same with other periods, power losses and lost Beacons.
    "changed": tuple(((cell,), "calendar", "younger") for cell in CHANGED),
    # A calendar that does not know the periods.
    "even-calendar": tuple(((cell,), "even-calendar", "younger") for cell in (*CROWDED, "64-07", "128-07")),
    # A Client with irregular samples cannot announce the next one.
    "irregular": tuple(((cell,), "calendar", "older") for cell in POISSON),
    "aloha": tuple(((cell,), arm, "younger") for cell in (*CROWDED, "64-05", "64-07", "128-05", "128-07")
                   for arm in ("aloha", "slotted")),
    # What each part adds on average. The map shows the cells in which it does not help.
    "parts": ((PLANE, "no-hint", "younger"), (PLANE, "fixed-span", "younger"), (PLANE, "no-open", "younger"),
              (POISSON, "no-open", "younger"), (STRICT, "no-repeat", "younger"), (STRICT, "short-span", "younger"),
              (PLANE, "request", "equivalent")),
    # Clients that drift out of the range of the Beacon dominate the mean. A calendar goes on at SF10 without a Beacon.
    "drift": tuple(((cell,), "calendar", "older") for cell in DRIFT),
}
ORDER_EQUIVALENCE = (0.99, 1.01)

LEAD = "v9"
FIELDS = {
    "age": "powered_age_norm", "typical_age": "typical_age", "p95_client_age": "p95_age_norm",
    "delivery": "app_delivery_ratio", "gateway_tx_s_h": "gw_tx_s_per_h",
    "client_tx_s_h": "client_tx_s_per_h_mean",
}


def git(*arguments):
    return subprocess.check_output(["git", *arguments], cwd=Path(__file__).resolve().parents[1], text=True).strip()


def design_id():
    """What the tuned settings depend on."""
    design = (CELLS, {arm: ARMS[arm] for arm in BASELINES}, HOURS, [(name, list(seeds), keep) for name, seeds, keep in TUNE_STAGES], list(HELD_OUT_SEEDS))
    return hashlib.sha256(json.dumps(design, sort_keys=True).encode("ascii")).hexdigest()


# Calendar tuples are repeats, SF steps, newest-first, weight of the period.
# ALOHA tuples are SF, delay bound (s), sends, gap (s), newest-first.
FROZEN_SETTINGS = {
    "design_sha256": "44c3e7ff800de8c5c2ce86cee35ad659b1b55cd7e837efa465adb1397f6db7d8",
    "seed_range": [1, 60],
    "settings": {
        "16-05": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 4, 60, 0), "slotted": (9, 5, 4, 60, 0)},
        "16-07": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 60, 0), "slotted": (9, 5, 3, 60, 0)},
        "16-1": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 60, 0), "slotted": (9, 5, 4, 60, 0)},
        "16-2": {"calendar": (2, 1, 0, 0.5), "even-calendar": (2, 1, 0, 0), "aloha": (9, 5, 4, 20, 0), "slotted": (9, 5, 4, 20, 0)},
        "16-5": {"calendar": (2, 1, 0, 0.5), "even-calendar": (2, 1, 0, 0), "aloha": (9, 5, 4, 20, 0), "slotted": (9, 5, 4, 20, 0)},
        "16-10": {"calendar": (2, 1, 0, 0.5), "even-calendar": (2, 1, 0, 0), "aloha": (9, 5, 4, 5, 0), "slotted": (9, 5, 4, 5, 0)},
        "16-none": {"calendar": (2, 1, 0, 0.5), "even-calendar": (2, 1, 0, 0), "aloha": (9, 5, 4, 5, 0), "slotted": (10, 5, 4, 5, 0)},
        "64-05": {"calendar": (2, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 2, 60, 0), "slotted": (9, 15, 2, 60, 0)},
        "64-07": {"calendar": (2, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "64-1": {"calendar": (2, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "64-2": {"calendar": (2, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 60, 0), "slotted": (9, 5, 4, 20, 0)},
        "64-5": {"calendar": (2, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "64-10": {"calendar": (2, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 60, 0), "slotted": (9, 5, 4, 20, 0)},
        "64-none": {"calendar": (2, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 60, 0), "slotted": (9, 5, 4, 20, 0)},
        "128-05": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (8, 5, 4, 60, 0), "slotted": (9, 15, 2, 60, 0)},
        "128-07": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "128-1": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "128-2": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "128-5": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "128-10": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "128-none": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "16-07-log": {"calendar": (2, 0, 0, 0), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 2, 20, 0), "slotted": (9, 0, 2, 20, 0)},
        "16-07-poisson": {"calendar": (1, 0, 0, 0), "even-calendar": (1, 0, 0, 0), "aloha": (9, 5, 2, 20, 0), "slotted": (9, 0, 2, 20, 0)},
        "16-07-weak": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 4, 60, 0), "slotted": (9, 5, 4, 60, 0)},
        "16-07-outage": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 4, 60, 0), "slotted": (9, 5, 4, 60, 0)},
        "16-07-drift": {"calendar": (2, 2, 0, 0.5), "even-calendar": (2, 2, 0, 0), "aloha": (10, 5, 2, 20, 0), "slotted": (10, 5, 4, 60, 0)},
        "16-07-loss": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 4, 60, 0), "slotted": (9, 5, 4, 60, 0)},
        "16-07-queue8": {"calendar": (2, 0, 1, 0.5), "even-calendar": (2, 0, 1, 0), "aloha": (9, 5, 3, 60, 0), "slotted": (9, 5, 3, 60, 0)},
        "16-2-log": {"calendar": (2, 1, 0, 0.5), "even-calendar": (2, 1, 0, 0), "aloha": (9, 5, 3, 20, 0), "slotted": (9, 5, 3, 20, 0)},
        "16-2-poisson": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 20, 0), "slotted": (9, 5, 3, 20, 0)},
        "16-2-weak": {"calendar": (2, 1, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (10, 5, 3, 60, 0), "slotted": (10, 5, 3, 60, 0)},
        "16-2-outage": {"calendar": (2, 1, 0, 0.5), "even-calendar": (2, 1, 0, 0), "aloha": (9, 5, 4, 20, 0), "slotted": (9, 5, 4, 20, 0)},
        "16-2-drift": {"calendar": (2, 3, 0, 0.5), "even-calendar": (2, 2, 0, 0), "aloha": (10, 5, 4, 60, 0), "slotted": (10, 5, 4, 60, 0)},
        "16-2-loss": {"calendar": (2, 2, 0, 0.5), "even-calendar": (2, 1, 0, 0), "aloha": (9, 5, 4, 60, 0), "slotted": (9, 5, 4, 20, 0)},
        "16-2-queue8": {"calendar": (2, 1, 1, 0.5), "even-calendar": (2, 1, 1, 0), "aloha": (9, 5, 4, 20, 1), "slotted": (9, 5, 4, 60, 1)},
        "64-05-log": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 4, 5, 0), "slotted": (9, 5, 2, 20, 0)},
        "64-05-poisson": {"calendar": (1, 0, 0, 1), "even-calendar": (1, 0, 0, 0), "aloha": (9, 5, 4, 5, 0), "slotted": (9, 5, 2, 20, 0)},
        "64-05-weak": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 4, 60, 0), "slotted": (9, 15, 4, 60, 0)},
        "64-05-outage": {"calendar": (2, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 2, 60, 0), "slotted": (9, 5, 4, 60, 0)},
        "64-05-drift": {"calendar": (2, 2, 0, 0.5), "even-calendar": (2, 2, 0, 0), "aloha": (10, 15, 2, 20, 0), "slotted": (10, 15, 2, 20, 0)},
        "64-05-loss": {"calendar": (2, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 2, 60, 0), "slotted": (9, 15, 4, 60, 0)},
        "64-05-queue8": {"calendar": (2, 0, 1, 1), "even-calendar": (2, 0, 1, 0), "aloha": (9, 5, 2, 60, 0), "slotted": (9, 15, 2, 60, 0)},
        "64-1-log": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 5, 0), "slotted": (9, 5, 2, 20, 0)},
        "64-1-poisson": {"calendar": (1, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 4, 20, 0), "slotted": (9, 5, 4, 20, 0)},
        "64-1-weak": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 4, 60, 0), "slotted": (9, 15, 4, 60, 0)},
        "64-1-outage": {"calendar": (2, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "64-1-drift": {"calendar": (2, 2, 0, 0.5), "even-calendar": (2, 2, 0, 0), "aloha": (10, 15, 3, 60, 0), "slotted": (10, 15, 3, 60, 0)},
        "64-1-loss": {"calendar": (2, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 60, 0), "slotted": (9, 15, 4, 60, 0)},
        "64-1-queue8": {"calendar": (2, 0, 1, 1), "even-calendar": (2, 0, 1, 0), "aloha": (9, 5, 3, 60, 1), "slotted": (9, 15, 3, 60, 0)},
        "64-2-log": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 5, 0), "slotted": (9, 5, 3, 20, 0)},
        "64-2-poisson": {"calendar": (2, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 4, 20, 0), "slotted": (9, 5, 4, 20, 0)},
        "64-2-weak": {"calendar": (2, 1, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 4, 60, 0), "slotted": (10, 15, 3, 60, 0)},
        "64-2-outage": {"calendar": (2, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 60, 0), "slotted": (9, 5, 4, 20, 0)},
        "64-2-drift": {"calendar": (2, 2, 0, 0.5), "even-calendar": (2, 3, 0, 0), "aloha": (10, 15, 3, 60, 0), "slotted": (10, 15, 3, 60, 0)},
        "64-2-loss": {"calendar": (2, 0, 0, 1), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 60, 0), "slotted": (9, 5, 4, 20, 0)},
        "64-2-queue8": {"calendar": (2, 0, 1, 1), "even-calendar": (2, 0, 1, 0), "aloha": (9, 5, 3, 60, 1), "slotted": (9, 5, 4, 20, 0)},
        "128-07-log": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 3, 5, 0), "slotted": (9, 5, 2, 20, 0)},
        "128-07-poisson": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 2, 20, 0), "slotted": (9, 5, 2, 20, 0)},
        "128-07-weak": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 2, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "128-07-outage": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "128-07-drift": {"calendar": (2, 3, 0, 0), "even-calendar": (2, 3, 0, 0), "aloha": (10, 15, 2, 20, 0), "slotted": (10, 15, 2, 20, 0)},
        "128-07-loss": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "128-07-queue8": {"calendar": (2, 0, 1, 0.5), "even-calendar": (2, 0, 1, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "128-2-log": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (8, 15, 4, 60, 0), "slotted": (9, 5, 3, 5, 0)},
        "128-2-poisson": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 5, 4, 60, 0), "slotted": (9, 5, 4, 20, 0)},
        "128-2-weak": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 4, 60, 0)},
        "128-2-outage": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "128-2-drift": {"calendar": (2, 3, 0, 0.5), "even-calendar": (2, 2, 0, 0), "aloha": (10, 15, 3, 60, 0), "slotted": (10, 15, 3, 60, 0)},
        "128-2-loss": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "128-2-queue8": {"calendar": (2, 0, 1, 0.5), "even-calendar": (2, 0, 1, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "128-none-log": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (8, 15, 4, 60, 0), "slotted": (9, 5, 2, 5, 0)},
        "128-none-poisson": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 4, 60, 0), "slotted": (9, 15, 4, 60, 0)},
        "128-none-weak": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 4, 60, 0)},
        "128-none-outage": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "128-none-drift": {"calendar": (2, 2, 0, 0.5), "even-calendar": (2, 3, 0, 0), "aloha": (10, 15, 3, 60, 0), "slotted": (10, 15, 3, 60, 0)},
        "128-none-loss": {"calendar": (2, 0, 0, 0.5), "even-calendar": (2, 0, 0, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
        "128-none-queue8": {"calendar": (2, 0, 1, 0.5), "even-calendar": (2, 0, 1, 0), "aloha": (9, 15, 3, 60, 0), "slotted": (9, 15, 3, 60, 0)},
    },
}


def options_for(cell, arm, setting=None, hours=None):
    options = CELLS[cell] | ARMS[arm][2]
    if options["frame_format"] == "v9" and options["queue_depth"]:
        options["newest_first"] = 1
    if setting is not None:
        if arm.endswith("calendar"):
            repeats, step, newest, weight = setting
            options |= {"fixed_repeats": repeats, "fixed_link_step": step, "fixed_weight": weight}
        else:
            sf, delay, sends, gap, newest = setting
            options |= {"aloha_sf": sf, "aloha_delay_max_s": delay, "aloha_sends": sends, "aloha_gap_s": gap}
        if newest:
            options["newest_first"] = 1
    if hours is not None:
        options["hours"] = hours
    return options


def seeds_for(mode, start=None, count=None, held_out=HELD_OUT_SEEDS):
    allowed = {"benchmark": BENCHMARK_SEEDS, "explore": EXPLORE_SEEDS, "confirm": held_out}[mode]
    if (start, count) == (None, None):
        return allowed
    if mode != "explore" or start is None or count is None or count < 2:
        raise ValueError("only exploration accepts a custom range of at least two seeds")
    requested = range(start, start + count)
    if requested[0] not in EXPLORE_SEEDS or requested[-1] not in EXPLORE_SEEDS:
        raise ValueError("exploration seeds must be in 1–20. Held-out seeds require --confirm")
    return requested


def simulate(engine, cell, arm, seed, setting=None, hours=None):
    return run_engine(engine, f"{cell}/{arm}/{seed}", ARMS[arm][:2], options_for(cell, arm, setting, hours), seed, FIELDS)


def run_engine(engine, label, policies, options, seed, fields):
    access, sf = policies
    with tempfile.TemporaryDirectory(prefix="v9-study-") as temp:
        path = Path(temp)
        scenario = path / "scenario.txt"
        scenario.write_text("".join(f"{key}={value}\n" for key, value in options.items()), encoding="ascii")
        command = [str(engine), "--scenario", str(scenario), "--sf-policy", sf,
                   "--access", access, "--seed", str(seed), "--out", temp]
        result = subprocess.run(command, capture_output=True, text=True, timeout=1200)
        if result.returncode:
            raise RuntimeError(f"{label}: {result.stderr.strip()}")
        row = read_row(path / "run.csv") | read_row(path / "power.csv")
        if row["evidence"] != "MODEL" or row["feasible"] != "1":
            raise RuntimeError(f"{label}: invalid evidence or infeasible scenario")
        with (path / "power_clients.csv").open(encoding="ascii", newline="") as stream:
            ages = [float(x["powered_age_s"]) / float(x["period_s"]) for x in csv.DictReader(line for line in stream if line[0] != "#")]
        row["typical_age"] = math.exp(statistics.fmean(math.log(max(age, 1e-6)) for age in ages if age > 0))
        values = {name: float(row[key]) for name, key in fields.items()}
        if values["age"] <= 0 or not all(map(math.isfinite, values.values())):
            raise RuntimeError(f"{label}: invalid outcome")
        return values


def orders(cell):
    return range(2) if CELLS[cell]["queue_depth"] else (0,)


def settings_of(cell, arm):
    if arm.endswith("calendar"):
        steps = range(4) if "link_dynamics" in CELLS[cell] else range(3)
        return list(itertools.product(range(3), steps, orders(cell), (0, 0.5, 1) if arm == "calendar" else (0,)))
    return [(sf, delay, sends, gap, order)
            for sf, delay, sends, order in itertools.product(range(7, 11), (0, 5, 15), range(1, 5), orders(cell))
            for gap in ((20,) if sends == 1 else (5, 20, 60))]


def rank(pool, engine, cell, arm, candidates, seeds, hours, audit, stage):
    jobs = ((setting, seed) for setting in candidates for seed in seeds)
    logs = pool.map(lambda job: math.log(simulate(engine, cell, arm, job[1], job[0], hours)["age"]), jobs)
    scores = []
    for setting in candidates:
        score = statistics.fmean(next(logs) for _ in seeds)
        scores.append((score, setting))
        audit.writerow((cell, arm, stage, len(seeds), hours, json.dumps(setting), math.exp(score)))
    return [setting for _, setting in sorted(scores)]


def tune_to(pool, engine, out):
    with (out / "tuning.csv").open("w", encoding="ascii", newline="") as stream:
        audit = csv.writer(stream)
        audit.writerow(("cell", "arm", "stage", "n_seeds", "hours", "setting", "age_geomean"))
        manifest = tune(pool, engine, audit)
    (out / "settings.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="ascii")


def tune(pool, engine, audit):
    table = {}
    for cell in CELLS:
        table[cell] = {}
        for arm in BASELINES:
            candidates = settings_of(cell, arm)
            for stage, seeds, keep in TUNE_STAGES:
                candidates = rank(pool, engine, cell, arm, candidates, seeds, HOURS, audit, stage)[:keep]
            table[cell][arm] = candidates[0]
        print(f"Tuned {cell}", flush=True)
    return {"design_sha256": design_id(), "seed_range": [1, 60], "settings": table}


def validate_settings(manifest):
    table = manifest["settings"]
    if manifest["design_sha256"] != design_id() or manifest["seed_range"] != [1, 60] or table.keys() != CELLS.keys():
        raise ValueError("settings must cover this study and use tuning seeds 1–60")
    for cell, settings in table.items():
        if set(settings) != set(BASELINES):
            raise ValueError(f"{cell}: expected settings for every baseline")
        for arm, setting in settings.items():
            if tuple(setting) not in settings_of(cell, arm):
                raise ValueError(f"{cell}/{arm}: invalid baseline setting")
    return table


def compare(rows, seeds, cell, comparator, lead="v9"):
    return [math.log(rows[cell, lead, seed]["age"]) - math.log(rows[cell, comparator, seed]["age"])
            for seed in seeds]


def contrast_p(values, direction):
    if direction == "equivalent":
        low, high = ORDER_EQUIVALENCE
        return max(directional_p(values, low, True), directional_p(values, high, False))
    return directional_p(values, 1, direction == "older")


def write_results(study, out, rows, seeds, mode):
    """`study` is a module with the names of this one, so that a later plan can use the same runner."""
    fields, lead = study.FIELDS, study.LEAD
    with gzip.open(out / "rows.csv.gz", "wt", encoding="ascii", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(("cell", "arm", "seed", *fields))
        writer.writerows((*job, *(row[key] for key in fields)) for job, row in rows.items())
    secondary = tuple(fields)[1:]
    with (out / "map.csv").open("w", encoding="ascii", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(("cell", "arm", "age_geomean", *secondary, f"{lead}_over_arm", "95_low", "95_high"))
        for cell, arm in itertools.product(study.CELLS, study.ARMS):
            if (cell, arm, seeds[0]) not in rows:
                continue
            sample = [rows[cell, arm, seed] for seed in seeds]
            interval = ratio_interval(compare(rows, seeds, cell, arm, lead))
            writer.writerow((cell, arm, math.exp(statistics.fmean(math.log(v["age"]) for v in sample)),
                             *(statistics.fmean(v[key] for v in sample) for key in secondary), *interval))
    with (out / "hypotheses.csv").open("w", encoding="ascii", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(("mode", "family", "cell", f"{lead}_vs", "direction", "ratio", "95_low",
                         "95_high", "one_sided_p", "holm_p", "supported"))
        for family, tests in study.HYPOTHESES.items():
            contrasts = [pool_ratios(compare(rows, seeds, cell, arm, lead) for cell in cells)
                         for cells, arm, _ in tests]
            p = [contrast_p(values, direction)
                 for values, (_, _, direction) in zip(contrasts, tests, strict=True)]
            for test, values, raw, adjusted in zip(tests, contrasts, p, holm_bonferroni(p), strict=True):
                cells, arm, direction = test
                label = cells[0] if len(cells) == 1 else study.POOLED[cells]
                writer.writerow((mode, family, label, arm, direction, *ratio_interval(values), raw,
                                 adjusted, mode == "confirm" and adjusted < 0.05))


def require_plan():
    if not HYPOTHESES:
        raise ValueError("confirmation requires the final hypotheses")


def check_engine(engine):
    """A plan can refuse an engine that its settings were not tuned with. The settings of this one are not bound to an engine."""


def jobs_for(seeds):
    return list(itertools.product(CELLS, ARMS, seeds))


def main(study=None):
    study = study or sys.modules[__name__]
    parser = argparse.ArgumentParser(description=study.__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("engine", type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--jobs", type=int, choices=range(1, 5), default=4)
    parser.add_argument("--seed-start", type=int)
    parser.add_argument("--seed-count", type=int)
    modes = parser.add_mutually_exclusive_group(required=True)
    for flag in ("--tune", "--benchmark", "--explore", "--confirm"):
        modes.add_argument(flag, dest="mode", action="store_const", const=flag[2:])
    args = parser.parse_args()
    if args.mode == "tune":
        if (args.seed_start, args.seed_count) != (None, None):
            parser.error("tuning uses the fixed screening and tuning seeds in 1–60")
    else:
        try:
            seeds = seeds_for(args.mode, args.seed_start, args.seed_count, study.HELD_OUT_SEEDS)
            if args.mode == "confirm" and (args.out.exists() or git("status", "--porcelain", "--untracked-files=no")):
                raise ValueError("confirmation needs a clean commit and a new output folder")
            if args.mode == "confirm":
                study.require_plan()
            settings = study.validate_settings(study.FROZEN_SETTINGS)
        except (OSError, ValueError, KeyError, TypeError) as error:
            parser.error(str(error))
    engine = args.engine.resolve()
    if args.mode != "tune":
        try:
            study.check_engine(engine)
        except ValueError as error:
            parser.error(str(error))
    args.out.mkdir(parents=True, exist_ok=True)
    started = time.monotonic()
    with ThreadPoolExecutor(args.jobs) as pool:
        if args.mode == "tune":
            study.tune_to(pool, engine, args.out)
            return
        jobs = study.jobs_for(seeds)
        rows = dict(zip(jobs, pool.map(lambda job: study.simulate(
            engine, *job, settings[job[0]].get(job[1])), jobs), strict=True))
    elapsed = time.monotonic() - started
    study.write_results(study, args.out, rows, seeds, args.mode)
    metadata = {"evidence": "MODEL", "mode": args.mode, "design_sha256": study.design_id(),
                "engine_sha256": hashlib.sha256(engine.read_bytes()).hexdigest(),
                "settings_sha256": hashlib.sha256(json.dumps(study.FROZEN_SETTINGS, sort_keys=True).encode("ascii")).hexdigest(),
                "hypotheses_sha256": hashlib.sha256(repr((study.HYPOTHESES, ORDER_EQUIVALENCE)).encode("ascii")).hexdigest(),
                "git_commit": git("rev-parse", "HEAD"), "git_dirty": bool(git("status", "--porcelain", "--untracked-files=no")),
                "jobs": args.jobs, "seeds": list(seeds), "runs": len(jobs), "wall_s": elapsed}
    if args.mode == "benchmark":
        metadata["confirm_estimate_s"] = elapsed * len(study.HELD_OUT_SEEDS) / len(seeds)
    (args.out / "metadata.json").write_text(json.dumps(metadata, indent=2) + "\n", encoding="ascii")
    print(f"{args.mode}: {len(jobs)} MODEL runs in {elapsed:.2f} s")


if __name__ == "__main__":
    main()
