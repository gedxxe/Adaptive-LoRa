# HOST bench acceptance traces

The native suite `test_bench_acceptance` runs the production link,
security and serial logger over LinkPair. The fixture sink emits
`APP_PAYLOAD` in the stock Gateway format. The native harness supplies
the initial profile and schedule metadata, the simulated reset markers,
and the simulated TX edges. There were no radios or instruments.

The fixtures cover a four-Client rotation, a four-Client freshness
schedule and a one-Client simultaneous reset. The two group runs
submit a new 32 B sample whenever the payload port becomes free.
The reset run starts traffic again with fresh link objects and the
same stored credentials.

From the repository root:

```powershell
$run = 'tools/fixtures/bench/host-rotation'
$frames = Join-Path $env:TEMP 'adaptive-lora-host-rotation-frames.csv'
python tools/capture_join.py $run --out $frames
python tools/bench_acceptance.py $run $frames --timing (Join-Path $run 'timing.csv')
```

Use a new CSV filename on each invocation of `capture_join.py`.
To regenerate the raw CPU-only traces, create the three `host-*`
directories in a temporary directory, set
`ADAPTIVE_LORA_BENCH_FIXTURE_DIR` to their parent, and run
`pio test -e native -f test_bench_acceptance`. Compare the generated
logs and timing files with these fixtures. The run-record hashes
identify the checked-in byte streams.
