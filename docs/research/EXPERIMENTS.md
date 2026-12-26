# Experiment framework

The framework runs matched frame-level simulations of the Adaptive-LoRa
Gateway and Clients. One plan fixes the workloads, policy pairs, primary
metric and seed stream before the engine runs.
[Research question](README.md) · [Results](RESULTS.md) · [Claims](CLAIMS.md) · [Engine reference](../../tools/experiments/engine/README.md)

## Run and resume

Run from the repository root with the project Python and a C++17 host
compiler. The build uses `g++`. Set `CXX` to select another compiler.

```sh
# 1. Preview scenarios, policy pairs, seeds and run counts.
python -m tools.experiments.runner tools/experiments/configs/eval_scheduling.json --out .pio/experiments/eval_scheduling --dry-run
# 2. Calibration smoke, then the evaluation plans, each in its own directory.
python -m tools.experiments.runner tools/experiments/configs/calibration_smoke.json --out .pio/experiments/calibration_smoke
python -m tools.experiments.runner tools/experiments/configs/eval_scheduling.json --out .pio/experiments/eval_scheduling --jobs 4
python -m tools.experiments.runner tools/experiments/configs/eval_sf_policy.json --out .pio/experiments/eval_sf_policy --jobs 4
python -m tools.experiments.runner tools/experiments/configs/eval_robustness.json --out .pio/experiments/eval_robustness --jobs 4
# 3. Held-out validation, only after the design is fixed.
python -m tools.experiments.runner tools/experiments/configs/validation.json --out .pio/experiments/validation --jobs 4
# 4. Summary, figures (needs matplotlib) and the claim check.
python -m tools.experiments.summarize .pio/experiments
python -m tools.experiments.plots .pio/experiments/eval_scheduling --out .pio/experiments/eval_scheduling/figures
python -m tools.experiments.claims --check
```

Repeat a command with the same plan and output directory to resume an
interrupted run. Use one runner for each output directory. The runner
checks finished runs by their hashes, repeats missing or damaged ones and
moves replaced outputs to `incomplete_runs/`.

Keep the manifest, expanded scenario files and raw outputs to reproduce
an analysis. Use the recorded Git commit, config hash, engine source
hash, compiler and version. Preserve the original source bytes. An
engine or scenario change produces different run IDs. Use a fresh
output directory for a different compiler or build recipe.

## Plan fields

Plans are strict JSON objects in [configs](../../tools/experiments/configs).

| Field | Shape and meaning |
|---|---|
| `name`, `purpose`, `evidence` | Experiment name, seed stream (`calibration`, `evaluation` or `validation`) and engine evidence label (`MODEL`). |
| `engine` | `path`, `build_command`, `compiler_version_command` and `sources`. Commands are arrays of arguments run from the repository root. Sources are repository-relative files or directories of C and C++ source and headers. |
| `base_scenario` | Object with the scenario keys of the engine reference. The runner expands the documented defaults into scenario text. It emits the applicable deadline form and emits a model duty budget only for `MODEL_DUTY`. |
| `factors` | Map from factor name to ordered level names and their scenario overrides. Each level changes the base independently. An empty override names the base level. A null override removes an explicit base key and restores its default where one applies. |
| `factorial_blocks` | Optional map from block name to at least two factor names and selected level lists. The runner crosses only those levels. Overlapping levels may set the same value for a key. |
| `policies`, `reference_policy` | List of distinct `[SF policy, access policy]` pairs and one reference pair from that list. Adaptive SF requires scheduled access. |
| `match_reference_by` | Optional `sf_policy` or `access`. Holds the named policy component fixed and uses the other component from the reference pair. |
| `additional_comparisons` | Optional list of directed `{"policy": [SF, access], "reference": [SF, access]}` contrasts. |
| `primary_metric`, `metric_families` | One numeric `run.csv` outcome and a map from family name to outcomes with `lower` or `higher` as the favorable direction. Put each outcome in a single family and include the primary metric. |
| `seed_start`, `precision` | First seed and replication parameters `start`, `batch`, `relative_half_width` and `max`. All possible replications must fit the purpose's stream. |
| `bootstrap` | Number of `resamples` and the resampling `seed`. This seed controls only the statistics. |

The engine command substitutes `{out}`, `{exe}`, `{python}`,
`{config_dir}`, `{cxx}` and `{engine}`. `{exe}` is `.exe` on Windows
and empty elsewhere. A relative engine path is resolved at the
repository root. Source directories are hashed recursively together
with their relative filenames.

Factor levels may change several keys together to define one treatment.
For example, a `MODEL_DUTY` level sets both the profile and its budget
in ppm. Identical scenario text runs once and retains all its sweep
memberships.

The scheduling plan crosses ten scheduled access policies with
`FIXED_LINK`, `LEGACY` and `MARGIN_KALMAN`. It adds one ALOHA contention
baseline at `FIXED_LINK` for 31 pairs total. Comparing access policies
within these three SF groups preserves matched conditions and limits
the run count. The configured reference is `LEGACY/ROTATION`. Matched
comparisons use `ROTATION` in the same SF group. The scheduling plan
changes offered load through the reporting periods and includes a
population by profile block.

The SF plan compares all eight SF policies under `ROTATION` and
`FRESHNESS`. The launch and restart plan includes a drift by jitter
block. Validation repeats a subset of evaluation conditions on a new
stream.

## Seed streams and statistics

Calibration uses seeds 1–999, evaluation uses 1000–1999 and validation
uses 2000–2999. The calibration smoke plan runs ten seeds for one
scenario. Evaluation tables include evaluation seeds alone. Each
scenario uses common random numbers across its policies at every seed.
The engine keys sources, links and decode draws to the seed, Client,
lattice frame and the draw's purpose.

Evaluation and the supplied validation start at 10 seeds and add
batches of 10. At each batch boundary, compute a two-sided 95% Student
t interval for each policy's paired primary-metric difference from
the configured reference. Stop the scenario when every half-width
is at most 5% of the absolute reference mean, or at 60 seeds. A
zero reference mean sets a zero half-width target. An unavailable
primary pair prevents an early stop. The manifest records the seeds
and the stop reason for each scenario.

The report always includes every configured outcome and policy contrast.
The difference is candidate minus reference. The t quantile comes from
numerical inversion of the Student distribution. The two-sided
percentile bootstrap resamples whole seed pairs with the fixed bootstrap
seed. Cohen's `d_z` divides the mean difference by the sample standard
deviation of the differences. The paired Hodges–Lehmann estimate is the
median of their Walsh averages. An undefined effect size is empty.

The two-sided Wilcoxon signed-rank test drops zeros and uses midranks
for ties. It enumerates the signed-rank distribution through a
subset-sum recurrence for up to 25 nonzero differences and uses a
normal approximation with tie and continuity corrections above 25.
An all-zero sample has p = 1. Holm–Bonferroni adjusts the available
p-values across all metrics, scenarios and contrasts in one declared
family within a single experiment. Sign counts use the configured
favorable direction. Each comparison reports the available seed pairs.
The intervals and p-values are nominal summaries after precision-based
stopping. Treat held-out validation as a separate result.

The statistics table flags a regression when the paired t interval
lies wholly in the unfavorable direction. Examine the corresponding
scenario, per-Client distributions, delivered samples and airtime to
investigate it. Record the evidence and the cause when established.

## Artifacts

| Output | Contents |
|---|---|
| `manifest.json` | Provenance, evidence, policy classes from `--list`, per-scenario seed lists and stop reasons, invocation times and run count. |
| `scenarios/<scenario_id>.txt` | Canonical scenario text in key order. |
| `runs/<run_id>/` | `run.csv`, `clients.csv` and `frames.csv` when tracing is enabled. The SHA-256 run ID covers the engine source hash, scenario text, two policy names and seed. The runner checks the identity marker and CSV hashes on resume. |
| `aggregate.csv`, `aggregate.json` | Per-scenario and per-policy means and t intervals over seeds. The two Client outcomes include exact frequency distributions from `clients.csv` for their ECDFs. |
| `stats.csv`, `stats.json` | Paired statistics and the seed IDs used for each family and comparison. |
| `sweep-*.svg`, `ecdf-*.svg`, `regret.svg` | Primary-metric contrasts with 95% paired intervals, pooled Client-seed ECDFs, and median and maximum percentage regret against the best observed policy in each comparable scenario. |

The manifest's `git_dirty` flag covers tracked changes.
`git_untracked_count` counts individual non-ignored untracked files
at the start of the invocation.

CSV empty cells and JSON nulls mark unavailable values. An ECDF pools
available Client-seed observations and includes no uncertainty band.
Regret uses the absolute best mean as its denominator. A tie at zero
has zero regret. Other comparisons to a zero best mean have undefined
percentage regret. The table gives the number of scenarios contributing
to each row.

The engine may report different selector and elapsed times on repeat
runs. The other engine outputs are deterministic.
The manifest carries invocation timestamps, so compare the scenario
files and results separately when checking reproducibility.

### Replay recorded evidence

The archived run rows of iteration 066 give the results summary again
without running the engine. The unpacker refuses a manifest whose config
hash differs from the preregistered plan.

```sh
python -m tools.experiments.replay unpack logs/test/iteration-066-experiments .pio/replay066
python -m tools.experiments.summarize .pio/replay066
```

The output equals `logs/test/iteration-066-results-summary.txt`
(`test_experiment_replay.py`).

## Baseline classes

`production` calls the project's existing policy implementation.
`faithful` follows a published rule with its operative assumptions.
`adapted` changes those assumptions for this test bed, as the
single-radio ALOHA baseline does. `inspired` borrows a rule or priority
from prior work. Each engine policy lists its class. Compare values
from matched scenarios in this framework. Published values supply
design context because their radio, workloads, security overhead or
measurement definitions can differ.
[Closest work](README.md#closest-work)

## Evidence classes

| Label | Scope |
|---|---|
| `ANALYTICAL` | Computation from the production equations. |
| `MODEL` | Frame-level simulation that links production code and models the channel and workload. |
| `HOST_SM` | Production Gateway and Client state machines on the host over a fake radio. |
| `HIL` | Hardware in the loop. NOT MEASURED. |
| `BENCH` | Physical bench measurements. NOT MEASURED. |
| `FIELD` | Field measurements. NOT MEASURED. |

Raw Client rows inherit the `MODEL` label from their paired run.
Each aggregate and statistics row carries its own label. On-air timing,
range, energy and the B13 comparison require physical measurements.
[Claim matrix](CLAIMS.md)

## Engine interface

`tools/experiments/engine/` builds `lora_experiment`. The
[engine reference](../../tools/experiments/engine/README.md) gives the
command line, every scenario key and the definition of each metric. A test
compares the names below with the program.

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

Definitions (engine README): [outputs and metrics](../../tools/experiments/engine/README.md#outputs-and-metrics).
An empty cell means not applicable.
