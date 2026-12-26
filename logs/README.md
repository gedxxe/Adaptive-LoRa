# Recorded output

This folder holds the output of builds, tests and models that a page, a claim or a test uses. The [report](../docs/research/README.md) gives the results, and [the reproduction guide](../docs/research/EXPERIMENTS.md) repeats them. The [build memory](../docs/en/BUILD_MEMORY.md) uses the build logs.

Do not edit a recorded file. A file name starts with its iteration, for example `test/iteration-087-slot-times.log`. The [verification guide](../docs/agents/VERIFY.md#saving-output) gives the format of a new log.

These files support retained results:

| Iteration | Files |
|---|---|
| 073 | [Model manifest](test/iteration-073-model-manifest.json) with the source hashes of the runs |
| 076 | [Model manifest](test/iteration-076-model-manifest.json), [delivery gap of each Client](test/iteration-076-model-client-gaps.csv.gz), [installer and model tests](test/iteration-076-focused.log) |
| 077 | [Rotation tests](test/iteration-077-focused.log) |

Older files are in Git only:

```sh
git ls-tree -r --name-only 0f961f8 logs
git show 0f961f8:logs/test/iteration-066-capacity-model.log
```

A log that a page names must exist here, or the page names the commit that holds it. No file contains secrets, keys, device numbers or personal data. Raw field captures stay in private storage. Replace local paths with placeholders such as `<WORKSPACE>`.
