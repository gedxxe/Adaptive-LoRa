# Experiment framework contract (iteration 059)

Owner: the supervisor of iteration 059. Workers implement against this
page and do not change it; a worker who finds a gap or a contradiction
reports it in `worker_done` instead of guessing. Every rule of
[AGENTS.md](../../../AGENTS.md) applies.

## Purpose

A publication-grade, reproducible experiment framework that evaluates
the scheduling and SF policies of Adaptive-LoRa under matched
conditions, reports trade-offs including unfavorable results, and keeps
every evidence class apart. It must not be tuned to make any policy look
good.

## Evidence classes

Every output row, table, figure and claim carries exactly one label:

| Label | Meaning |
|---|---|
| `ANALYTICAL` | Closed-form computation from the production equations |
| `MODEL` | Frame-level simulation (`tools/experiments/engine/`) linking production code, with a modeled channel |
| `HOST_SM` | Production Gateway and Client state machines on the host over the fake radio (`test/test_experiments/`) |
| `HIL` | Hardware in the loop. NOT MEASURED in this iteration |
| `BENCH` | Physical bench measurement. NOT MEASURED in this iteration |
| `FIELD` | Field measurement. NOT MEASURED in this iteration |

Nothing labeled `MODEL` or `HOST_SM` is RF evidence. `HIL`, `BENCH` and
`FIELD` results exist only as executable procedures with NOT MEASURED.

## Ownership

| Path | Owner |
|---|---|
| `tools/experiments/engine/**`, `tools/test_experiment_engine.py` | Worker E (engine) |
| `tools/experiments/*.py`, `tools/experiments/configs/**`, `tools/experiments/claims.json`, `tools/test_experiment_framework.py`, `docs/research/EXPERIMENTS.md`, `docs/research/CLAIMS.md` | Worker F (framework) |
| `test/test_experiments/**`, `tools/experiments/host/**`, `tools/test_experiment_host.py`, `tools/test_research_sync.py`, `docs/en/EXPERIMENT_PROCEDURES.md` | Worker H (host and procedures) |
| `src/**`, `include/**`, `platformio.ini`, `test/support/**`, `tools/check_consistency.py`, every record (`docs/en/BUILD_MEMORY.md`, `ERROR_LOG.md`, `DECISIONS.md`, `PROGRESS.md`, `CHANGELOG.md`, `docs/agents/**`, `README*`, `AGENTS.md`, zh-CN pages) | Supervisor only |

A worker edits only its own paths. If production code (`src/`,
`include/`, `test/support/`) needs a change, the worker describes the
exact change in its report; it never makes it.

## Engine command line (Worker E implements, Worker F calls)

```text
lora_experiment --scenario FILE --sf-policy NAME --access NAME --seed N --out DIR
lora_experiment --list
lora_experiment --header
```

- `FILE` is plain text, one `key=value` per line, `#` starts a comment.
  Every key below has a default; an unknown key, a malformed value or a
  value outside its range exits with code 2 and one line on stderr.
- `DIR` receives `run.csv` (header plus one row), `clients.csv` (header
  plus one row per Client) and, when `trace=1`, `frames.csv`. The engine
  never writes outside `DIR`.
- `--list` prints every SF policy and access policy name, one per line,
  as `sf:NAME` or `access:NAME`, with its implementation class
  (`production`, `faithful`, `adapted`, `inspired`) after a comma.
- Exit code 0 on success. The same scenario, policies and seed give the
  same `run.csv` and `clients.csv` bytes except the timing columns
  `select_us_mean`, `select_us_max` and `wall_s`.
- Common random numbers: arrivals, link states, loss and blockage
  processes, restart times and per-frame decode draws are functions of
  `(seed, client, lattice frame, purpose)` only, so every policy pair of
  one seed sees the same environment.

### Scenario keys

| Key | Values | Default |
|---|---|---|
| `clients` | 1–128 | 16 |
| `profile` | `US_FCC_15_249`, `ID_920_923`, `MODEL_DUTY` | `US_FCC_15_249` |
| `model_duty_ppm` | 1–1000000, only with `MODEL_DUTY`, window 3600 s, both roles; label `model-only budget, not a regulation` | 10000 |
| `hours` | 1–720 | 24 |
| `warmup_fraction` | 0–0.5 | 0.2 |
| `traffic` | `periodic`, `poisson`, `bursty` (two-state MMPP: `burst_rate_factor`, `burst_on_s`, `burst_off_s`) | `periodic` |
| `period_mix` | `fixed:<s>`, `two_class:<fast_s>:<slow_s>:<fast_share>`, `log_uniform:<min_s>:<max_s>` | `fixed:300` |
| `deadline_factor` | deadline of Client i = factor × its period; or `deadline_mix` | 2.0 |
| `deadline_mix` | `classes:<f1>:<f2>:<share1>` (two deadline factors) | empty |
| `payload` | `fixed:<B>` or `uniform:<min>:<max>`, 1–ceiling | `fixed:32` |
| `payload_ceiling` | 1–64 | 32 |
| `rf` | `homogeneous:<margin_db>`, `sf_mix:<p7>:<p8>:<p9>:<p10>` | `sf_mix:0.4:0.3:0.2:0.1` |
| `link_dynamics` | `static`, `random_walk:<sigma_db_per_sqrt_h>` | `static` |
| `loss` | `independent`, `gilbert:<p_good_to_bad>:<p_bad_to_good>:<bad_extra_db>` per lattice frame | `independent` |
| `blockage` | `none`, `temporary:<rate_per_h>:<mean_s>:<depth_db>`, `prolonged:<start_h>:<duration_h>:<share_clients>:<depth_db>` | `none` |
| `control_loss` | extra loss probability of Beacon, Grant and bitmaps only, 0–0.9 | 0 |
| `clock_drift_ppm` | relative drift, 0–500; maps to a launch-miss probability through the production launch windows; document the mapping | 0 |
| `timing_jitter_us` | Gaussian sigma of software launch time, 0–100000 | 0 |
| `gateway_restarts` | `none` or `at:<h1>,<h2>,...` | `none` |
| `client_restarts` | `none` or `rate:<per_client_per_day>` | `none` |
| `trace` | 0, 1 | 0 |

The channel and its parameters are a model: logistic decode curve per
SF, Gaussian shadowing, the processes above. The decode thresholds and
curve width are scenario-independent constants documented in the engine
README with their provenance (the existing model values of
`tools/secure_rotation_model.cpp`); no value is tuned per scenario.

### Policies

SF policies: `FIXED_SF7`, `FIXED_SF8`, `FIXED_SF9`, `FIXED_SF10`
(every Client at that DATA SF), `FIXED_LINK` (each Client's lowest SF with
at least 3 dB modeled margin at start, then fixed), `LEGACY`,
`MARGIN_EWMA`, `MARGIN_KALMAN` (the production rules of
`src/app/adr_policy.*`, called, never copied).

Access policies: `ROTATION`, `FRESHNESS` and its ablations `FR_COST`,
`FR_NO_LEARN`, `FR_UNIFORM`, `FR_NO_REVISIT`, `FR_NO_GUARD` (production
`selectFreshness` with `FreshnessParams`), `MAX_AGE`, `EDF_DEADLINE`
(order by configured deadline minus time since last delivery; uses the
provisioned deadlines, which the Gateway can know), `MAX_NORM_AGE`
(fairness-aware: largest time since last delivery divided by the
configured period), all packed by production `packInOrder`; and `ALOHA`
(contention baseline, class `adapted`: each Client sends each new sample
once at a uniformly random time inside its next period at one network-wide
SF fixed by `aloha_sf`, default the largest SF any Client needs, with
the same encryption overhead, no Request, no Grant, no feedback, the
same per-role airtime accountant; the single-radio Gateway listens on
that SF only; two overlapping receptions at that SF are both lost unless
the stronger is at least `capture_db` = 6 dB above the weaker). Every
scheduled policy runs the same production calendar, retry masks, Request
SF boost and airtime admission.

### Output columns

`run.csv` columns, in this order: `evidence`, `engine_version`,
`scenario_hash`, `seed`, `sf_policy`, `access`, `clients`, `hours`,
`generated`, `offered_samples_per_h`, `offered_bytes_per_h`,
`delivered_distinct`, `app_delivery_ratio`, `data_tx`, `data_rx_ok`,
`pdr`, `goodput_bytes_per_h`, `first_attempt_success`,
`retx_per_delivery`, `retx_airtime_share`, `gap_p50_s`, `gap_p95_s`,
`gap_p99_s`, `gap_max_s`, `aoi_mean_s`, `aoi_norm_mean`,
`peak_aoi_mean_s`, `aoi_max_s`, `deadline_miss_ratio`,
`time_over_deadline`, `jain_delivery`, `jain_norm_aoi`,
`starved_clients`, `first_delivery_mean_s`, `first_delivery_max_s`,
`restart_recovery_mean_s`, `restart_recovery_max_s`,
`sf_changes_per_client_h`, `sf_settle_mean_s`, `gw_tx_s_per_h`,
`client_tx_s_per_h_mean`, `client_tx_s_per_h_max`,
`reserved_unused_s_per_h`, `frames_sent_per_h`, `frames_deferred_per_h`,
`energy_client_mj_per_h`, `select_us_mean`, `select_us_max`,
`state_bytes`, `wall_s`, `feasible`.

`clients.csv` columns: `seed`, `sf_policy`, `access`, `client`,
`period_s`, `deadline_s`, `final_sf`, `generated`, `delivered_distinct`,
`app_delivery_ratio`, `aoi_mean_s`, `aoi_norm_mean`, `peak_aoi_mean_s`,
`deadline_miss_ratio`, `gap_max_s`, `first_delivery_s`, `sf_changes`,
`tx_s_per_h`.

Definitions (engine README repeats them exactly):

- A sample is delivered when the Gateway accepts DATA that carries it;
  a repeat of an already delivered sample is not distinct. Clients keep
  the newest value (`LATEST_VALUE` with the ERR-109 commit rule), so a
  superseded sample is never delivered.
- `pdr` = accepted DATA frames / DATA transmissions.
  `first_attempt_success` = deliveries in round 0 / granted Requests
  (ALOHA: first transmissions received / first transmissions).
- `aoi` is the age of the freshest delivered sample at the Gateway,
  integrated after warm-up; `peak_aoi` is the age just before each
  delivery; `aoi_norm` divides by the Client's period.
- `deadline_miss_ratio` = generated samples (after warm-up) not
  delivered within their deadline / generated samples;
  `time_over_deadline` = share of time the AoI exceeds the deadline.
- `starved_clients` = Clients without a delivery in any window of
  10 × their period after warm-up.
- `reserved_unused_s_per_h` = admitted worst-case frame TX minus actual TX
  of both roles.
- `energy_client_mj_per_h` is empty unless the scenario sets
  `energy_tx_ma`, `energy_rx_ma`, `energy_v` and `energy_source` (a
  citation); the engine never holds default currents.
- `state_bytes` = static scheduler state per Gateway (for example
  `sizeof(PositionHistory) × 128`).
- `feasible` = 1 when production `scheduleFeasibility` accepts the
  network for its profile, registry size and payload ceiling, else 0:
  the firmware refuses such a network at start. Always 1 for `ALOHA`.
  Comparisons exclude scenarios whose scheduled rows have `feasible=0`.
  (Added by the supervisor after the first sweeps: the engine had
  simulated a 0.1 % budget that the firmware refuses.)
- Empty cell = not applicable; never 0 for "not applicable".

## Statistical protocol (Worker F implements)

- Replications are seeds. Seed streams are disjoint by purpose:
  calibration seeds 1–999, evaluation seeds 1000–1999, validation seeds
  2000–2999. Calibration results never appear in evaluation tables.
- Paired design: every policy of one scenario runs the same seeds.
- Precision-based replication: start with 10 evaluation seeds per
  scenario; add batches of 10 until the 95 % half-width of the paired
  difference of the primary metric against the scenario's reference
  policy is at most 5 % of the reference mean, or 60 seeds. The primary
  metric, the reference policy and the rule are fixed in the config
  before any evaluation run; the report states the seeds used.
- Report for every comparison: mean difference with a t interval,
  percentile bootstrap interval (fixed bootstrap seed), effect size
  (d_z and Hodges–Lehmann median of paired differences), Wilcoxon
  signed-rank p-value (exact for n ≤ 25), Holm–Bonferroni adjustment
  across the comparisons of one family, and the count of seeds favoring
  each side.
- Every scenario and every metric of a declared family is reported,
  favorable or not; a regression gets an entry in the analysis with its
  investigation.

## Determinism, resumability, manifests

- A run is identified by a hash of (engine source hash, scenario text,
  policies, seed). The runner skips a run whose output directory holds a
  complete `run.csv` with the same identity, so an interrupted sweep
  resumes.
- Each experiment writes `manifest.json`: framework version, git commit
  and dirty flag, compiler and version string, engine source hash,
  config file hash, scenario list, policy list, seed lists by purpose,
  start and end UTC times, run count, and the evidence label. No user
  names, host names or absolute paths.
- Raw outputs: `runs/<run_id>/run.csv`, `clients.csv`. Aggregates:
  `aggregate.csv` and `aggregate.json`. Statistics: `stats.csv`,
  `stats.json`. Figures: generated by a script from the aggregates only.

## Toolchain facts on this host

- Windows; use the Bash tool for POSIX commands.
- Host C++ compiler: MinGW `g++` 6.3.0 with `-std=c++17`. Its library
  lacks `std::optional`, `std::variant`, `std::string_view` and
  `std::filesystem`; do not use them.
- Project Python for tools and tests: `%USERPROFILE%\.platformio\penv\Scripts\python.exe`,
  standard library and PyYAML only. Framework code and its tests must run
  there. The system `python` has numpy, scipy and matplotlib; use it only
  in the figure script and in tests that skip without it.
- `pio test -e native` builds every production source with host fakes.
  Two runs in one build folder corrupt each other (ERR-099): use only
  your own worktree.

## Git rules for workers

- Work in the worktree Orca created for you. Create and use the branch
  named in your task from the commit you start on.
- Commit with a clear message ending with
  `Co-Authored-By: Codex <noreply@openai.com>`. Push only your branch
  (`git push -u origin <branch>`). No pull request, no merge, no rebase,
  no force push, no branch deletion.
- Before each commit, scan added lines; the count must be 0:
  `git diff --cached | grep '^+' | grep -icE 'midea|lenovo|internship|gedeelectro|jayendra|Users/|Users\\|2026 - '`
- Keep logs you cite under `logs/test/iteration-059-<lane>-*.log` with
  the command line on top and no absolute paths.
