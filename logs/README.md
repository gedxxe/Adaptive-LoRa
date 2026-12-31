# Recorded output

This folder holds the output of builds, tests and models that a page, a claim or a test uses. The [report](../docs/research/README.md) gives the results, and [the reproduction guide](../docs/research/EXPERIMENTS.md) repeats them. The [build memory](../docs/en/BUILD_MEMORY.md) uses the build logs.

Do not edit a recorded file. A file name starts with its iteration, for example `test/iteration-090-native.log`. The [verification guide](../docs/agents/VERIFY.md#saving-output) gives the format of a new log.

These files support retained results:

| Iteration | Files |
|---|---|
| 054 | [Airtime formula against RadioLib](test/iteration-054-rf-airtime-airtime-crosscheck.log) for the RF profiles |
| 076 | [Tests of the installer and the capacity model](test/iteration-076-focused.log) |
| 087 | Band filter declaration of a Gateway (ADR-109), before and after the change: firmware ([before](test/iteration-087-filter-red-native.log), [after](test/iteration-087-filter-green-native.log)), bench acceptance ([before](test/iteration-087-filter-red-bench.log), [after](test/iteration-087-filter-green-bench.log)), provisioning ([before](test/iteration-087-filter-red-provision.log), [after](test/iteration-087-filter-green-provision.log)) |
| 089 | Runs of the wire v8 study: first [rows](test/iteration-089-wire-v8-first-runs.csv.gz), second [rows](test/iteration-089-wire-v8-runs.csv.gz). The [reproduction guide](../docs/research/EXPERIMENTS.md#wire-v8-two-formats-before) links the others |
| 089 | First set of checks, each log names its commit: [image](build/iteration-089-build.log), native tests in [Adaptive](test/iteration-089-native.log) and [Rotation Mode](test/iteration-089-native-rotation.log), [sanitizers](test/iteration-089-sanitizers.log), [Python tests](test/iteration-089-python.log) |
| 089 | Later set of checks (`check3`), each log names its commit: [image](build/iteration-089-check3-build.log), native tests in [Adaptive](test/iteration-089-check3-native.log) and [Rotation Mode](test/iteration-089-check3-native-rotation.log), [sanitizers](test/iteration-089-check3-sanitizers.log), [Python tests](test/iteration-089-check3-python.log) |
| 089 | Final checks: [image](build/iteration-089-final-build.log). The [error log](../docs/en/ERROR_LOG.md#evidence-of-err-172-to-err-208) links the tests |
| 090 | Checks after the third study: [best constant span of each cell](test/iteration-090-wire-v9-constant-span.csv.gz), [calendar with one repeat](test/iteration-090-wire-v9-one-repeat.csv), [calendar settings outside the search](test/iteration-090-wire-v9-calendar-edge.log), [calendar with 15 repeats](test/iteration-090-wire-v9-calendar-15-repeats.csv), [retuned calendar with known sampling times](test/iteration-090-wire-v9-calendar-known-sampling-times.csv), [ages of firmware and model](test/iteration-090-bench-model.csv) |
| 090 | [Settings of ALOHA outside the search](test/iteration-090-wire-v9-tuning-edge.log) of the second and third study, seeds 1 to 12. The first study: [map](test/iteration-090-wire-v9-first-map.csv) and [rows](test/iteration-090-wire-v9-first-runs.csv.gz), with the fault of ERR-229. The second study: [map](test/iteration-090-wire-v9-second-map.csv) and [rows](test/iteration-090-wire-v9-second-runs.csv.gz), with the fault of ERR-232 |
| 090 | Checks: [image](build/iteration-090-build.log), native tests in [Rotation Mode](test/iteration-090-native-rotation.log), [Python tests](test/iteration-090-python.log) |
| 091 | [Python tests](test/iteration-091-python.log) and [scheduler suite](test/iteration-091-scheduler.log) after the tools of wire v7 left |
| 092 | Independent stable-periodic model: [first calendar](test/iteration-092-independent-model-first.csv), [independently tuned calendar](test/iteration-092-independent-model-tuned.csv), [calendar sensitivity](test/iteration-092-independent-model-calendar-sensitivity.csv), [adaptive sensitivity](test/iteration-092-independent-model-adaptive-sensitivity.csv), [verification](test/iteration-092-independent-model-checks.log) |
| 092 | [Diagnosis of drifting links and random samples](test/iteration-092-drift-and-random-samples.md) with four variants of the rule that were not adopted |
| 092 | [Fairness review](test/iteration-092-fairness-review.md): load, loss, interference, link margin, packet length, other calendars and ALOHA with carrier sense |
| 092 | [Slots with a lifetime](test/iteration-092-slot-lifetime.md), a prototype that was not adopted |
| 092 | [Repeat filter and flash store](test/iteration-092-record-filter-and-store.md), two host tests |
| 092 | Checks: [native tests](test/iteration-092-native.log), [Python tests](test/iteration-092-python.log) |
| 093 | [Development of the schedule for wire v10](test/iteration-093-development.md): the five parts, their merge in all 121 cells, open findings, and corrections to three earlier logs |
| 093 | Checks: [image](build/iteration-093-build.log), native tests in [Adaptive](test/iteration-093-native.log) and [Rotation Mode](test/iteration-093-native-rotation.log), [long-run test](test/iteration-093-long-soak.log) |
| 094 | [Event agreement of firmware and engine](test/iteration-094-event-agreement.md) with 128 Clients, with the scripts and the patches of both programs |
| 094 | Plan 8, 40 joint scenarios: [scenarios](test/iteration-094-joint-scenarios.csv), [tuning](test/iteration-094-joint-tuning.csv.gz) and [settings](test/iteration-094-joint-settings.json) of the calendar, [runs](test/iteration-094-joint-runs.csv.gz), [rows for the analysis](test/iteration-094-joint-rows.jsonl.gz), [results](test/iteration-094-joint-results.json), [manifest](test/iteration-094-joint-manifest.json), [state of the runner](test/iteration-094-joint-state.json), [output](test/iteration-094-joint-run.log) |
| 094 | [Ablation of the disturbances of plan 8](test/iteration-094-joint-ablation.md), exploring only, with its [rows](test/iteration-094-joint-ablation-rows.json.gz) |
| 094 | Checks at `4d06e56`: [image](build/iteration-094-build.log), native tests in [Adaptive](test/iteration-094-native.log) and [Rotation Mode](test/iteration-094-native-rotation.log), [Python tests](test/iteration-094-python.log) |
| 095 | [Root cause of the loss under joint disturbances](test/iteration-095-root-cause.md), exploring only, with its [rows](test/iteration-095-root-cause-rows.csv.gz) and [patch](test/iteration-095-root-cause.patch) |
| 095 | [Longer rescue for Clients without a Beacon](test/iteration-095-late-rescue.md), development runs of ADR-121, with their [rows](test/iteration-095-late-rescue-rows.csv.gz) |
| 095 | [Rescue rule told by the Beacon](test/iteration-095-told-rescue.md), development runs of ADR-122, with their [rows](test/iteration-095-told-rescue-rows.csv.gz) |
| 095 | [Rule of wire v11 as the firmware can run it](test/iteration-095-wire-v11.md), development runs on an earlier engine, with their [rows](test/iteration-095-wire-v11-rows.csv.gz) |
| 095 | [Which Clients count for the rescue rule](test/iteration-095-who-counts.md), ADR-123 acceptance, default queue comparison and corrections from the earlier engine |
| 095 | [Wire v11 after the engine agreement correction](test/iteration-095-wire-v11-agreement.md), with the [rerun rows](test/iteration-095-wire-v11-agreement-rows.csv.gz) and [fresh-seed comparison](test/iteration-095-wire-v11-agreement-fresh.csv.gz). This earlier engine selects samples at launch in open and rescue slots. |
| 095 | [Wire v11 with sample selection at launch](test/iteration-095-wire-v11-launch.md), with the [final rows](test/iteration-095-wire-v11-launch-rows.csv.gz) and [fresh-seed comparison](test/iteration-095-wire-v11-launch-fresh.csv.gz). Earlier comparison. |
| 095 | [Final wire v11 versus wire v10 comparison](test/iteration-095-wire-v11-comparison.md), with [paired development rows](test/iteration-095-wire-v11-comparison-rows.csv.gz) for both queues, the weak-share sweep, dead boards and hourly reporters, with the [independent rescue-repair judgement rows](test/iteration-095-wire-v11-comparison-err-280-judgement-rows.csv.gz) and the [earlier comparison rows](test/iteration-095-wire-v11-comparison-count-refused-0-rows.csv.gz). |
| 095 | [Plan 9: wire v11 against a tuned calendar and wire v10 in unseen networks](test/iteration-095-plan-9.md), with its [evaluation rows](test/iteration-095-plan-9-rows.csv.gz), [chosen settings and hashes](test/iteration-095-plan-9-settings.json) [tuning scores](test/iteration-095-plan-9-tuning.csv.gz) and the [Python tests](test/iteration-095-plan-9-python.log) at `8fa80391` |
| 095 | [Development runs after plan 9](test/iteration-095-weak-client-cause.md) on its used cells: why weak Clients lose, with [rows](test/iteration-095-weak-client-cause.csv) and [patch](test/iteration-095-weak-client-cause.patch), and a calendar with one setting for all networks, with [rows](test/iteration-095-common-calendar.csv) and [selection](test/iteration-095-common-calendar-selection.csv.gz) |
| 095 | Checks at `6a92bba`: [image](build/iteration-095-build.log), native tests in [Adaptive](test/iteration-095-native.log) and [Rotation Mode](test/iteration-095-native-rotation.log), [Python tests](test/iteration-095-python.log), [fault runs of 13 h](test/iteration-095-fault-runs.log) |
| 096 | [Judgement of the default queue](test/iteration-096-default-queue.md), rows of [candidate 1](test/iteration-096-default-queue-candidate1.csv.gz) and [candidate 2](test/iteration-096-default-queue-candidate2.csv.gz) |
| 096 | [Remedies at Gateway limits below 1 %](test/iteration-096-below-one-percent.md), refused, with [rows](test/iteration-096-below-one-percent.csv.gz) and [patch](test/iteration-096-below-one-percent.patch) |
| 096 | Checks at `20493a0`: [image](build/iteration-096-build.log), native tests in [Adaptive](test/iteration-096-native.log) and [Rotation Mode](test/iteration-096-native-rotation.log), [Python tests](test/iteration-096-python.log), [fault runs of 13 h](test/iteration-096-fault-runs.log) |
| 097 | [A filled queue empties again](test/iteration-097-drain.md), with the [judged rows](test/iteration-097-drain-judged.csv.gz), the [runs of the cure](test/iteration-097-drain-cure.csv), the [development rows](test/iteration-097-drain-development.csv.gz), the [neighbours](test/iteration-097-drain-neighbours.csv.gz) and the [refused guard](test/iteration-097-drain-guard.csv.gz) |
| 097 | [The move of the rescue grid after a restart](test/iteration-097-grid-move.md) (ERR-292), with its [restarts](test/iteration-097-grid-move-restarts.csv.gz) and [Clients](test/iteration-097-grid-move-clients.csv.gz) |
| 097 | Checks at `10d29692`: [image](build/iteration-097-build.log), native tests in [Adaptive](test/iteration-097-native.log) and [Rotation Mode](test/iteration-097-native-rotation.log), [Python tests](test/iteration-097-python.log), [fault runs of 13 h](test/iteration-097-fault-runs.log) |
| 098 | [The drain rule without the short step](test/iteration-098-step.md), refused, with the [outage runs](test/iteration-098-step-cure.csv) and the [ages](test/iteration-098-step-age.csv.gz) |
| 098 | Checks at `b8f1ab84`: [image](build/iteration-098-build.log), native tests in [Adaptive](test/iteration-098-native.log) and [Rotation Mode](test/iteration-098-native-rotation.log), [Python tests](test/iteration-098-python.log) of `6218f6c1` |
| 098 | [Fault runs of 13 h](test/iteration-098-fault-runs.log) at `c899a078` |
| 099 | [The refused candidate](test/iteration-099-candidate.md) with the [return test](test/iteration-099-return.csv) and the [mean age of each run](test/iteration-099-candidate-model.csv) (`MODEL`), set, cell and seed. The adaptive columns come from the engine of local commit `d5609b90` with added observation counters, the calendars from the engine of plan 9 (`90630206`). `age_beacon_sf` uses the first, unweighted choice of the SF, `candidate_beacon_sf` is the choice of the candidate. Seed 903001 has only stock and the queue part: the ratio 0.917 of the queue part alone includes it, all other ratios do not, and with the same 11 seeds it is 0.913 [0.899, 0.928]. The engine of this repository at `8df5f922` gave the same `age_stock` and the same `age_candidate` at SF9 in all 2,332 runs with seeds 903002 to 903012. It has no option for a Beacon at SF10, so the other 418 candidate runs cannot be repeated with it. |
| 099 | Checks of the report branch: [Python tests](test/iteration-099-report-python.log), [three native suites in both modes](test/iteration-099-report-native.log) |
| 100 | [Stack and planner cost for 128 Clients](test/iteration-100-resources.md), static analysis and instruction counts on the host |
| 100 | [The state in which four Clients got no slot](test/iteration-100-wait-trap.md) without the rule that refuses such a table (`MODEL`) |
| 100 | [Random faults in the complete firmware](test/iteration-100-random-faults.md) (`HOST_SM`), 72 runs in Adaptive Mode and 30 in Rotation Mode, one row for each seed |
| 100 | [The exponent of the score](test/iteration-100-score-exponent.md): the span that the planner chooses with eight exponents at eight limits (`MODEL`) |
| 100 | Checks at `c5998a88`: [image](build/iteration-100-build.log), native tests in [Adaptive](test/iteration-100-native.log) and [Rotation Mode](test/iteration-100-native-rotation.log), [Python tests](test/iteration-100-python.log) |
| 101 | [Wire v11 in the basic networks, and calendars with another guard or wrong periods](test/iteration-101-basic-networks.md), `MODEL`, with the [rows of plane and variations](test/iteration-101-basic-rows.csv.gz), the [rows of the joint networks](test/iteration-101-joint-rows.csv.gz) and the [patch](test/iteration-101-wrong-periods.patch) |
| 101 | [The loss persists with four faults of the schedule repaired and one repaired in part](test/iteration-101-faults.md), and with 20 other changes behind switches in the model, `MODEL`. [Rows, scripts and patches](test/iteration-101-faults/) |
| 101 | [Where the loss against the tuned calendar comes from](test/iteration-101-ladder.md): the schedule with ideal knowledge step by step, and the calendar with handicaps, `MODEL`, with a return test of the refused candidate, `HOST_SM`. [Rows, scripts and patch](test/iteration-101-ladder/). Fourteen arms have only one to four seeds |
| 102 | [Four faults of the schedule repaired](test/iteration-102-repairs.md) (ERR-295, 299, 300, 307): the repaired engine against the engine before in used networks, `MODEL`, and the learned rate, `HOST_SM`. [Rows, scripts and patches](test/iteration-102-repairs/) |
| 102 | [Wire v11 against pure ALOHA with equal collision rules](test/iteration-102-aloha.md) and with one common ALOHA setting, `MODEL`. [Rows, scripts and patch](test/iteration-102-aloha/) |

The files of the studies of wire v8 to v10 (iterations 089, 090 and 093) that are not in this table are linked from the [reproduction guide](../docs/research/EXPERIMENTS.md).

Older files are in Git only. Commit `c558ae8` holds the other logs of iterations 051 to 088, and `0f961f8` more of the first 085:

```sh
git show c558ae8:logs/README.md
git show c558ae8:logs/test/iteration-088-baselines-summary.txt
git ls-tree -r --name-only 0f961f8 logs
git show 0f961f8:logs/test/iteration-068-duty-adaptive-diagnosis.log
```

A log that a page names must exist here, or the page names the commit that holds it. No file contains secrets, keys, device numbers or personal data. Raw field captures stay in private storage. Replace local paths with placeholders such as `<WORKSPACE>`.
