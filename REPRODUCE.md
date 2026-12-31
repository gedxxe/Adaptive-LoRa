# How to reproduce the paper

There are three levels. The first needs Python, for one table also NumPy and SciPy, and takes seconds, the second repeats the simulations, and the third runs the complete firmware on a computer. No level uses a radio: nothing in the paper was measured on air.

| Level | What it checks | Needs | Time |
|---|---|---|---|
| 1 | The tables follow from the recorded runs | Python 3.10 or later. The basic networks also need NumPy and SciPy | Seconds |
| 2 | The recorded runs follow from the source and the seeds | A C++17 compiler, called `g++`, and macOS or Linux | 17 min to some hours for each study |
| 3 | The firmware passes its tests on a host | Python 3.11, PlatformIO, Mbed TLS sources | Up to some hours |

A repetition with the same seeds gives the same runs. It checks the computation and adds no evidence.

## Which commit

| Content | Commit | Name in the repository |
|---|---|---|
| Firmware, analysis and all recorded runs of the paper | The commit that the paper names | |
| Basic networks and their variations: the calendar and the other baselines, and the earlier design, 45,040 runs | `2f65e7a9` | Plan 7 |
| Basic networks and their variations: the present design, 4,920 runs | Engine sources of `c5998a88`, script of the commit that the paper names | Iteration 101 |
| Joint disturbances with the earlier design, 1,920 evaluation runs | `9c277daa` | Plan 8 |
| Joint disturbances with the present design, 4,032 evaluation runs | `2d8c079b`, engine sources of `90630206` | Plan 9 |

Each study has its own commit because the model changed between them. The rows of a study come only from its own commit. The comparison in the basic networks pairs two of them by network and seed: the present design of iteration 101 and the baselines of Plan 7. The engine of `c5998a88` repeats an archived row of the calendar (seed 9921) in each of the 123 networks. [Record](logs/test/iteration-101-basic-networks.md)

```sh
git clone https://github.com/gedxxe/Adaptive-LoRa.git
cd Adaptive-LoRa
```

## Level 1: tables from the recorded runs

At the commit that the paper names, in the root of the repository:

| Result | Command | Expected |
|---|---|---|
| Joint disturbances, present design | `python -m tools.plan9_record --check` | Ends without an error. The headline is 1.8126 [1.7420, 1.8859] over seeds and [1.4119, 2.3269] over networks. The command first compares the SHA-256 of the archived files |
| Basic networks and variations, present design | `uv run --no-project --with numpy==2.1.3 --with scipy==1.14.1 python -m tools.v11_basic_tables`, or `python -m tools.v11_basic_tables` where NumPy and SciPy are installed | Schedule against calendar 0.976 [0.974, 0.978] in the 21 basic networks. Simultaneous count over 123 networks: younger data in 76, older in 35, not distinguishable in 12 |
| The same networks with the earlier design (Plan 7, historical, not the result of the paper) | `python -m tools.v10_tables` | All tables and tests of Plan 7, with its count of 69, 35 and 19 |
| Bounds on the wait (Proposition 3) | `python -m tools.experiments.bounds.wait_bound` | H 21, 21, 21, 24, 35 and H_r 48, 39, 33, 29, 35 sent Beacons at limits of 0.5, 0.7, 1, 2 % and without a limit |

The command for the basic networks reads `logs/test/iteration-101-basic-rows.csv.gz` for the present design and `logs/test/iteration-093-wire-v10-runs.csv.gz` for the baselines. The rows of Plan 8 with the earlier design are in `logs/test/iteration-094-joint-runs.csv.gz`, and those of the runs on the causes in `logs/test/iteration-095-weak-client-cause.csv` and `iteration-095-common-calendar.csv`.

## Level 2: new runs of the model

Make one checkout for each study, so that your working copy stays clean:

```sh
git worktree add ../plan7 2f65e7a9
git worktree add ../plan8 9c277daa
git worktree add ../plan9 2d8c079b
```

**Plan 7 and Plan 8** need the engine first. Run this in `../plan7` and again in `../plan8`:

```sh
mkdir -p .pio/engine
g++ -std=c++17 -O2 -Iinclude -Isrc -o .pio/engine/lora_experiment \
    tools/experiments/engine/lora_experiment.cpp src/app/adr_policy.cpp \
    src/common/protocol/freshness_scheduler.cpp src/common/protocol/multiclient_protocol.cpp \
    src/common/protocol/frame_codec.cpp src/common/radio/airtime_accountant.cpp
```

| Study | Command in its checkout | Time in the study |
|---|---|---|
| Plan 7, baselines and earlier design | `python -m tools.v10_study .pio/engine/lora_experiment --confirm --out .pio/v10-confirm --jobs 4` | 43 min with four jobs, without the tuning of the baselines |
| Plan 8 | `python -m tools.v10_joint_study .pio/engine/lora_experiment --out .pio/v10-joint --until evaluation` | 17 min with four jobs, with the tuning (28,336 runs) |
| Plan 9 | `python -m tools.v11_unseen_study evaluation --out ../plan9-out --workers 4` | 4.4 h of engine time, summed over the jobs, with the tuning (223,776 runs) |

**The present design in the basic networks** needs the engine of `c5998a88` and the script of the paper's commit:

```sh
git worktree add ../basic c5998a88
(cd ../basic && mkdir -p .pio/engine && g++ -std=c++17 -O2 -Iinclude -Isrc -o .pio/engine/lora_experiment \
    tools/experiments/engine/lora_experiment.cpp src/app/adr_policy.cpp \
    src/common/protocol/freshness_scheduler.cpp src/common/protocol/multiclient_protocol.cpp \
    src/common/protocol/frame_codec.cpp src/common/radio/airtime_accountant.cpp)
python -m tools.v11_basic_runs basic ../basic/.pio/engine/lora_experiment basic.csv
```

This makes 4,920 runs, two at a time. Its time was not recorded. A stopped run goes on with the same command.

Plan 9 builds its own engine and refuses to run if the sources differ from the frozen ones. It projects the time from its first runs and stops if the projection exceeds four hours. It can go on after an interruption with the same command. To see the plan without running it: `python -m tools.v11_unseen_study dry-run`. The hash printed there is that of a compact form of the manifest, `180ca75f...`. The record names the hash of the saved file `manifest.json`, `010f6dc0...`. Both belong to the same manifest.

Compare new rows with the archived ones by network, policy and seed:

| Study | Archived rows |
|---|---|
| Plan 7 | `logs/test/iteration-093-wire-v10-runs.csv.gz` |
| Present design in the basic networks | `logs/test/iteration-101-basic-rows.csv.gz` |
| Plan 8 | `logs/test/iteration-094-joint-runs.csv.gz` |
| Plan 9 | `logs/test/iteration-095-plan-9-rows.csv.gz`, settings in `iteration-095-plan-9-settings.json` |

Of the tuning of Plan 9 the scores are archived, not the single runs. Another compiler or processor can change the last digits.

**Known error in Plan 7.** Its engine moved the turns of the Clients also when the airtime limit deferred the Beacon, which the firmware does not do. On 20 development seeds the repair changed the mean age in 19 of the 123 networks, by factors between 0.996 and 1.002, and each interval included 1. The 45,040 runs of Plan 7 were not repeated. Only the schedule ran again in these networks, with the present design and the repaired engine of `c5998a88`, while the baselines keep their archived rows.

## Statistics that the paper does not spell out

- **What was fixed when (Plan 9).** Networks, seeds, model and the rule for the verdict were fixed before the tuning and the evaluation. Then each calendar was tuned on 20 separate seeds, its setting was frozen, and the policies were compared on 24 paired evaluation seeds.
- **Search of the calendar.** 1,116 settings for each network and queue: repeats, SF margin, slot weights, hold time, synchronization interval, guard time and use of the airtime limit.
- **Interval over seeds.** The unit is the mean log ratio over the networks for one seed. Student t with 23 degrees of freedom.
- **Interval over networks.** The unit is the mean log ratio of one network. The variance is pooled within the two groups of limits, with 18 degrees of freedom.
- **Other intervals of Plan 9.** Bonferroni correction for 867 comparisons.
- **Plan 8.** The headline fixed beforehand uses ten of the 40 networks: 1.637 [1.380, 1.941] over the profiles. Over all 40 the ratio is 1.664 [1.469, 1.884].

## Level 3: the firmware on a computer

At the commit of the paper. [CI.md](docs/en/CI.md#set-up-the-tools) explains the tools and the Mbed TLS sources, also for Windows.

```sh
python3.11 -m venv .pio/host-venv && . .pio/host-venv/bin/activate
python -m pip install -r tools/ci/platformio.in -r tools/ci/requirements.in
export ADAPTIVE_LORA_MBEDTLS_DIR="$PWD/$(sh tools/ci/fetch_mbedtls.sh .pio/mbedtls | tail -1)"
pio test -e native
```

Every suite must pass. The tests run the link code, the queues and the cryptography of a Gateway and its Clients with a simulated radio, clock and flash. To build the image for a board: `pio run -e heltec_wifi_lora_32_V3_secure`. Two clean builds of one commit on one type of host gave the same image.
