# Example captures from host tests

These retained wire-v8 inputs for `tools/bench_acceptance.py` came from the native test
`test_bench_acceptance`. The firmware link, security and log code ran on a
PC with a simulated radio. Resets and transmission edges are simulated. The
files are `HOST_SM` evidence, not a measurement.

| Directory | Run |
|---|---|
| `host-rotation` | Rotation Mode, four Clients, 32 B samples without a pause |
| `host-adaptive` | Adaptive Mode, same load |
| `host-reset` | One Client, both boards reset at the same time |
| `host-repeat` | One Client that sends a record again, once after a lost Beacon and once after its own reset |

Score one of them from the repository root with a new CSV name:

```sh
python tools/capture_join.py tools/fixtures/bench/host-rotation --out frames.csv
python tools/bench_acceptance.py tools/fixtures/bench/host-rotation frames.csv --timing tools/fixtures/bench/host-rotation/timing.csv
```

To generate equivalent captures in the current wire format, create the four directories in a temporary
directory, set `ADAPTIVE_LORA_BENCH_FIXTURE_DIR` to it and run
`pio test -e native -f test_bench_acceptance`. The SHA-256 values in each
`capture.json` identify the log files.
