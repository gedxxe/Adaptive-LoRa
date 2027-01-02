# Example captures from host tests

Use these captures to exercise `tools/bench_acceptance.py` on `HOST_SM`
inputs. The first four directories retain wire-v8 captures from the native
test `test_bench_acceptance`. The firmware link, security and log code ran
on a PC with a simulated radio, including simulated resets and transmission
edges.

| Directory | Run |
|---|---|
| `host-rotation` | Rotation Mode, four Clients, 32 B samples without a pause |
| `host-adaptive` | Adaptive Mode, same load |
| `host-reset` | One Client, both boards reset at the same time |
| `host-repeat` | One Client that sends a record again, once after a lost Beacon and once after its own reset |
| `host-v11-reset` | Wire v11, complete firmware of one Gateway and one Client with `ID_920_923`, 2000 s, both boards reset at once. It has no `timing.csv`. |

## Score a retained capture

From the repository root, join and score the Rotation Mode capture with a
new CSV name.

```sh
python tools/capture_join.py tools/fixtures/bench/host-rotation --out frames.csv
python tools/bench_acceptance.py tools/fixtures/bench/host-rotation frames.csv --timing tools/fixtures/bench/host-rotation/timing.csv
```

## Generate captures in the current wire format

1. Create the four test directories under one temporary directory and set
   `ADAPTIVE_LORA_BENCH_FIXTURE_DIR` to that parent.
2. Run `pio test -e native -f test_bench_acceptance`. It writes the logs and
   `timing.csv`.
3. Create each `capture.json` from the retained manifest of the same name,
   with the byte counts and SHA-256 values of the new logs. Save the script
   below and run it from the repository root with the temporary directory
   as its argument.

```python
import hashlib, json, sys
from pathlib import Path

for old in Path("tools/fixtures/bench").glob("host-*/capture.json"):
    run = Path(sys.argv[1]) / old.parent.name
    if not run.is_dir():
        continue
    capture = json.loads(old.read_text(encoding="utf-8"))
    for stream in capture["streams"].values():
        log = (run / stream["raw_file"]).read_bytes()
        stream["bytes"], stream["sha256"] = len(log), hashlib.sha256(log).hexdigest()
    (run / "capture.json").write_text(json.dumps(capture, indent=2) + "\n", encoding="utf-8")
```

`bench_acceptance.py` refuses a capture whose logs do not match their SHA-256 values.
