# SPDX-License-Identifier: GPL-3.0-only
"""Test the experiment API with synthetic data and a temporary contract CLI."""

from collections import Counter
import contextlib
import csv
import hashlib
import io
from itertools import product
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

from tools.experiments import claims, config, plots, runner, stats


def plan():
    return {
        "name": "synthetic", "purpose": "evaluation", "evidence": "MODEL",
        "engine": {
            "path": "{out}/build/fake.py",
            "build_command": ["{python}", "-c",
                              "import shutil, sys; shutil.copyfile(sys.argv[1], sys.argv[2])",
                              "fake_engine.py", "{engine}"],
            "compiler_version_command": ["{python}", "--version"],
            "sources": ["fake_engine.py"],
        },
        "base_scenario": {"clients": 2, "hours": 1, "period_mix": "fixed:60"},
        "factors": {"clients": {"two": {}, "three": {"clients": 3}}},
        "policies": [["LEGACY", "ROTATION"], ["LEGACY", "FRESHNESS"]],
        "reference_policy": ["LEGACY", "ROTATION"], "primary_metric": "aoi_norm_mean",
        "metric_families": {"age": {"aoi_norm_mean": "lower"},
                            "delivery": {"app_delivery_ratio": "higher"},
                            "energy": {"energy_client_mj_per_h": "lower"}},
        "precision": {"start": 10, "batch": 10, "relative_half_width": 0.05, "max": 60},
        "seed_start": 1000, "bootstrap": {"resamples": 50, "seed": 59001},
    }


def write_test_json(path, data):
    path.write_text(json.dumps(data), encoding="utf-8")


class ConfigTest(unittest.TestCase):
    def validate(self, value):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "config.json"
            write_test_json(path, value)
            return config.load_config(path)

    def test_valid_config_and_factorial_deduplication(self):
        value = plan()
        value["factors"]["traffic"] = {"periodic": {}, "poisson": {"traffic": "poisson"}}
        value["factorial_blocks"] = {"clients_by_traffic": {"clients": ["two", "three"],
                                                          "traffic": ["periodic", "poisson"]}}
        loaded = self.validate(value)
        self.assertEqual(len(loaded.scenarios), 4)
        first = loaded.scenarios[0]
        self.assertIn("clients=2\n", first.text)
        self.assertEqual(set(first.sweeps), {"clients", "traffic", "clients_by_traffic"})
        self.assertEqual(loaded.reference_policy, config.Policy("LEGACY", "ROTATION"))

    def test_unknown_config_field(self):
        value = plan() | {"typo": True}
        with self.assertRaisesRegex(ValueError, "unknown field 'typo'"):
            self.validate(value)

    def test_invalid_scenario_key_and_value(self):
        value = plan()
        value["base_scenario"]["client"] = 16
        with self.assertRaisesRegex(ValueError, "unknown scenario key 'client'"):
            self.validate(value)
        del value["base_scenario"]["client"]
        value["factors"]["clients"]["three"]["clients"] = 129
        with self.assertRaisesRegex(ValueError, "clients/three: clients is out of range"):
            self.validate(value)

    def test_bursty_traffic_requires_its_three_inputs(self):
        value = plan()
        value["base_scenario"]["traffic"] = "bursty"
        with self.assertRaisesRegex(ValueError, "traffic bursty requires"):
            self.validate(value)
        value["base_scenario"].update({"burst_rate_factor": 5, "burst_on_s": 600, "burst_off_s": 3000})
        self.validate(value)
        value["base_scenario"]["traffic"] = "periodic"
        with self.assertRaisesRegex(ValueError, "require traffic bursty"):
            self.validate(value)

    def test_duty_budget_requires_model_profile(self):
        value = plan()
        value["base_scenario"]["model_duty_ppm"] = 1000
        with self.assertRaisesRegex(ValueError, "model_duty_ppm requires profile MODEL_DUTY"):
            self.validate(value)

    def test_entire_seed_range_must_fit_stream(self):
        for seed in (999, 1941):
            with self.subTest(seed=seed), self.assertRaisesRegex(ValueError, "outside the evaluation stream"):
                self.validate(plan() | {"seed_start": seed})
        self.assertEqual(self.validate(plan() | {"seed_start": 1940}).seed_start, 1940)

    def test_unknown_primary_metric(self):
        with self.assertRaisesRegex(ValueError, "primary_metric.*run.csv"):
            self.validate(plan() | {"primary_metric": "unknown_metric"})

    def test_missing_reference(self):
        value = plan()
        del value["reference_policy"]
        with self.assertRaisesRegex(ValueError, "missing 'reference_policy'"):
            self.validate(value)
        value["reference_policy"] = ["FIXED_LINK", "ROTATION"]
        with self.assertRaisesRegex(ValueError, "reference_policy is missing from policies"):
            self.validate(value)

    def test_adaptive_sf_requires_scheduled_access(self):
        for sf_policy in ("LEGACY", "MARGIN_EWMA", "MARGIN_KALMAN"):
            value = plan()
            value["policies"].append([sf_policy, "ALOHA"])
            with self.subTest(sf_policy=sf_policy), self.assertRaisesRegex(
                ValueError, "adaptive SF needs a scheduled access policy"
            ):
                self.validate(value)
        value = plan()
        value["policies"].append(["FIXED_LINK", "ALOHA"])
        self.assertIn(config.Policy("FIXED_LINK", "ALOHA"), self.validate(value).policies)


class StatisticsTest(unittest.TestCase):
    def test_two_sided_student_t_quantiles(self):
        critical = {1: 12.706, 2: 4.303, 5: 2.571, 9: 2.262, 19: 2.093, 30: 2.042, 120: 1.980}
        for df, value in critical.items():
            with self.subTest(df=df):
                self.assertAlmostEqual(stats.t_quantile(0.975, df), value, places=3)
        self.assertAlmostEqual(stats.t_quantile(0.025, 200), -1.971896, places=6)
        self.assertEqual(stats.t_quantile(0.5, 5), 0)

    def test_wilcoxon_matches_all_sign_assignments_with_ties_and_zeros(self):
        differences = [1, -1, 2, 3, 0]
        ranks = [1.5, 1.5, 3, 4]
        center = sum(ranks) / 2
        observed = abs(sum(ranks) - 1.5 - center)
        possible = [sum(rank * bit for rank, bit in zip(ranks, bits)) for bits in product((0, 1), repeat=4)]
        expected = sum(abs(value - center) >= observed for value in possible) / len(possible)
        self.assertEqual(stats.wilcoxon_signed_rank(differences), (expected, "exact"))
        self.assertEqual(stats.wilcoxon_signed_rank([0, 0]), (1, "all_zero"))
        self.assertEqual(stats.wilcoxon_signed_rank([]), (None, None))

    def test_holm_bonferroni(self):
        self.assertEqual(stats.holm_bonferroni([0.04, 0.01, None, 0.03, 0.001]),
                         [0.06, 0.03, None, 0.06, 0.004])

    def test_hodges_lehmann_and_paired_effect(self):
        # Walsh averages of 1, 2, 10 are 1, 1.5, 2, 5.5, 6 and 10.
        self.assertEqual(stats.hodges_lehmann([1, 2, 10]), 3.75)
        row = stats.paired_summary([2, 5, 3, 4], [4, 4, 3, 5], "lower", 100, 123)
        self.assertEqual(row["mean_difference"], -0.5)
        self.assertAlmostEqual(row["d_z"], -0.5 / (5 / 3) ** 0.5)
        self.assertEqual((row["favor_policy"], row["favor_reference"], row["ties"]), (2, 1, 1))
        self.assertIsNone(stats.paired_summary([1, 1], [1, 1], "lower", 10, 123)["d_z"])

    def test_bootstrap_is_reproducible_from_fixed_seed(self):
        data = [-3, -1, 0, 1, 2]
        first = stats.bootstrap_interval(data, 200, 547)
        stats._bootstrap_indices.cache_clear()
        self.assertEqual(stats.bootstrap_interval(data, 200, 547), first)
        self.assertLess(first[0], 0)
        self.assertGreater(first[1], 0)
        self.assertEqual(stats.bootstrap_interval([2, 2, 2], 20, 547), (2, 2))

    def test_optional_scipy_crosscheck(self):
        try:
            from scipy import stats as scipy_stats
        except ImportError:
            self.skipTest("SciPy is unavailable in this interpreter")
        for df in range(1, 201):
            for probability in (0.005, 0.025, 0.75, 0.975, 0.995):
                with self.subTest(df=df, probability=probability):
                    self.assertAlmostEqual(stats.t_quantile(probability, df),
                                           scipy_stats.t.ppf(probability, df), places=8)
        exact = [1, -2, 3, 4, -5]
        self.assertAlmostEqual(stats.wilcoxon_signed_rank(exact)[0],
                               scipy_stats.wilcoxon(exact, method="exact").pvalue)
        tied = [1, 1, -2, 2, 3, -3, 4] * 6
        actual, method = stats.wilcoxon_signed_rank(tied)
        self.assertEqual(method, "normal")
        self.assertAlmostEqual(actual, scipy_stats.wilcoxon(tied, correction=True, method="approx").pvalue)


FAKE_ENGINE = """\
import argparse
import csv
from hashlib import sha256
from pathlib import Path
import sys

RUN = __RUN__
CLIENT = __CLIENT__
if sys.argv[1:] == ["--list"]:
    print("sf:LEGACY,production\\naccess:ROTATION,production\\naccess:FRESHNESS,production")
    raise SystemExit
if sys.argv[1:] == ["--header"]:
    print(",".join(RUN))
    raise SystemExit
p = argparse.ArgumentParser()
p.add_argument("--scenario", type=Path, required=True)
p.add_argument("--sf-policy", required=True)
p.add_argument("--access", required=True)
p.add_argument("--seed", type=int, required=True)
p.add_argument("--out", type=Path, required=True)
a = p.parse_args()
scenario = a.scenario.read_bytes()
settings = dict(line.split("=", 1) for line in scenario.decode().splitlines())
count = int(settings["clients"])
with open("counter.log", "ab", buffering=0) as stream:
    stream.write(f"{count},{a.access},{a.seed}\\n".encode())
delta = 0
if a.access == "FRESHNESS":
    if count == 2:
        delta = -1
    elif a.seed < 1010:
        delta = 2 if a.seed % 2 == 0 else -2
tags = {"seed": a.seed, "sf_policy": a.sf_policy, "access": a.access}
run = dict.fromkeys(RUN, "") | tags | {
    "evidence": "MODEL", "engine_version": "synthetic-1", "scenario_hash": sha256(scenario).hexdigest(),
    "clients": count, "hours": settings["hours"], "aoi_norm_mean": 20 + delta, "app_delivery_ratio": 0.6,
}
with (a.out / "run.csv").open("w", encoding="utf-8", newline="") as stream:
    writer = csv.DictWriter(stream, RUN, lineterminator="\\n")
    writer.writeheader()
    writer.writerow(run)
with (a.out / "clients.csv").open("w", encoding="utf-8", newline="") as stream:
    writer = csv.DictWriter(stream, CLIENT, lineterminator="\\n")
    writer.writeheader()
    for client in range(count):
        writer.writerow(dict.fromkeys(CLIENT, "") | tags | {
            "client": client + 1, "period_s": 60, "app_delivery_ratio": 0.6,
            "aoi_norm_mean": run["aoi_norm_mean"] + client,
        })
if settings["trace"] == "1":
    (a.out / "frames.csv").write_text("frame\\n1\\n", encoding="utf-8")
"""


class RunnerTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory(prefix="framework_test_user_")
        self.addCleanup(folder.cleanup)
        self.directory = Path(folder.name)
        self.root = self.directory / "checkout"
        self.root.mkdir()
        self.config_path = self.root / "config.json"
        self.output = self.directory / "output"
        self.counter = self.root / "counter.log"
        script = FAKE_ENGINE.replace("__RUN__", repr(config.RUN_COLUMNS)).replace("__CLIENT__", repr(config.CLIENT_COLUMNS))
        (self.root / "fake_engine.py").write_text(script, encoding="utf-8")
        write_test_json(self.config_path, plan())

    def run_fixture(self, jobs=1):
        with contextlib.redirect_stdout(io.StringIO()):
            return runner.run_experiment(self.config_path, self.output, jobs, root=self.root)

    def test_dry_run_does_not_invoke_or_write(self):
        buffer = io.StringIO()
        with contextlib.redirect_stdout(buffer):
            runner.run_experiment(self.config_path, self.output, 3, dry_run=True, root=self.root)
        self.assertIn("initial_seeds=10 = 40 runs, maximum=240 runs", buffer.getvalue())
        self.assertFalse(self.output.exists())
        self.assertFalse(self.counter.exists())

    def test_precision_stops_at_ten_and_twenty_and_reports_missing_values(self):
        manifest = self.run_fixture(jobs=4)
        self.assertEqual(manifest["run_count"], 60)
        self.assertEqual([entry["stop"] for entry in manifest["scenarios"]], ["target", "target"])
        self.assertEqual([len(entry["seeds"]) for entry in manifest["scenarios"]], [10, 20])
        self.assertEqual(manifest["seeds_by_purpose"],
                         {"calibration": [], "evaluation": list(range(1000, 1020)), "validation": []})
        results = json.loads((self.output / "stats.json").read_bytes())
        self.assertEqual(len(results), 6)
        by_metric = {(row["scenario_id"], row["metric"]): row for row in results}
        first, second = [entry["id"] for entry in manifest["scenarios"]]
        self.assertEqual(by_metric[first, "aoi_norm_mean"]["mean_difference"], -1)
        self.assertEqual(by_metric[second, "aoi_norm_mean"]["n"], 20)
        self.assertIsNone(by_metric[second, "energy_client_mj_per_h"]["holm_p"])
        aggregates = json.loads((self.output / "aggregate.json").read_bytes())
        self.assertEqual(aggregates[0]["client_ecdf"], [[20, 10], [21, 10]])

    def test_changed_plan_cannot_reuse_an_output_directory(self):
        self.assertEqual(self.run_fixture()["run_count"], 60)
        value = plan()
        value["primary_metric"] = "app_delivery_ratio"
        write_test_json(self.config_path, value)
        with self.assertRaisesRegex(ValueError, "changed plan needs a new --out"):
            self.run_fixture()

    def test_compiler_identity_ignores_how_its_path_is_spelled(self):
        version = [sys.executable, "-c", "print('g++ 6.3.0')"]
        name, line = runner._compiler_info(version, self.root)
        self.assertEqual(line, "g++ 6.3.0")
        self.assertFalse(name.lower().endswith(".exe"))

    def test_resume_reexecutes_only_deleted_runs_and_keeps_summaries(self):
        value = plan()
        value["base_scenario"]["trace"] = 1
        value["factors"] = {}
        write_test_json(self.config_path, value)
        self.assertEqual(self.run_fixture()["run_count"], 20)
        originals = {name: (self.output / name).read_bytes()
                     for name in ("aggregate.csv", "aggregate.json", "stats.csv", "stats.json")}
        runs = sorted((self.output / "runs").iterdir())
        deleted = Counter()
        for path in runs[::2]:
            with (path / "run.csv").open(encoding="utf-8", newline="") as source:
                row = next(csv.DictReader(source))
            self.assertTrue((path / "frames.csv").is_file())
            deleted[f"2,{row['access']},{row['seed']}"] += 1
            self.assertTrue(path.resolve().is_relative_to(self.output.resolve()))
            shutil.rmtree(path)
        calls = self.counter.read_text().splitlines()
        self.assertEqual(len(calls), 20)
        self.assertEqual(self.run_fixture()["run_count"], 20)
        self.assertEqual(Counter(self.counter.read_text().splitlines()[len(calls):]), deleted)
        self.assertEqual({name: (self.output / name).read_bytes() for name in originals}, originals)

        damaged = runs[0] / "clients.csv"
        with damaged.open("a", encoding="utf-8") as stream:
            stream.write("incomplete\n")
        self.assertEqual(self.run_fixture()["run_count"], 20)
        self.assertEqual(len(self.counter.read_text().splitlines()), 31)
        self.assertEqual(len(list((self.output / "incomplete_runs").iterdir())), 1)
        self.assertEqual({name: (self.output / name).read_bytes() for name in originals}, originals)

    def test_manifest_provenance_and_no_machine_identity(self):
        value = plan() | {"factors": {}}
        write_test_json(self.config_path, value)
        subprocess.run(["git", "init", "-q"], cwd=self.root, check=True, capture_output=True)
        (self.root / ".gitignore").write_text("counter.log\n", encoding="utf-8")
        subprocess.run(["git", "add", ".gitignore", "config.json", "fake_engine.py"], cwd=self.root,
                       check=True, capture_output=True)
        subprocess.run(["git", "-c", "user.name=Fixture Observer", "-c", "user.email=fixture@example.invalid",
                        "-c", "commit.gpgsign=false", "commit", "-qm", "Fixture"],
                       cwd=self.root, check=True, capture_output=True)
        scratch = self.root / "scratch"
        scratch.mkdir()
        (scratch / "one.txt").write_text("Untracked configuration", encoding="utf-8")
        (scratch / "two.txt").write_text("Untracked results", encoding="utf-8")
        manifest = self.run_fixture()
        self.assertEqual(manifest["status"], "complete")
        self.assertFalse(manifest["git_dirty"])
        self.assertEqual(manifest["git_untracked_count"], 2)
        self.assertRegex(manifest["git_commit"], r"[0-9a-f]{40,64}")
        self.assertEqual(manifest["config_hash"], hashlib.sha256(self.config_path.read_bytes()).hexdigest())
        for key in ("framework_version", "compiler", "compiler_version", "engine_source_hash",
                    "policies", "scenarios", "start_utc", "end_utc", "evidence"):
            self.assertTrue(manifest[key], key)
        written = (self.output / "manifest.json").read_text()
        for value in ("framework_test_user_", "Fixture Observer", "fixture@example.invalid", str(Path.home()),
                      str(self.output), str(self.root)):
            self.assertNotIn(value, written)
        for name in ("scratch", "one.txt", "two.txt"):
            self.assertNotIn(name, written)

        with self.config_path.open("a", encoding="utf-8") as stream:
            stream.write("\n")
        self.output = self.directory / "output-dirty"  # A changed plan file needs its own --out.
        dirty_manifest = self.run_fixture()
        self.assertTrue(dirty_manifest["git_dirty"])
        self.assertEqual(dirty_manifest["git_untracked_count"], 2)

    def test_optional_plots_from_summaries_only(self):
        try:
            import matplotlib
            matplotlib.use("Agg")
            from matplotlib import pyplot as plt
        except ImportError:
            self.skipTest("matplotlib is unavailable in this interpreter")
        self.run_fixture(jobs=4)
        aggregates = self.directory / "tables"
        aggregates.mkdir()
        for name in ("aggregate.csv", "stats.csv"):
            shutil.copyfile(self.output / name, aggregates / name)
        output = self.directory / "figures"
        plots.plot(aggregates, output, plt)
        files = {file.name: file.read_bytes() for file in output.glob("*.svg")}
        self.assertEqual(len(files), 6)
        self.assertIn("regret.svg", files)
        self.assertIn("sweep-clients.svg", files)
        for contents in files.values():
            self.assertIn(b"MODEL", contents)
        plots.plot(aggregates, output, plt)
        self.assertEqual({file.name: file.read_bytes() for file in output.glob("*.svg")}, files)


class ClaimsTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.source = self.root / "claims.json"
        self.output = self.root / "CLAIMS.md"
        (self.root / "result.csv").write_text("evidence\nMODEL\n", encoding="utf-8")
        self.claim = {"id": "test-claim", "text": "A model outcome.", "scope": "Synthetic data.",
                      "evidence": "MODEL", "physical": False, "status": "SUPPORTED",
                      "artifacts": [{"path": "result.csv", "evidence": "MODEL"}]}

    def generate(self, claim):
        write_test_json(self.source, {"claims": [claim]})
        claims.generate(self.source, self.output, root=self.root)

    def test_rejects_missing_artifact(self):
        with self.assertRaisesRegex(ValueError, "missing artifact missing.csv"):
            self.generate(self.claim | {"artifacts": [{"path": "missing.csv", "evidence": "MODEL"}]})

    def test_rejects_supported_physical_claim_with_model_evidence(self):
        for evidence in ("MODEL", "BENCH"):
            with self.subTest(evidence=evidence), self.assertRaisesRegex(ValueError, "SUPPORTED physical claim"):
                self.generate(self.claim | {"physical": True, "evidence": evidence})

    def test_renders_stable_matrix(self):
        self.generate(self.claim)
        original = self.output.read_bytes()
        self.generate(self.claim)
        self.assertEqual(self.output.read_bytes(), original)
        self.assertIn(b"| MODEL | SUPPORTED | [result.csv](result.csv) |", original)


if __name__ == "__main__":
    unittest.main()
