# Build, test and capture records

Output of builds, tests, models and captures that a current page, claim
or test uses. Start with the [results](../docs/research/RESULTS.md) and
the [build memory](../docs/en/BUILD_MEMORY.md).

Iteration 088 removed about 1,390 older files from the tree. They remain in Git:

```sh
git ls-tree -r --name-only 0f961f8 logs
git show 0f961f8:logs/test/iteration-064-results-summary.txt
```

A publication bundle cites a commit and includes its analysis settings,
anonymized field data and the logs that reproduce its claims. Raw field
captures and device numbers stay in private storage.

Save full command output here when it is useful for debugging or audit.
Current iterations use `logs/build/iteration-NNN-build.log`,
`logs/test/iteration-NNN-native.log` and
`logs/test/iteration-NNN-python.log`, with a short suffix for a focused
run. The [verification guide](../docs/agents/VERIFY.md#saving-output)
describes the format. Earlier files keep their original names.

Every log that a page references must exist, or the page links to the
commit that holds it. No secrets, keys, device numbers or personal data.
Replace workstation paths with placeholders such as `<WORKSPACE>`.
