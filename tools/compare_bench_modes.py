# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Compare P1 capture directories in paired blocks using their application ledgers."""
import argparse
from collections import defaultdict
from decimal import Decimal, DecimalException
import json
import math
from pathlib import Path
import statistics

try:
    from .bench_acceptance import (age_area, capture_wire, load_capture, parse_logs, read_csv, receipt_times,
                                   requested_configuration, require, select_events, stream_names, tx_events)
    from .experiments.stats import mean_interval
except ImportError:
    from bench_acceptance import (age_area, capture_wire, load_capture, parse_logs, read_csv, receipt_times,
                                  requested_configuration, require, select_events, stream_names, tx_events)
    from experiments.stats import mean_interval

MODES = ("adaptive", "rotation", "static_tdma")
LEDGER_COLUMNS = ("line", "event", "node_id", "time_s", "sample_id")
NS_PER_SECOND = 1_000_000_000


def measure_ledger(rows, periods, start, stop):
    """Measure normalized age over powered time and delivery of the observation cohort."""
    samples, arrivals, intervals, powered = {}, {}, defaultdict(list), {}
    last = Decimal(0)
    for index, row in enumerate(rows, 1):
        when = Decimal(row["time_s"])
        require(int(row["line"]) == index and when.is_finite() and when >= last, "missing or unordered P1 ledger line")
        last = when
        event = row["event"]
        if event == "end":
            require(index == len(rows) and when >= stop and not row["node_id"] and not row["sample_id"],
                    "P1 ledger ended early or has rows after its end")
            break
        node = int(row["node_id"])
        sample = row["sample_id"]
        require(node in periods, "unexpected Client in P1 ledger")
        if event == "power_on":
            require(not sample and node not in powered, "duplicate or invalid power-on in P1 ledger")
            powered[node] = when
        elif event == "power_off":
            require(not sample and node in powered, "missing or invalid power-on in P1 ledger")
            intervals[node].append((powered.pop(node), when))
        elif event == "generated":
            require(bool(sample) and node in powered and (node, sample) not in samples,
                    "duplicate generation or missing power state in P1 ledger")
            samples[node, sample] = when
        elif event == "received":
            require((node, sample) in samples, "P1 arrival without its generation")
            arrivals.setdefault((node, sample), when)
        else:
            raise ValueError("unknown P1 ledger event")
    else:
        raise ValueError("P1 ledger has no end marker")

    for node, begin in powered.items():
        intervals[node].append((begin, last))
    received = defaultdict(list)
    generated_counts, arrived_counts = defaultdict(int), defaultdict(int)
    for key, generated in samples.items():
        node, _ = key
        rx = arrivals.get(key)
        if rx is not None:
            received[node].append((rx, generated))
        if start <= generated < stop:
            generated_counts[node] += 1
            arrived_counts[node] += int(rx is not None and rx < stop)
    ages = {}
    for node, period in periods.items():
        area = powered_time = 0
        events = sorted(received[node])
        for on, off in intervals[node]:
            low, high = max(start, on), min(stop, off)
            if low >= high:
                continue
            freshest = max((g for rx, g in events if on <= rx <= low), default=on)
            freshest = max(on, freshest)
            updates = [(rx, g) for rx, g in events if low < rx < high]
            area += age_area(low, high, freshest, updates, period)[0]
            powered_time += high - low
        require(powered_time > 0 and generated_counts[node] > 0, "P1 Client lacks powered time or generated samples")
        ages[node] = float(area / (powered_time * period))
    return ages, dict(generated_counts), {node: arrived_counts[node] for node in periods}


def capture_airtime(directory, record, streams, lines, logs, start, stop):
    """Sum nominal ToA by role, using host receipt times to select the launches."""
    wire = capture_wire(lines["gateway"], [lines[name] for name in streams if name != "gateway"])
    require(wire == 11, "P1 comparison requires wire v11")
    starts = tx_events(logs, wire)
    zero = record["started_monotonic_ns"]
    interval_start, interval_end = zero + start * NS_PER_SECOND, zero + stop * NS_PER_SECOND
    require(record["measurement_stop_monotonic_ns"] >= interval_end, "capture does not cover P1 window")
    totals = {"gateway": 0, "clients": 0}
    for name, events in logs.items():
        stamps = receipt_times(directory, record, name, streams[name])
        require(len(stamps) == len(events), "P1 receipt journal does not align with log")
        times = [stamp for row, stamp in zip(events, stamps)
                 if (row.get("event"), row.get("result")) in {
                     ("V11_BEACON_TX", "sent"), ("V11_DATA_TX", "started"), ("V11_BEACON_TX", "started")}]
        require(len(times) == len(starts[name]), "P1 TX events do not align with receipt journal")
        for row, stamp in zip(starts[name], times):
            air = int(row["toa_us"])
            require(air > 0, "invalid P1 airtime")
            if name == "gateway" and row["result"] == "sent":
                stamp -= air * 1000
            if interval_start <= stamp < interval_end:
                totals["gateway" if name == "gateway" else "clients"] += air
    return totals


def measure_capture(directory, mode, periods, start, stop, queue):
    record = json.loads((directory / "capture.json").read_text(encoding="utf-8-sig"))
    meta = record["operator_metadata"]
    nodes, _ = requested_configuration(meta)
    require(nodes == sorted(periods) and meta["scheduler"] == mode and meta["case"] == "mixed"
            and meta["p1_queue_records"] == queue, "capture differs from P1 block settings")
    names = stream_names(nodes)
    streams = load_capture(directory, record, names)
    lines, logs, cut, damaged = parse_logs(streams)
    require(not cut and not damaged, "cut or damaged lines in P1 capture")
    for name, events in logs.items():
        statuses = select_events(events, "STATUS")
        require(len(statuses) >= 2 and all(row["log_dropped"] == "0" for row in statuses),
                "P1 capture lacks complete logger status")
        require(not any(row.get("event") in {"V11_BEACON_TX", "V11_DATA_TX"}
                        and row.get("result") in {"tx_error", "completion_missing_or_late"} for row in events),
                "TX error or missing completion obscures P1 airtime")
        if mode == "static_tdma":
            schedule = select_events(events, "SCHEDULE_CONFIG")
            require(schedule and all(row.get("queue_records") == str(queue) for row in schedule),
                    "static TDMA plan queue differs from P1 block settings")
    schedule = select_events(logs["gateway"], "SCHEDULE_CONFIG")
    require(schedule and all(row.get("scheduler") == mode for row in schedule), "wrong P1 Gateway mode")
    ages, generated, arrived = measure_ledger(read_csv(directory / "p1.csv", LEDGER_COLUMNS), periods, start, stop)
    return {"evidence": meta["evidence"], "rf_profile": meta["rf_profile"],
            "mean_age": statistics.fmean(ages.values()), "client_age": ages,
            "generated": generated, "arrived": arrived,
            "delivery_share": sum(arrived.values()) / sum(generated.values()),
            "nominal_airtime_us": capture_airtime(directory, record, streams, lines, logs, start, stop)}


def age_ratio_summary(ratios):
    logs = [math.log(ratio) for ratio in ratios]
    mean, half_width = mean_interval(logs)
    interval = [math.exp(mean - half_width), math.exp(mean + half_width)] if len(logs) >= 3 else None
    return {"geometric_mean": math.exp(mean), "ci95": interval}


def compare(path):
    manifest = json.loads(path.read_text(encoding="utf-8-sig"))
    start = Decimal(str(manifest["warmup_s"]))
    duration = Decimal(str(manifest["observation_s"]))
    periods = {int(node): Decimal(str(period)) for node, period in manifest["periods_s"].items()}
    queue = manifest["queue_records"]
    require(start.is_finite() and duration.is_finite() and start >= 0 and duration > 0 and queue in (1, 8)
            and len(periods) == 8 and all(period.is_finite() and period > 0 for period in periods.values()),
            "invalid P1 window, periods or queue")
    rows, used, conditions = [], set(), set()
    for number, block in enumerate(manifest["blocks"], 1):
        require(set(block) == set(MODES), "each P1 block must contain all three modes")
        results = {}
        for mode in MODES:
            directory = (path.parent / block[mode]).resolve()
            require(directory not in used, "P1 capture reused")
            used.add(directory)
            results[mode] = measure_capture(directory, mode, periods, start, start + duration, queue)
            conditions.add((results[mode]["evidence"], results[mode]["rf_profile"]))
        require(len(conditions) == 1, "P1 comparison mixes evidence classes or RF profiles")
        ratios = {mode: results[mode]["mean_age"] / results["static_tdma"]["mean_age"] for mode in MODES[:2]}
        rows.append({"block": number, "modes": results, "age_ratios_to_static_tdma": ratios})
    require(bool(rows), "no P1 blocks")
    summary = {mode: age_ratio_summary([row["age_ratios_to_static_tdma"][mode] for row in rows]) for mode in MODES[:2]}
    return rows, summary


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    args = parser.parse_args(argv)
    try:
        rows, summary = compare(args.manifest)
    except (OSError, ValueError, KeyError, TypeError, DecimalException) as exc:
        parser.exit(1, f"Cannot compare P1 captures: {exc}\n")
    for row in rows:
        print(json.dumps(row))
    print(json.dumps({"paired_age_ratios_to_static_tdma": summary}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
