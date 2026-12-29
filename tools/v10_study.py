# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""# Plan 7. Where feedback pays, against a denser calendar

Evidence class MODEL. Radio timing and range are NOT MEASURED. The runner,
the fixed inputs and the names of study 6 come from v9_study.py.

## Question and design

For which load, transmit-time limit and link conditions does a schedule from
feedback give younger data at a one-radio Gateway than a calendar that has no
empty time, pays for its clock error and is tuned for each cell? The cells in
which the calendar or random access wins are part of the result.

| Group | Cells | Content |
|---|---:|---|
| plane | 21 | 16, 64 and 128 Clients at 0.5, 0.7, 1, 2, 5, 10 % and without a limit, as in study 6 |
| load | 24 | Share of 60 s Clients 0, 0.5 and 1 (else 900 s) at 0.5, 1, 2 % and without a limit, 64 and 128 Clients. The plane has the share 0.2 |
| length | 8 | Reception that falls with the packet length, 64 and 128 Clients at the same four limits. The baselines are tuned under the same switch |
| weak spots of study 6 | 32 | poisson, weak, drift and loss at its eight anchors |
| other changes of study 6 | 6 | log, outage and queue8 at 64 Clients, 1 % and 128 Clients, 2 % |
| disturbances | 28 | 10 % DATA loss, 10 % Beacon loss, both, 5 % interference with capture, thresholds 1.5 and 3 dB higher, fading of 5 dB, each at 64 and 128 Clients at 1 %, 64 at 2 % and 128 without a limit |
| worst interference | 2 | 5 % interference in which no packet survives a burst, 64 and 128 Clients at 1 % |
| all300 | 2 | All Clients at 300 s, 64 and 128 Clients at 1 % |

18 cells of study 6 are left out: log, outage and queue8 at the other six
anchors. In study 6 the power losses moved the ratio to the calendar by at
most 0.013. The load group replaces the log-uniform periods. The queue is
kept at one anchor for each Client count.

Interference is made of bursts of 0.5 s that all radios hear, 5 % of the time.
In the four `cap5` cells a packet survives a burst if it is 6 dB stronger at
its receiver. The burst comes from a random place in a disc, -20 dB over the
noise from its edge, path loss exponent 3.5. These numbers are assumptions.
Total loss of every packet that a burst touches (`jam5`) is pessimistic, so
it stays in two cells as the worst case. Carrier sense does not notice bursts.

The arms with frames of 7.5 s (v10, v9, dense) and those with frames of 15 s
(calendar, known-times, slotted) share the sampling times, the shadowing and the
interference of a seed. Their random draws for the decoding of a packet are
separate, because a draw belongs to a frame number. This adds noise to the
paired ratios of the 15 s arms, but no known bias.

The seeds, inputs, limits and model rules that this page does not name are
those of study 6. The same limits of the evidence hold.

## Arms

| Arm | Rule |
|---|---|
| v10 | The rule under test: the rule of study 6 with five new parts. `margin`: the SF correction weighs each loss by the SNR margin. `dead_span`: a span in which nobody answers does not count against the Clients. `list`: a compact list of Clients with turns. `irregular`: steady and open slots for Clients that cannot announce a sample. `rescue`: one SF10 slot in every 7th frame for Clients with an old Beacon |
| v9 | The rule of study 6 |
| no-<part> | v10 with one new part switched off, one arm for each entry of PARTS |
| dense | Primary baseline. Free-running calendar with frames of 7.5 s, room for a sync only in frames with one, several slots of a Client in a frame. A Client sends by its own clock up to a hold time after the last sync, and each slot has a guard of 200 us for each second of that time (the clocks of a Client and the Gateway differ by at most 100 ppm, in both directions) |
| calendar | The calendar of study 6: frames of 15 s, hold of one hour, no guard |
| known-times | A calendar with the frames of study 6 that also knows each sampling time before the run. Not with random samples. The tuning chooses between the plan of study 6 (`fixed_phase=1`), which was 1 % older at 10 % than at 5 %, and a plan that gives each slot at a time at which the Client has airtime for it (`fixed_phase=2`), which is better at loose limits and worse at strict ones |
| aloha, slotted | As in study 6 |
| sense | Pure ALOHA with ideal carrier sense, all Clients hear each other |
| sense-half | The same, each pair of Clients hears each other with probability 0.5 |

Every calendar knows the links and the report periods at the start.

To keep the confirming run near half an hour with four jobs, the length,
disturbance and all300 cells have v10, v9, dense, aloha and sense only. An arm
no-<part> runs in the plane and in the cells that PARTS names for it.

## Tuning

Seeds 1 to 60. Every setting runs the full 24 h. For each cell and arm:

1. A grid with seeds 1 to 4. The setting of study 6 joins it if there is one.
   The best eight with seeds 1 to 16.
2. From the best, one step up or down in each value of LADDERS, with seeds 1
   to 16, until no step helps.
3. The best three of all settings with 16 seeds, with seeds 1 to 60.
4. A setting that is allowed at a stricter limit is also allowed at a looser
   one. From the strictest limit on, the winner is tried at the next limit
   and replaces the winner there if it is younger.

The calendar of study 6 keeps the search of study 6 (no steps 2 and 4), and
its frozen settings where the cell is the same.

The hold goes up to 7,200 s, twice the limit of the firmware, with the guard
that belongs to it.

### Repairs after the tuning

The tuning found a calendar that is clearly better than the one with which the
rule was developed. The comparison with it, on the seeds 1 to 4, showed an
oversight in the list: at a limit of 0.5 % with 128 Clients and many 60 s Clients
the Beacon needs a pause after its span, and the search tried that pause for the
other tables only. The list was never sent there. It now has the same attempt.
An early Beacon after a span without answers was part of the rule until a truer
model of the Clients that miss it showed only 1.2 % (`jam5`) and 0 % (`cap5`) on
the seeds 1 to 20. The limit set before was 2 %, so it was removed.

An audit of the model found that the dense calendar could send a sample a moment
before it was made, in frames without a sync. After this repair its last tuning
stage (the best three settings with seeds 1 to 60) and step 4 run again, with
`--again`. In 14 mixed cells with one seed the other baselines are the same
before and after the repair.

The settings file names every winner that lies at an end of its range
(`edges`), except ends that have no other side, such as no repeats, SF10 or
no delay. It also names every case in which a baseline is older
at a looser limit by more than 0.2 % (`limits`). The runner recomputes the
first list. Before the confirming run each entry needs a line in NOTES that
says why it does not matter (ERR-229).

Exploration uses seeds 1 to 20, which overlap the tuning seeds. The held-out
seeds 9900 to 9939 are used once, with `--confirm`.

## Outcomes and hypotheses

Primary: normalized age as in study 6, v10 against each arm, paired by seed.
Secondary: those of study 6, and the share of the time with power in which
the data of a Client are older than two and three of its periods, mean over
the Clients (`older_than_2`, `older_than_3`). Statistics as in study 6.

The hypotheses were written after the exploration and before the confirming
run. Seven families, each with Holm's correction. A test is a group of cells
(GROUPS): the mean of their log ratios, paired by seed. `dense` is the primary
family. `dense-wins`, `aloha-wins` and `references-win` name the places in which
another arm is expected to be younger. The other cells are in the map without a
test, among them `thr15`, `fade5` and `bdloss`, in which v10 is younger than the
calendar in the mean but older in `64-1`.

The results name `dense` and `dense-wins` together, because the groups were cut
after the exploration. Next to them stands a declared count over all cells, in
`counts.csv`: in how many the 95 % interval of v10 / dense, v10 / v9 and
v10 / ALOHA lies below 1, above 1 or holds 1, and which cells have no test
against that arm. The count is a description without a correction, not a test.

## Reproduction

```sh
lockf -k /tmp/al-heavy.lock python -m tools.v10_study .pio/engine/lora_experiment --tune --out .pio/v10-tune --jobs 4
python -m tools.v10_study .pio/engine/lora_experiment --again .pio/v10-tune --out .pio/v10-tune-again --jobs 4
cp .pio/v10-tune-again/settings.json tools/experiments/configs/v10_settings.json
lockf -k /tmp/al-heavy.lock python -m tools.v10_study .pio/engine/lora_experiment --explore --out .pio/v10-explore --jobs 4
lockf -k /tmp/al-heavy.lock python -m tools.v10_study .pio/engine/lora_experiment --confirm --out .pio/v10-confirm --jobs 4
```

A stopped tuning goes on where it stopped if the plan and the output folder
are the same and the engine gives the same baselines. The settings depend on
the baselines only, so a new schedule rule in the engine does not make them
invalid. The runner compares a digest of the outcomes of all baselines in 14
mixed cells with one seed (PROBES), for a resumed tuning and before
exploration and confirmation.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import fnmatch
import hashlib
import itertools
import json
import math
from pathlib import Path
import statistics
import sys

from tools import v9_study as study6


HELD_OUT_SEEDS = range(9900, 9940)
LEAD = "v10"
FIELDS = study6.FIELDS | {"older_than_2": "over_two_periods", "older_than_3": "over_three_periods"}

# The new rule: five parts, each with one switch of the engine.
RULE = {"margin": 1, "dead_span": 1, "list": 1, "irregular": 1, "rescue": 1}
# For each part, what switches it off and the cells outside the plane in which it is tested: those that it was made for.
PARTS = {
    "margin": ({"margin": 0}, ("*-loss", "*-dloss", "*-cap5", "*-fade5")),
    "dead_span": ({"dead_span": 0}, ("*-bloss", "*-bdloss", "*-cap5", "*-jam5")),
    "list": ({"list": 0}, ("*-half60", "*-all60")),
    "irregular": ({"irregular": 0}, ("*-poisson",)),
    "rescue": ({"rescue": 0}, ("*-weak", "*-drift", "*-thr15", "*-thr3")),
}
# "cell/arm" of the entries of `edges` and `limits` in the settings file, with wildcards: why they do not matter.
# "The last step" is the gain of the winner over the value next to the end, with the seeds 1 to 16.
NOTES = {
    "*/known-times": "15 repeats are the most that the engine allows. The last step gains at most 2.3 % (16-2-loss). The arm is a "
                     "reference with knowledge that no calendar has, and is expected to be younger anyway. In 128-2-all60 it is 9 % "
                     "older than at 1 %, so no hypothesis uses it with all Clients at 60 s.",
    "*-loss/dense": "15 repeats are the most that the engine allows. The last step gains less than 0.1 %.",
    "*-fade5/dense": "15 repeats are the most that the engine allows. The last step gains less than 0.1 %.",
    "64-05-*60/dense": "A full weight of the slot length. The last step gains at most 1.4 %. The calendar is expected to be younger.",
    "*-drift/dense": "A hold of 7,200 s is twice that of the firmware. The last step gains 0.3 to 6.3 %, so a longer hold could make "
                     "the calendar younger still. No hypothesis says that v10 is younger than it in a drift cell.",
    "*-drift/*": "Ends and rises of the ALOHA arms with drift. The last step gains at most 3.9 %, so ALOHA could be "
                 "younger still. The only hypothesis with such a pair (16-2-drift) already expects ALOHA to be younger.",
    "*60/aloha": "A gap of 1 s is the smallest that the engine allows. The last step gains less than 0.1 %.",
    "*60/slotted": "A gap of 1 s is the smallest that the engine allows. The last step gains less than 0.1 %.",
    "*/sense": "A gap of 1 s is the smallest that the engine allows. The last step gains at most 1.3 % outside the drift cells. Ages rise "
               "with the limit by at most 1.2 %, because a strict limit also keeps packets off a crowded channel.",
    "*/sense-half": "As for sense. Ages rise by at most 0.8 %.",
    "*-poisson/*": "Without a stricter limit the ALOHA arms send more and collide more. The ages rise by at most 1.8 %.",
    "16-10/aloha": "The age rises by 0.4 % for the same reason.",
}

SHARES = {"all900": 0, "half60": 0.5, "all60": 1}  # Share of Clients with a period of 60 s.
CROSS = tuple(f"{clients}-{limit}" for clients in (64, 128) for limit in ("05", "1", "2", "none"))
DISTURBED = ("64-1", "128-1", "64-2", "128-none")
DISTURBANCES = {
    "dloss": {"data_loss": 0.1},
    "bloss": {"control_loss": 0.1},
    "bdloss": {"data_loss": 0.1, "control_loss": 0.1},
    "cap5": {"interference_share": 0.05, "interference_capture_db": 6},
    "thr15": {"threshold_shift_db": 1.5},
    "thr3": {"threshold_shift_db": 3},
    "fade5": {"fading_db": 5},
}
CELLS = {cell: study6.CELLS[cell] for cell in study6.PLANE}
CELLS |= {f"{cell}-{load}": CELLS[cell] | {"period_mix": f"two_class:60:900:{share}"}
          for cell in CROSS for load, share in SHARES.items()}
CELLS |= {f"{cell}-length": CELLS[cell] | {"length_loss": 1} for cell in CROSS}
CELLS |= {name: options for name, options in study6.CELLS.items()
          if name.endswith(("-poisson", "-weak", "-drift", "-loss"))
          or name.startswith(("64-1-", "128-2-")) and name.endswith(("-log", "-outage", "-queue8"))}
CELLS |= {f"{cell}-{name}": CELLS[cell] | change for cell in DISTURBED for name, change in DISTURBANCES.items()}
CELLS |= {f"{cell}-jam5": CELLS[cell] | {"interference_share": 0.05} for cell in ("64-1", "128-1")}
CELLS |= {f"{cell}-all300": CELLS[cell] | {"period_mix": "fixed:300"} for cell in ("64-1", "128-1")}



def pick(*patterns):
    return tuple(cell for cell in CELLS if any(fnmatch.fnmatchcase(cell, pattern) for pattern in patterns))


# Written after the exploration with the seeds 1 to 20. A group is one test: the mean of the log ratios of its cells.
LOOSE = ("1", "2", "none")
GROUPS = {
    "plane": study6.PLANE,
    "plane-16": tuple(cell for cell in study6.PLANE if cell.startswith("16-")),
    "plane-64": tuple(cell for cell in study6.PLANE if cell.startswith("64-")),
    "plane-128-from-0.7": tuple(cell for cell in study6.PLANE if cell.startswith("128-") and cell != "128-05"),
    "plane-64-and-128": tuple(cell for cell in study6.PLANE if not cell.startswith("16-")),
    "128-at-0.5": ("128-05", "128-05-length"),
    "all900": pick("*-all900"),
    "half60-from-1": pick(*(f"*-{limit}-half60" for limit in LOOSE)),
    "all60-64-from-1": pick(*(f"64-{limit}-all60" for limit in LOOSE)),
    "all60-128": pick("128-*-all60"),
    "fast-at-0.5": pick("*-05-half60", "64-05-all60"),
    "fast": pick("*-half60", "*-all60"),
    "length-from-1": pick(*(f"*-{limit}-length" for limit in LOOSE)),
    "lost-packets": pick("*-dloss", "*-bloss", "*-cap5"),
    "margin-cells": pick("*-loss", "*-dloss", "*-cap5", "*-fade5"),
    "poisson": pick("*-poisson"),
    "weak-or-loss-strict": pick(*(f"{anchor}-{name}" for anchor in ("16-07", "16-2", "64-05", "128-07") for name in ("weak", "loss"))),
    "drift": pick("*-drift"),
    "drift-or-thr3": pick("*-drift", "*-thr3"),
    "jam5": pick("*-jam5"),
    "16-07-weak": ("16-07-weak",),
    "16-2-drift": ("16-2-drift",),
}
POOLED = {cells: name for name, cells in GROUPS.items()}


def family(direction, *tests):
    return tuple((GROUPS[group], arm, direction) for group, arm in tests)


HYPOTHESES = {
    # Primary. Where feedback pays against the calendar that is tuned for each cell.
    "dense": family("younger", *((group, "dense") for group in (
        "plane-64", "plane-128-from-0.7", "all900", "half60-from-1", "all60-64-from-1", "length-from-1", "lost-packets"))),
    # Where the calendar is expected to be younger.
    "dense-wins": family("older", *((group, "dense") for group in (
        "plane-16", "128-at-0.5", "all60-128", "fast-at-0.5", "poisson", "weak-or-loss-strict", "drift-or-thr3", "jam5"))),
    # Against the rule of study 6.
    "v9": family("younger", *((group, "v9") for group in ("plane", "fast", "poisson", "lost-packets", "drift-or-thr3", "jam5"))),
    # Each part in the cells that it was made for.
    "parts": family("younger", ("margin-cells", "no-margin"), ("jam5", "no-dead_span"), ("fast", "no-list"), ("poisson", "no-irregular"),
                    ("drift-or-thr3", "no-rescue")),
    # Random access. Two single cells in which ALOHA is expected to be younger.
    "aloha": family("younger", ("plane-64-and-128", "aloha"), ("fast", "aloha"), ("poisson", "aloha")),
    "aloha-wins": family("older", ("16-07-weak", "aloha"), ("16-2-drift", "aloha")),
    # References that no installation has: ideal carrier sense, and a calendar that knows each sampling time.
    "references-win": family("older", ("plane", "sense"), ("plane", "known-times")),
}

SPAN = {"frame_format": "v9"}
FIXED = {"frame_format": "v8"}
RANDOM = {"frame_format": "handshake"}
ARMS = {
    "v10": ("ADAPTIVE", "OUTER_LOOP", SPAN | RULE),
    "v9": ("ADAPTIVE", "OUTER_LOOP", SPAN),
    **{f"no-{part}": ("ADAPTIVE", "OUTER_LOOP", SPAN | RULE | off) for part, (off, _) in PARTS.items()},
    "dense": ("FIXED_TDMA", "FIXED_LINK", FIXED | {"fixed_dense": 1}),
    "calendar": study6.ARMS["calendar"],
    "known-times": ("FIXED_TDMA", "FIXED_LINK", FIXED | {"fixed_phase": 2}),
    "aloha": study6.ARMS["aloha"],
    "slotted": study6.ARMS["slotted"],
    "sense": ("ALOHA", "FIXED_LINK", RANDOM | {"aloha_sense": 1}),
    "sense-half": ("ALOHA", "FIXED_LINK", RANDOM | {"aloha_sense": 0.5}),
}
CALENDARS = ("dense", "calendar", "known-times")
SECOND = ("calendar", "known-times", "slotted", "sense-half")  # Left out in the cells with these names.
SHORT = tuple(f"-{name}" for name in ("length", "all300", "jam5", *DISTURBANCES))
REPAIRED = ("dense",)  # The arms that a repair of the engine changed after the tuning.
BASELINES = (*CALENDARS, "aloha", "slotted", "sense", "sense-half")

GUARD_US_PER_S = 200  # A Client differs from the Gateway by at most 100 ppm, in both directions.
# The values of each part of a setting. The search starts in GRIDS and moves along these.
STEPS, ORDERS, WEIGHTS = (0, 1, 2, 3), (0, 1), (0, 0.25, 0.5, 0.75, 1)
ALOHA_LADDER = ((7, 8, 9, 10), (0, 5, 15, 30, 60), (1, 2, 3, 4, 6, 8, 12, 16), (1, 2, 5, 20, 60, 120, 240), ORDERS)
LADDERS = {
    # Repeats, SF steps, newest first, weight of the period, weight of the slot length, hold (s), distance of the syncs (s).
    "dense": ((0, 1, 2, 4, 8, 15), STEPS, ORDERS, WEIGHTS, (0, 0.25, 0.5, 0.75, 1), (30, 60, 120, 240, 480, 960, 1920, 3600, 7200),
              (0, 30, 60, 120, 240)),
    # Repeats, SF steps, newest first, largest share of the time for one Client in the plan (ppm). 0 is its limit, and -1 is
    # the plan of study 6, which counts frames.
    "known-times": ((0, 1, 2, 3, 7, 15), STEPS, ORDERS, (-1, 5000, 7000, 10000, 20000, 50000, 100000, 0)),
    # SF, delay bound (s), sends, gap (s), newest first.
    **dict.fromkeys(("aloha", "slotted", "sense", "sense-half"), ALOHA_LADDER),
}
# Ends of a range that cannot be passed: no repeats, SF7 and SF10, no weight, no smaller distance of the syncs than the
# limit allows, no delay, one send. All other ends are reported, also those that are limits of the engine.
NATURAL = {
    "dense": ({0}, {0, 3}, {0, 1}, {0}, {0}, set(), {0}),
    "known-times": ({0}, {0, 3}, {0, 1}, {-1, 0}),
    **dict.fromkeys(("aloha", "slotted", "sense", "sense-half"), ({7, 10}, {0}, {1}, set(), {0, 1})),
}
STAGES = (("screen", range(1, 5), 8), ("narrow", range(1, 17), 3), ("final", study6.TUNE_SEEDS, 1))
LIMIT_TOLERANCE = 1.002
SETTINGS_FILE = Path(__file__).resolve().parent / "experiments/configs/v10_settings.json"
FROZEN_SETTINGS = json.loads(SETTINGS_FILE.read_text(encoding="ascii")) if SETTINGS_FILE.exists() else {}


def arms_of(cell):
    arms = list(ARMS)
    if cell.endswith(SHORT):
        arms = [arm for arm in arms if arm not in SECOND]
    if CELLS[cell]["traffic"] != "periodic":
        arms.remove("known-times")  # A calendar cannot know the times of random samples.
    if cell not in study6.PLANE:
        for part, (_, cells) in PARTS.items():
            if not any(fnmatch.fnmatchcase(cell, pattern) for pattern in cells):
                arms.remove(f"no-{part}")
    return tuple(arms)


def baselines_of(cell):
    return tuple(arm for arm in arms_of(cell) if arm in BASELINES)


def jobs_for(seeds):
    return [(cell, arm, seed) for cell in CELLS for arm in arms_of(cell) for seed in seeds]


def options_for(cell, arm, setting=None):
    options = CELLS[cell] | ARMS[arm][2]
    if options["frame_format"] == "v9" and options["queue_depth"]:
        options["newest_first"] = 1
    if setting is None:
        return options
    if arm in CALENDARS:
        options |= {"fixed_repeats": setting[0], "fixed_link_step": setting[1]}
        newest = setting[2]
        if arm != "known-times":
            options["fixed_weight"] = setting[3]
        elif setting[3] < 0:
            options["fixed_phase"] = 1
        else:
            options["fixed_plan_ppm"] = setting[3]
        if arm == "dense":
            slot_weight, hold, sync = setting[4:]
            options |= {"fixed_slot_weight": slot_weight, "fixed_hold_s": hold, "fixed_sync_s": sync,
                        "fixed_guard_us": GUARD_US_PER_S * hold}
    else:
        sf, delay, sends, gap, newest = setting
        options |= {"aloha_sf": sf, "aloha_delay_max_s": delay, "aloha_sends": sends, "aloha_gap_s": gap}
    if newest:
        options["newest_first"] = 1
    return options


def simulate(engine, cell, arm, seed, setting=None):
    return study6.run_engine(engine, f"{cell}/{arm}/{seed}", ARMS[arm][:2], options_for(cell, arm, setting), seed, FIELDS)


def study6_setting(cell, arm):
    """The frozen setting of study 6, if the cell is the same."""
    if study6.CELLS.get(cell) != CELLS[cell] or arm in ("dense", "known-times"):
        return None
    return study6.FROZEN_SETTINGS["settings"][cell]["aloha" if arm in ("sense", "sense-half") else arm]


def grid(cell, arm):
    """The settings of the first stage."""
    # The calendar can need a larger SF than its first link margin says.
    hard = any(key in CELLS[cell] for key in ("link_dynamics", "data_loss", "threshold_shift_db", "interference_share", "length_loss")) or \
        CELLS[cell].get("fading_db", 1) > 1 or CELLS[cell].get("control_loss", 0) > 0 or CELLS[cell]["rf"] != study6.COMMON["rf"]
    orders = study6.orders(cell) if cell in study6.CELLS else (0,)
    if arm == "calendar":
        return list(itertools.product(range(3), range(4 if hard else 3), orders, (0, 0.5, 1)))
    if arm == "known-times":
        return list(itertools.product((2, 7), STEPS if hard else (0, 1), orders, (-1, 50000, 0)))
    if arm == "dense":
        return list(itertools.product((2, 4), STEPS if hard else (0, 1), orders, (0.5, 1), (0.5,), (60, 120, 240, 480, 960), (0, 60)))
    settings = [(sf, delay, sends, gap, order) for sf in range(7, 11) for delay in (5, 15) for order in orders
                for sends, gap in ((1, 20), (2, 20), (2, 60), (4, 20), (4, 60))]
    old = study6_setting(cell, arm)
    return settings if old is None or old in settings else [*settings, old]


def neighbours(cell, arm, setting):
    """One step up or down in one value."""
    found = []
    for place, (ladder, value) in enumerate(zip(LADDERS[arm], setting, strict=True)):
        if ladder == ORDERS and not CELLS[cell]["queue_depth"]:
            continue
        at = ladder.index(value)
        for other in (at - 1, at + 1):
            if 0 <= other < len(ladder):
                found.append((*setting[:place], ladder[other], *setting[place + 1:]))
    return found


def valid(cell, arm, setting):
    if arm == "calendar":
        return setting in (study6_setting(cell, arm), *grid(cell, arm))
    return len(setting) == len(LADDERS[arm]) and all(value in ladder for value, ladder in zip(setting, LADDERS[arm])) and \
        (bool(CELLS[cell]["queue_depth"]) or not options_for(cell, arm, setting).get("newest_first"))


def edges(settings):
    """Winners at an end of their range that is no natural limit, as [cell, arm, place, value]."""
    return [[cell, arm, place, value] for cell, arms in settings.items() for arm, setting in arms.items() if arm in LADDERS
            for place, value in enumerate(setting)
            if value in (LADDERS[arm][place][0], LADDERS[arm][place][-1]) and value not in NATURAL[arm][place]]


def limit_chains():
    """Cells that differ only in the limit, from the strictest to none."""
    chains = {}
    for cell, options in CELLS.items():
        same = tuple(sorted((key, value) for key, value in options.items() if key not in ("profile", "model_duty_ppm")))
        chains.setdefault(same, []).append(cell)
    return [sorted(chain, key=lambda cell: CELLS[cell].get("model_duty_ppm", math.inf)) for chain in chains.values() if len(chain) > 1]


def limit_faults(logs):
    """Baselines that are older at a looser limit, as [stricter cell, looser cell, arm, ratio]. `logs` holds the mean log age."""
    return [[strict, loose, arm, math.exp(logs[loose, arm] - logs[strict, arm])]
            for chain in limit_chains() for strict, loose in itertools.pairwise(chain) for arm in baselines_of(strict)
            if (strict, arm) in logs and (loose, arm) in logs and logs[loose, arm] - logs[strict, arm] > math.log(LIMIT_TOLERANCE)]


class Search:
    """Tunes one baseline of one cell. Each run is simulated once."""

    def __init__(self, pool, run, audit=None):
        self.pool, self.run, self.audit, self.ages = pool, run, audit, {}

    def score(self, cell, arm, settings, seeds, stage):
        settings = list(dict.fromkeys(settings))
        jobs = [(cell, arm, seed, setting) for setting in settings for seed in seeds if (cell, arm, seed, setting) not in self.ages]
        self.ages.update(zip(jobs, self.pool.map(lambda job: math.log(self.run(*job)), jobs)))
        scores = sorted((statistics.fmean(self.ages[cell, arm, seed, setting] for seed in seeds), setting) for setting in settings)
        if self.audit:
            self.audit.writerows((cell, arm, stage, len(seeds), json.dumps(setting), math.exp(score)) for score, setting in scores)
        return scores

    def tune(self, cell, arm):
        (_, few, wide), (_, more, narrow), (_, seeds, _) = STAGES
        known = study6_setting(cell, arm) if arm == "calendar" else None
        if known is not None:
            return known, self.score(cell, arm, [known], seeds, "study-6")[0][0]
        scores = self.score(cell, arm, grid(cell, arm), few, "screen")[:wide]
        scores = self.score(cell, arm, [setting for _, setting in scores], more, "narrow")
        while arm in LADDERS:
            best = scores[0]
            scores = sorted({*scores, *self.score(cell, arm, neighbours(cell, arm, best[1]), more, "step")})
            if scores[0] == best:
                break
        score, setting = self.score(cell, arm, [setting for _, setting in scores[:narrow]], seeds, "final")[0]
        return setting, score

    def carry(self, table, logs, arms=BASELINES):
        """Tries the winner of a stricter limit at the next looser one."""
        for chain in limit_chains():
            for strict, loose in itertools.pairwise(chain):
                for arm in baselines_of(loose):
                    if arm not in LADDERS or arm not in arms:
                        continue
                    setting = table[strict][arm]
                    if arm == "known-times" and not setting[3]:  # The plan at the stricter limit.
                        setting = (*setting[:3], min(CELLS[strict]["model_duty_ppm"], LADDERS[arm][3][-2]))
                    settings = {setting} if valid(loose, arm, setting) else {table[strict][arm]}
                    score, setting = self.score(loose, arm, settings, study6.TUNE_SEEDS, "carry")[0]
                    if score < logs[loose, arm]:
                        table[loose][arm], logs[loose, arm] = setting, score


def design_id():
    """What the tuned settings depend on."""
    design = (CELLS, {arm: ARMS[arm] for arm in BASELINES}, LADDERS, GUARD_US_PER_S,
              {f"{cell}/{arm}": grid(cell, arm) for cell in CELLS for arm in baselines_of(cell)},
              [(name, list(seeds), keep) for name, seeds, keep in STAGES], list(HELD_OUT_SEEDS))
    return hashlib.sha256(json.dumps(design, sort_keys=True).encode("ascii")).hexdigest()


# One seed of all baselines in mixed cells. Each switch of a baseline and of a cell is on somewhere.
PROBES = {
    "cells": ("16-05", "128-none", "64-2-all60", "64-1-length", "16-2-poisson", "64-05-drift", "64-1-loss", "64-1-queue8",
              "128-2-outage", "64-1-bdloss", "64-1-cap5", "64-1-jam5", "64-1-thr3", "64-1-fade5"),
    "settings": {"dense": (4, 1, 0, 0.5, 0.25, 240, 30), "calendar": (2, 0, 0, 0.5), "known-times": (7, 1, 0, 50000),
                 **dict.fromkeys(("aloha", "slotted", "sense", "sense-half"), (9, 5, 3, 20, 0))},
}


def baseline_digest(engine):
    def setting(cell, arm):
        values = list(PROBES["settings"][arm])
        values[2 if arm in CALENDARS else 4] = int(CELLS[cell]["queue_depth"] > 0)  # Newest first if there is a queue.
        if arm == "known-times" and cell in ("16-05", "64-1-queue8"):
            values[3] = -1  # The plan of study 6.
        return tuple(values)
    outcomes = [simulate(engine, cell, arm, 1, setting(cell, arm)) for cell in PROBES["cells"] for arm in baselines_of(cell)]
    return hashlib.sha256(json.dumps(outcomes).encode("ascii")).hexdigest()


def check_engine(engine):
    if baseline_digest(engine) != FROZEN_SETTINGS["baselines_sha256"]:
        raise ValueError("the baselines of this engine differ from those of the tuning")


def finalists(folder, arm):
    """The settings that a tuning compared with all its seeds, for each cell."""
    found = {}
    with (folder / "tuning.csv").open(encoding="ascii", newline="") as stream:
        for row in csv.DictReader(stream):
            if (row["arm"], row["stage"]) == (arm, "final"):
                found.setdefault(row["cell"], []).append(tuple(json.loads(row["setting"])))
    return found


def earlier_settings(folder):
    return json.loads((folder / "settings.json").read_text(encoding="ascii"))


def tune_again(pool, engine, before, out):
    """Repeats the last stage and step 4 for the arms of REPAIRED, after a repair in the engine that moved their ages a
    little. The other arms keep the result of the tuning in `before`. The digest binds the settings to `engine`."""
    found = {arm: finalists(before, arm) for arm in REPAIRED}
    missing = [f"{cell}/{arm}" for cell in CELLS for arm in REPAIRED if cell not in found[arm]]
    if missing:
        raise SystemExit(f"{before}: no finalists for {', '.join(missing[:3])} ({len(missing)} in total)")
    out.mkdir(parents=True)
    with (out / "tuning.csv").open("w", encoding="ascii", newline="") as stream:
        audit = csv.writer(stream)
        audit.writerow(("cell", "arm", "stage", "n_seeds", "setting", "age_geomean"))
        search = Search(pool, lambda cell, arm, seed, setting: simulate(engine, cell, arm, seed, setting)["age"], audit)
        table, logs = {cell: {} for cell in CELLS}, {}
        for cell in CELLS:
            for arm in REPAIRED:
                logs[cell, arm], table[cell][arm] = search.score(cell, arm, found[arm][cell], study6.TUNE_SEEDS, "again")[0]
            stream.flush()
            print(f"Repeated {cell}", flush=True)
        search.carry(table, logs, REPAIRED)
    old = earlier_settings(before)
    table = {cell: {arm: table[cell].get(arm, tuple(setting)) for arm, setting in arms.items()} for cell, arms in old["settings"].items()}
    limits = [fault for fault in old["limits"] if fault[2] not in REPAIRED] + limit_faults(logs)
    write_settings(out, {"design_sha256": design_id(), "baselines_sha256": baseline_digest(engine)}, table, limits)


def tune_to(pool, engine, out):
    """Tunes all cells. After each cell the state is saved, so that a stopped run can go on."""
    state_file = out / "state.json"
    identity = {"design_sha256": design_id(), "baselines_sha256": baseline_digest(engine)}
    state = json.loads(state_file.read_text(encoding="ascii")) if state_file.exists() else identity | {"cells": {}}
    if {key: state[key] for key in identity} != identity:
        raise SystemExit(f"{out}: started with other baselines or another plan. Use a new folder.")
    with (out / "tuning.csv").open("a", encoding="ascii", newline="") as stream:
        audit = csv.writer(stream)
        if not stream.tell():
            audit.writerow(("cell", "arm", "stage", "n_seeds", "setting", "age_geomean"))
        search = Search(pool, lambda cell, arm, seed, setting: simulate(engine, cell, arm, seed, setting)["age"], audit)
        for cell in CELLS:
            if cell not in state["cells"]:
                state["cells"][cell] = {arm: search.tune(cell, arm) for arm in baselines_of(cell)}
                state_file.write_text(json.dumps(state), encoding="ascii")
                stream.flush()
                search.ages.clear()
                print(f"Tuned {cell}, {len(state['cells'])} of {len(CELLS)}", flush=True)
        table = {cell: {arm: tuple(setting) for arm, (setting, _) in arms.items()} for cell, arms in state["cells"].items()}
        logs = {(cell, arm): score for cell, arms in state["cells"].items() for arm, (_, score) in arms.items()}
        search.carry(table, logs)
    write_settings(out, identity, table, limit_faults(logs))


def write_settings(out, identity, table, limits):
    manifest = identity | {"seed_range": [1, 60], "edges": edges(table), "limits": limits, "settings": table}
    # One line for each cell.
    lines = ",\n".join(f"  {json.dumps(cell)}: {json.dumps(arms)}" for cell, arms in table.items())
    head = "".join(f" {json.dumps(key)}: {json.dumps(value)},\n" for key, value in manifest.items() if key != "settings")
    (out / "settings.json").write_text(f'{{\n{head} "settings": {{\n{lines}\n }}\n}}\n', encoding="ascii")
    print(f"{len(manifest['edges'])} settings at an end of their range, {len(manifest['limits'])} ages that rise with the limit")


def validate_settings(manifest):
    if not manifest:
        raise ValueError(f"no tuned settings. Run --tune and copy settings.json to {SETTINGS_FILE.name}")
    if manifest["design_sha256"] != design_id() or manifest["seed_range"] != [1, 60] or manifest["settings"].keys() != CELLS.keys():
        raise ValueError("settings must cover this study and use tuning seeds 1–60")
    table = {cell: {arm: tuple(setting) for arm, setting in arms.items()} for cell, arms in manifest["settings"].items()}
    for cell, arms in table.items():
        if set(arms) != set(baselines_of(cell)):
            raise ValueError(f"{cell}: expected settings for every baseline")
        for arm, setting in arms.items():
            if not valid(cell, arm, setting):
                raise ValueError(f"{cell}/{arm}: invalid baseline setting")
    if manifest["edges"] != edges(table):
        raise ValueError("the settings file does not name its settings at an end of their range")
    return table


def require_plan():
    if not RULE or not PARTS:
        raise ValueError("confirmation requires the frozen RULE and PARTS")
    if not HYPOTHESES:
        raise ValueError("confirmation requires the final hypotheses")
    entries = {f"{cell}/{arm}" for cell, arm, *_ in FROZEN_SETTINGS.get("edges", ())} | \
        {f"{loose}/{arm}" for _, loose, arm, _ in FROZEN_SETTINGS.get("limits", ())}
    missing = sorted(entry for entry in entries if not any(fnmatch.fnmatchcase(entry, pattern) for pattern in NOTES))
    if missing:
        raise ValueError(f"confirmation requires a line in NOTES for {', '.join(missing[:3])} ({len(missing)} in total)")


def write_results(study, out, rows, seeds, mode):
    study6.write_results(study, out, rows, seeds, mode)
    logs = {(cell, arm): statistics.fmean(math.log(rows[cell, arm, seed]["age"]) for seed in seeds)
            for cell in CELLS for arm in baselines_of(cell)}
    with (out / "limits.csv").open("w", encoding="ascii", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(("stricter", "looser", "arm", "age_looser_over_stricter"))
        writer.writerows(limit_faults(logs))
    with (out / "counts.csv").open("w", encoding="ascii", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(("arm", "result", "count", "cells"))
        for arm in ("dense", "v9", "aloha"):
            tested = {cell for tests in HYPOTHESES.values() for cells, other, _ in tests if other == arm for cell in cells}
            found = {"v10 younger": [], "v10 older": [], "open": [], "no test": [cell for cell in CELLS if cell not in tested]}
            for cell in CELLS:
                _, low, high = study6.ratio_interval(study6.compare(rows, seeds, cell, arm, "v10"))
                found["v10 younger" if high < 1 else "v10 older" if low > 1 else "open"].append(cell)
            writer.writerows((arm, result, len(cells), " ".join(cells)) for result, cells in found.items())


if __name__ == "__main__":
    if "--again" in sys.argv:
        parser = argparse.ArgumentParser(description=tune_again.__doc__)
        parser.add_argument("engine", type=Path)
        parser.add_argument("--again", required=True, type=Path, help="folder of the complete tuning")
        parser.add_argument("--out", required=True, type=Path)
        parser.add_argument("--jobs", type=int, choices=range(1, 5), default=4)
        args = parser.parse_args()
        with ThreadPoolExecutor(args.jobs) as workers:
            tune_again(workers, args.engine.resolve(), args.again, args.out)
    else:
        study6.main(sys.modules[__name__])
