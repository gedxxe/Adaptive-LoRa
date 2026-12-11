# SPDX-License-Identifier: GPL-3.0-only
"""Archive finished sweeps as compressed evidence, or unpack recorded evidence for replay.

    python -m tools.experiments.replay unpack logs/test/iteration-059-experiments .pio/replay059
    python -m tools.experiments.summarize .pio/replay059

Unpacking checks each manifest against the preregistered plan before it
writes the scenarios and CSVs (docs/research/EXPERIMENTS.md).
"""

import argparse
import gzip
import json
from pathlib import Path
import shutil

from .config import load_config
from .summarize import PLANS

ROOT = Path(__file__).resolve().parents[2]

PLANS = ("calibration_smoke", *PLANS)


def gzip_file(source, target):
    with source.open("rb") as raw, target.open("wb") as compressed:
        with gzip.GzipFile(filename="", mode="wb", fileobj=compressed, mtime=0) as stream:
            shutil.copyfileobj(raw, stream)


def archive_runs(source, target, expected):
    count = 0
    header = None
    with target.open("wb") as compressed:
        with gzip.GzipFile(filename="", mode="wb", fileobj=compressed, mtime=0) as stream:
            for path in sorted((source / "runs").glob("*/run.csv")):
                with path.open("rb") as raw:
                    file_header, line, *extra = raw.readlines()
                if header is None:
                    header = file_header
                    stream.write(header)
                if file_header != header or extra:
                    raise ValueError(f"unexpected run schema or row count in {path.name}")
                stream.write(line)
                count += 1
    if count != expected:
        raise ValueError(f"{source.name}: expected {expected} run rows, got {count}")


def archive(root, output):
    output.mkdir(parents=True)
    for plan in PLANS:
        source = root / plan
        manifest_path = source / "manifest.json"
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        if manifest["status"] != "complete":
            raise ValueError(f"{plan}: incomplete")
        shutil.copyfile(manifest_path, output / f"{plan}-manifest.json")
        for name in ("aggregate", "stats"):
            gzip_file(source / f"{name}.csv", output / f"{plan}-{name}.csv.gz")
        archive_runs(source, output / f"{plan}-runs.csv.gz", manifest["run_count"])
        print(f"{plan}: {manifest['run_count']} run rows, aggregate, stats and manifest")


def unpack(root, output):
    """Reconstruct runner inputs for offline summaries and plots."""
    output.mkdir(parents=True)
    for plan in PLANS:
        destination = output / plan
        destination.mkdir()
        manifest_path = root / f"{plan}-manifest.json"
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        config = load_config(ROOT / "tools" / "experiments" / "configs" / f"{plan}.json")
        if manifest["config_hash"] != config.file_hash or manifest["status"] != "complete":
            raise ValueError(f"{plan}: config hash differs or sweep is incomplete")
        scenarios = {scenario.id: scenario.text for scenario in config.scenarios}
        if scenarios.keys() != {entry["id"] for entry in manifest["scenarios"]}:
            raise ValueError(f"{plan}: expanded scenarios differ")
        (destination / "scenarios").mkdir()
        for scenario_id, scenario_text in scenarios.items():
            (destination / f"scenarios/{scenario_id}.txt").write_bytes(scenario_text.encode("utf-8"))
        shutil.copyfile(manifest_path, destination / "manifest.json")
        (destination / "runs" / "replay").mkdir(parents=True)
        for name, target in (("aggregate", "aggregate.csv"), ("stats", "stats.csv"),
                             ("runs", "runs/replay/run.csv")):
            with gzip.open(root / f"{plan}-{name}.csv.gz", "rb") as compressed:
                with (destination / target).open("wb") as raw:
                    shutil.copyfileobj(compressed, raw)
        print(f"{plan}: {manifest['run_count']} archived run rows available for replay")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("archive", "unpack"))
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    {"archive": archive, "unpack": unpack}[args.action](args.source, args.out)
