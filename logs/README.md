# Recorded output

This folder holds the output of builds, tests and models that a page, a claim or a test uses. The [report](../docs/research/README.md) gives the results, and [the reproduction guide](../docs/research/EXPERIMENTS.md) repeats them. The [build memory](../docs/en/BUILD_MEMORY.md) uses the build logs.

Do not edit a recorded file. A file name starts with its iteration, for example `test/iteration-087-slot-times.log`. The [verification guide](../docs/agents/VERIFY.md#saving-output) gives the format of a new log.

These files support retained results:

| Iteration | Files |
|---|---|
| 058, 062 | [Statistics of the first fixed-SF grid](test/iteration-058-freshness-final-analysis.txt), [recalculated from its rows](test/iteration-062-research-freshness.log) |
| 068 | [Checksums of the first](test/iteration-068-duty-initial/SHA256SUMS.txt) and [second duty plan](test/iteration-068-duty-adaptive/SHA256SUMS.txt). The two listed files `aggregate.csv.gz` and `stats.csv.gz` are in Git only. |
| 073 | [Model manifest](test/iteration-073-model-manifest.json) with the source hashes of the runs |
| 076 | [Model manifest](test/iteration-076-model-manifest.json), [summary](test/iteration-076-model-summary.csv), [delivery gap of each Client](test/iteration-076-model-client-gaps.csv.gz), [installer and model tests](test/iteration-076-focused.log) |
| 077 | [Rotation tests with the sweep of each registry size](test/iteration-077-focused.log) |

Older files are in Git only:

```sh
git ls-tree -r --name-only 0f961f8 logs
git show 0f961f8:logs/test/iteration-068-duty-adaptive-diagnosis.log
```

A log that a page names must exist here, or the page names the commit that holds it. No file contains secrets, keys, device numbers or personal data. Raw field captures stay in private storage. Replace local paths with placeholders such as `<WORKSPACE>`.
