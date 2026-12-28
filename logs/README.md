# Recorded output

This folder holds the output of builds, tests and models that a page, a claim or a test uses. The [report](../docs/research/README.md) gives the results, and [the reproduction guide](../docs/research/EXPERIMENTS.md) repeats them. The [build memory](../docs/en/BUILD_MEMORY.md) uses the build logs.

Do not edit a recorded file. A file name starts with its iteration, for example `test/iteration-087-slot-times.log`. The [verification guide](../docs/agents/VERIFY.md#saving-output) gives the format of a new log.

These files support retained results:

| Iteration | Files |
|---|---|
| 051 | [Rotation and SF models](test/iteration-051-models.log), seeds 41 to 48, for the SF start rules of ADR-060 |
| 058, 062 | [Statistics of the first fixed-SF grid](test/iteration-058-freshness-final-analysis.txt), [recalculated from its rows](test/iteration-062-research-freshness.log) |
| 059, 064 | Study plans in the model, before ([059](test/iteration-059-results-summary.txt)) and after ([064](test/iteration-064-results-summary.txt)) the model changes between them. Iteration 066 repeats both. |
| 061 | [First delivery of 128 stationary Clients](test/iteration-061-long-soak.log), seeds 41 to 48, for ERR-095 and R21 |
| 064 | [Intervals of the state machines on the host](test/iteration-064-host-summary.csv), repeated in iteration 066 |
| 066 | [Sweep and airtime for each population and SF mix](test/iteration-066-capacity-model.log) in the capacity model |
| 067 | [State machines on the host](test/iteration-067-host-full.log) from the nightly run, and [its rows](test/iteration-067-host-runs.csv). `tools/test_experiment_replay.py` recalculates the rows and the summary. |
| 068 | [Checksums of the first](test/iteration-068-duty-initial/SHA256SUMS.txt) and [second duty plan](test/iteration-068-duty-adaptive/SHA256SUMS.txt). The two listed files `aggregate.csv.gz` and `stats.csv.gz` are in Git only. |
| 073 | [Model manifest](test/iteration-073-model-manifest.json) with the source hashes of the runs |
| 076 | [Model manifest](test/iteration-076-model-manifest.json), [summary](test/iteration-076-model-summary.csv), [delivery gap of each Client](test/iteration-076-model-client-gaps.csv.gz), [installer and model tests](test/iteration-076-focused.log) |
| 077 | [Rotation tests with the sweep of each registry size](test/iteration-077-focused.log) |
| 088 | Comparison of the engine before and after its changes for the [first](test/iteration-088-baselines-identity.log) and [second plan](test/iteration-088-second-identity.log): the earlier plans at one seed each, 1,019 and 1,211 runs, 0 differ. Manifests of the second study: [weight](test/iteration-088-weight-manifest.json), [return](test/iteration-088-return-manifest.json), [reserve](test/iteration-088-reserve-manifest.json) |
| 090 | Checks after the third study: [best constant span of each cell](test/iteration-090-wire-v9-constant-span.csv.gz), [calendar with one repeat](test/iteration-090-wire-v9-one-repeat.csv), [calendar settings outside the search](test/iteration-090-wire-v9-calendar-edge.log), [calendar with 15 repeats](test/iteration-090-wire-v9-calendar-15-repeats.csv), [retuned calendar with known sampling times](test/iteration-090-wire-v9-calendar-known-sampling-times.csv), [ages of firmware and model](test/iteration-090-bench-model.csv) |
| 090 | [Settings of ALOHA outside the search](test/iteration-090-wire-v9-tuning-edge.log) of the second and third study, seeds 1 to 12. The first study: [map](test/iteration-090-wire-v9-first-map.csv) and [rows](test/iteration-090-wire-v9-first-runs.csv.gz), with the fault of ERR-229. The second study: [map](test/iteration-090-wire-v9-second-map.csv) and [rows](test/iteration-090-wire-v9-second-runs.csv.gz), with the fault of ERR-232 |

Older files are in Git only:

```sh
git ls-tree -r --name-only 0f961f8 logs
git show 0f961f8:logs/test/iteration-068-duty-adaptive-diagnosis.log
```

A log that a page names must exist here, or the page names the commit that holds it. No file contains secrets, keys, device numbers or personal data. Raw field captures stay in private storage. Replace local paths with placeholders such as `<WORKSPACE>`.
