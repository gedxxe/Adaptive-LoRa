# SPDX-License-Identifier: GPL-3.0-only
"""Validate experiment plans and expand the scenario text sent to the engine."""

from dataclasses import dataclass
from hashlib import sha256
from itertools import product
import json
import math
from pathlib import Path
import re

EVIDENCE_CLASSES = {"ANALYTICAL", "MODEL", "HOST_SM", "HIL", "BENCH", "FIELD"}
SEED_STREAMS = {"calibration": (1, 999), "evaluation": (1000, 1999), "validation": (2000, 2999)}
ADAPTIVE_SF_POLICIES = ("LEGACY", "MARGIN_EWMA", "MARGIN_KALMAN")
SF_POLICIES = ("FIXED_SF7", "FIXED_SF8", "FIXED_SF9", "FIXED_SF10", "FIXED_LINK",
               *ADAPTIVE_SF_POLICIES)
ACCESS_POLICIES = ("ROTATION", "FRESHNESS", "FR_GW_DUTY_RATIO", "FR_GW_DUTY_LINEAR",
                   "ROTATION_IDLE_EXEMPT", "FRESHNESS_IDLE_EXEMPT",
                   "FR_COST", "FR_NO_LEARN", "FR_UNIFORM",
                   "FR_NO_REVISIT", "FR_NO_GUARD", "MAX_AGE", "EDF_DEADLINE",
                   "MAX_NORM_AGE", "ALOHA", "DUTY_WINDOW", "DUTY_CALENDAR", "DUTY_ADR_CALENDAR",
                   "LRP_SKIP", "MW_PERIOD", "QUEUE_GREEDY", "FRESHNESS_SILENT_LIMIT",
                   "WF_SILENT_LOSS")
BASELINE_CLASSES = {"production", "faithful", "adapted", "inspired"}

RUN_COLUMNS = (
    "evidence", "engine_version", "scenario_hash", "seed", "sf_policy", "access", "clients", "hours",
    "generated", "offered_samples_per_h", "offered_bytes_per_h", "delivered_distinct",
    "app_delivery_ratio", "data_tx", "data_rx_ok", "pdr", "goodput_bytes_per_h",
    "first_attempt_success", "retx_per_delivery", "retx_airtime_share", "gap_p50_s",
    "gap_p95_s", "gap_p99_s", "gap_max_s", "aoi_mean_s", "aoi_norm_mean", "peak_aoi_mean_s",
    "aoi_max_s", "deadline_miss_ratio", "time_over_deadline", "jain_delivery", "jain_norm_aoi",
    "starved_clients", "first_delivery_mean_s", "first_delivery_max_s", "restart_recovery_mean_s",
    "restart_recovery_max_s", "sf_changes_per_client_h", "sf_settle_mean_s", "gw_tx_s_per_h",
    "client_tx_s_per_h_mean", "client_tx_s_per_h_max", "reserved_unused_s_per_h", "frames_sent_per_h",
    "frames_deferred_per_h", "energy_client_mj_per_h", "select_us_mean", "select_us_max",
    "state_bytes", "wall_s", "feasible",
)
CLIENT_COLUMNS = (
    "seed", "sf_policy", "access", "client", "period_s", "deadline_s", "final_sf", "generated",
    "delivered_distinct", "app_delivery_ratio", "aoi_mean_s", "aoi_norm_mean", "peak_aoi_mean_s",
    "deadline_miss_ratio", "gap_max_s", "first_delivery_s", "sf_changes", "tx_s_per_h",
)
REQUEST_BOOST_METRICS = ("idle_boost_s_per_h", "positions_lost_to_idle_boost_per_beacon",
                         "positions_per_beacon")
DUTY_METRICS = ("worst_client_norm_age", "duplicates", "beacon_s_per_h", "grant_s_per_h",
                "feedback_s_per_h", "request_s_per_h_mean", "first_data_s_per_h_mean",
                "retry_data_s_per_h_mean")
LIVE_METRICS = ("live_aoi_norm_mean", "live_age_p95_norm", "live_gap_max_s", "live_delivery_ratio",
                "absent_position_share")
SILENCE_METRICS = ("others_age_during_norm", "others_age_after_norm", "return_delay_mean_s", "return_delay_max_s",
                   "clients_not_returned", "live_silent_share")
RUN_METRICS = set(RUN_COLUMNS[8:]) | set(REQUEST_BOOST_METRICS) | set(DUTY_METRICS) | set(LIVE_METRICS) | set(SILENCE_METRICS)
CLIENT_METRICS = ("aoi_norm_mean", "app_delivery_ratio")

DEFAULTS = {
    "clients": 16, "profile": "US_FCC_15_249", "hours": 24, "warmup_fraction": 0.2,
    "traffic": "periodic", "period_mix": "fixed:300", "deadline_factor": 2,
    "payload": "fixed:32", "payload_ceiling": 32, "rf": "sf_mix:0.4:0.3:0.2:0.1",
    "link_dynamics": "static", "loss": "independent", "blockage": "none", "control_loss": 0,
    "clock_drift_ppm": 0, "timing_jitter_us": 0, "gateway_restarts": "none",
    "client_restarts": "none", "trace": 0,
}
ENERGY_KEYS = {"energy_tx_ma", "energy_rx_ma", "energy_v", "energy_source"}
SCENARIO_KEYS = DEFAULTS.keys() | ENERGY_KEYS | {
    "request_boost_metrics", "duty_metrics", "live_metrics", "absent_clients",
    "silence_metrics", "tx_watchdog_reserve",
    "model_duty_ppm", "deadline_mix", "burst_rate_factor", "burst_on_s", "burst_off_s",
    "aloha_sf", "capture_db",
}
SLUG = re.compile(r"[a-z][a-z0-9_-]*")
LEVEL = re.compile(r"[A-Za-z0-9][A-Za-z0-9_.-]*")
NUMBER = re.compile(r"[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?")


@dataclass(frozen=True)
class Policy:
    sf_policy: str
    access: str

    @classmethod
    def parse(cls, value, where):
        if (not isinstance(value, list) or len(value) != 2
                or value[0] not in SF_POLICIES or value[1] not in ACCESS_POLICIES):
            raise ValueError(f"{where} must be a pair of contract SF and access policy names")
        if value[0] in ADAPTIVE_SF_POLICIES and value[1] == "ALOHA":
            raise ValueError(f"{where} {value[0]}/ALOHA: adaptive SF needs a scheduled access policy")
        if value[0] in ADAPTIVE_SF_POLICIES and value[1] in ("DUTY_WINDOW", "DUTY_CALENDAR"):
            raise ValueError(f"{where} {value[0]}/{value[1]}: duty lease evaluation needs fixed SF")
        if value[0] not in ADAPTIVE_SF_POLICIES and value[1] == "DUTY_ADR_CALENDAR":
            raise ValueError(f"{where} {value[0]}/{value[1]}: ADR duty lease evaluation needs adaptive SF")
        return cls(*value)


@dataclass(frozen=True)
class Metric:
    name: str
    direction: str


@dataclass(frozen=True)
class Precision:
    start: int
    batch: int
    relative_half_width: float
    maximum: int


@dataclass(frozen=True)
class Engine:
    path: str
    build_command: list
    compiler_version_command: list
    sources: list


@dataclass
class Scenario:
    id: str
    text: str
    clients: int
    hours: float
    trace: bool
    sweeps: dict
    request_boost_metrics: bool = False
    duty_metrics: bool = False
    live_metrics: bool = False
    silence_metrics: bool = False


@dataclass(frozen=True)
class Comparison:
    policy: Policy
    reference: Policy
    scope: str


@dataclass(frozen=True)
class Config:
    name: str
    purpose: str
    evidence: str
    file_hash: str
    engine: Engine
    scenarios: list
    policies: list
    reference_policy: Policy
    comparisons: list
    primary_metric: str
    metric_families: dict
    precision: Precision
    seed_start: int
    bootstrap_resamples: int
    bootstrap_seed: int
    match_reference_by: str | None


def _unique_object(items):
    result = {}
    for key, value in items:
        if key in result:
            raise ValueError(f"duplicate field {key!r}")
        result[key] = value
    return result


def _object(value, where, required=None, optional=()):
    if not isinstance(value, dict):
        raise ValueError(f"{where} must be an object")
    if required is not None:
        unknown = value.keys() - required - set(optional)
        missing = required - value.keys()
        if unknown:
            raise ValueError(f"{where}: unknown field {sorted(unknown)[0]!r}")
        if missing:
            raise ValueError(f"{where}: missing {sorted(missing)[0]!r}")
    return value


def _list(value, where):
    if not isinstance(value, list) or not value:
        raise ValueError(f"{where} must be a nonempty list")
    return value


def _name(value, where, pattern=SLUG):
    if not isinstance(value, str) or not pattern.fullmatch(value):
        raise ValueError(f"{where} must match {pattern.pattern}")
    return value


def _choice(value, choices, where):
    if (value is not None and not isinstance(value, str)) or value not in choices:
        raise ValueError(f"{where} has invalid value {value!r}")
    return value


def _number(value, where, low=None, high=None, *, integer=False, positive=False):
    allowed = (int,) if integer else (int, float)
    if type(value) not in allowed or (type(value) is float and not math.isfinite(value)):
        raise ValueError(f"{where} must be a finite {'integer' if integer else 'number'}")
    if ((low is not None and value < low) or (high is not None and value > high)
            or (positive and value <= 0)):
        raise ValueError(f"{where} is out of range")
    return value


def _text(value, where):
    if not isinstance(value, str) or not value.strip() or any(c in value for c in "\r\n\0"):
        raise ValueError(f"{where} must be nonempty text on one line")
    return value


def _command(value, where):
    return [_text(item, where) for item in _list(value, where)]


def _parts(value, key, forms):
    parts = _text(value, key).split(":")
    checks = forms.get(parts[0])
    if checks is None or len(parts) != len(checks) + 1:
        raise ValueError(f"{key} has invalid form {value!r}")
    numbers = []
    for part, bounds in zip(parts[1:], checks):
        low, high, kind = bounds
        integer = kind == "integer"
        pattern = r"[0-9]+" if integer else NUMBER
        if not re.fullmatch(pattern, part):
            raise ValueError(f"{key} has invalid number {part!r}")
        number = int(part) if integer else float(part)
        numbers.append(_number(number, key, low, high, integer=integer, positive=kind == "positive"))
    return numbers


def _scenario_keys(values, where):
    _object(values, where)
    unknown = values.keys() - SCENARIO_KEYS
    if unknown:
        raise ValueError(f"{where}: unknown scenario key {sorted(unknown)[0]!r}")


def _scenario(base):
    values = DEFAULTS | base
    any_number = (None, None, "number")
    nonnegative = (0, None, "number")
    positive = (None, None, "positive")
    probability = (0, 1, "number")
    _number(values["clients"], "clients", 1, 128, integer=True)
    _number(values["hours"], "hours", 1, 720)
    _number(values["warmup_fraction"], "warmup_fraction", 0, 0.5)
    profile = _choice(values["profile"], ("US_FCC_15_249", "ID_920_923", "MODEL_DUTY"), "profile")
    if profile == "MODEL_DUTY":
        values["model_duty_ppm"] = _number(values.get("model_duty_ppm", 10000), "model_duty_ppm",
                                          1, 1_000_000, integer=True)
    elif "model_duty_ppm" in values:
        raise ValueError("model_duty_ppm requires profile MODEL_DUTY")

    traffic = _choice(values["traffic"], ("periodic", "poisson", "bursty"), "traffic")
    burst_keys = {"burst_rate_factor", "burst_on_s", "burst_off_s"}
    if traffic == "bursty" and not burst_keys <= values.keys():
        raise ValueError("traffic bursty requires burst_rate_factor, burst_on_s and burst_off_s")
    if traffic != "bursty" and values.keys() & burst_keys:
        raise ValueError("burst_rate_factor, burst_on_s and burst_off_s require traffic bursty")
    period = _parts(values["period_mix"], "period_mix", {
        "fixed": (positive,), "two_class": (positive, positive, probability),
        "log_uniform": (positive, positive),
    })
    if len(period) > 1 and period[0] > period[1]:
        raise ValueError("period_mix must order periods from short to long")
    _number(values["deadline_factor"], "deadline_factor", positive=True)
    if values.get("deadline_mix", "") != "":
        _parts(values["deadline_mix"], "deadline_mix", {"classes": (positive, positive, probability)})
        del values["deadline_factor"]
    else:
        values.pop("deadline_mix", None)
    ceiling = _number(values["payload_ceiling"], "payload_ceiling", 1, 64, integer=True)
    byte_range = (1, ceiling, "integer")
    payload = _parts(values["payload"], "payload", {"fixed": (byte_range,), "uniform": (byte_range,) * 2})
    if len(payload) == 2 and payload[0] > payload[1]:
        raise ValueError("payload must order its minimum and maximum")

    rf = _parts(values["rf"], "rf", {"homogeneous": (any_number,), "sf_mix": (probability,) * 4})
    if len(rf) == 4 and not math.isclose(sum(rf), 1.0, rel_tol=0, abs_tol=1e-9):
        raise ValueError("rf sf_mix shares must sum to 1")
    _parts(values["link_dynamics"], "link_dynamics", {"static": (), "random_walk": (nonnegative,)})
    _parts(values["loss"], "loss", {"independent": (), "gilbert": (probability, probability, nonnegative)})
    _parts(values["blockage"], "blockage", {
        "none": (), "temporary": (nonnegative, positive, nonnegative),
        "prolonged": (nonnegative, positive, probability, nonnegative),
    })
    _parts(values["client_restarts"], "client_restarts", {"none": (), "rate": (nonnegative,)})
    restarts = _text(values["gateway_restarts"], "gateway_restarts")
    if restarts != "none":
        if not restarts.startswith("at:"):
            raise ValueError("gateway_restarts must be none or at:<h1>,<h2>,...")
        for hour in restarts[3:].split(","):
            _parts(f"at:{hour}", "gateway_restarts", {"at": (nonnegative,)})

    for key, low, high in (("control_loss", 0, 0.9), ("clock_drift_ppm", 0, 500),
                           ("timing_jitter_us", 0, 100_000)):
        _number(values[key], key, low, high)
    _number(values["trace"], "trace", 0, 1, integer=True)
    if "request_boost_metrics" in values:
        _number(values["request_boost_metrics"], "request_boost_metrics", 0, 1, integer=True)
    for key in ("live_metrics", "silence_metrics", "tx_watchdog_reserve"):
        if key in values:
            _number(values[key], key, 0, 1, integer=True)
    if "absent_clients" in values:
        hours = ((0, 720, "number"),) * (str(values["absent_clients"]).count(":") or 1)
        times = _parts(f"absent:{values['absent_clients']}", "absent_clients",
                       {"absent": ((1, values["clients"] - 1, "integer"), *hours[:2])})[1:]
        if len(times) == 2 and (times[0] >= times[1] or values["client_restarts"] != "none"):
            raise ValueError("absent_clients: the return must follow the start, with client_restarts none")
    if "duty_metrics" in values:
        _number(values["duty_metrics"], "duty_metrics", 0, 1, integer=True)
    for key, low in (("burst_rate_factor", 1), ("burst_on_s", 0), ("burst_off_s", 0), ("capture_db", 0)):
        if key in values:
            _number(values[key], key, low, positive=key in {"burst_on_s", "burst_off_s"})
    if "aloha_sf" in values:
        _number(values["aloha_sf"], "aloha_sf", 7, 10, integer=True)
    if values.keys() & ENERGY_KEYS:
        if not ENERGY_KEYS <= values.keys():
            raise ValueError("energy inputs require energy_tx_ma, energy_rx_ma, energy_v and energy_source")
        for key in sorted(ENERGY_KEYS - {"energy_source"}):
            _number(values[key], key, positive=True)
        if "#" in _text(values["energy_source"], "energy_source"):
            raise ValueError("energy_source must omit the scenario comment delimiter #")

    def encode(value):
        return str(int(value)) if type(value) is float and value.is_integer() else str(value)

    scenario_text = "".join(f"{key}={encode(value)}\n" for key, value in sorted(values.items()))
    return Scenario(sha256(scenario_text.encode()).hexdigest(), scenario_text,
                    values["clients"], values["hours"], bool(values["trace"]), {},
                    bool(values.get("request_boost_metrics", 0)), bool(values.get("duty_metrics", 0)),
                    bool(values.get("live_metrics", 0)),
                    bool(values.get("silence_metrics", 0)))


def expand_scenarios(base, factors, blocks):
    """Include the base once and retain each sweep membership of duplicate scenarios."""
    _scenario_keys(base, "base_scenario")
    _object(factors, "factors")
    _object(blocks, "factorial_blocks")
    scenarios = {}

    def add(changes, where):
        settings = {key: value for key, value in (base | changes).items() if value is not None}
        try:
            scenario = _scenario(settings)
        except ValueError as error:
            raise ValueError(f"{where}: {error}") from error
        return scenarios.setdefault(scenario.id, scenario)

    if any(value is None for value in base.values()):
        raise ValueError("base_scenario values must not be null")
    baseline = add({}, "base_scenario")
    for factor, levels in factors.items():
        _name(factor, "factor name")
        if not _object(levels, factor):
            raise ValueError(f"factor {factor} needs at least one level")
        for index, (label, changes) in enumerate(levels.items()):
            _name(label, f"{factor} level", LEVEL)
            _scenario_keys(changes, f"{factor}/{label}")
            scenario = add(changes, f"{factor}/{label}")
            if factor in scenario.sweeps:
                raise ValueError(f"factor {factor} has duplicate scenario levels")
            scenario.sweeps[factor] = {"level": label, "order": index}
        if factor not in baseline.sweeps:
            baseline.sweeps[factor] = {"level": "base", "order": -1}

    for block, axes in blocks.items():
        _name(block, "factorial block name")
        if block in factors or len(_object(axes, block)) < 2:
            raise ValueError(f"factorial block {block} needs a distinct name and at least two axes")
        selections = []
        for factor, labels in axes.items():
            _choice(factor, factors, f"{block} axis")
            levels = _list(labels, f"{block}/{factor} levels")
            for label in levels:
                _name(label, f"{block}/{factor} level", LEVEL)
                _choice(label, factors[factor], f"{block}/{factor} level")
            if len(set(levels)) != len(levels):
                raise ValueError(f"{block}/{factor} has duplicate levels")
            selections.append(levels)
        for index, labels in enumerate(product(*selections)):
            changes = {}
            for axis, label in zip(axes, labels):
                for key, value in factors[axis][label].items():
                    if key in changes and changes[key] != value:
                        raise ValueError(f"{block} levels write conflicting values for scenario key {key}")
                    changes[key] = value
            level = " / ".join(f"{axis}={label}" for axis, label in zip(axes, labels))
            scenario = add(changes, f"{block}/{level}")
            if block in scenario.sweeps:
                raise ValueError(f"factorial block {block} has duplicate scenario levels")
            scenario.sweeps[block] = {"level": level, "order": index}
    return list(scenarios.values())


def _comparisons(policies, reference, match_by, additional):
    pairs = {(policy, reference): "configured_reference" for policy in policies if policy != reference}
    for policy in policies if match_by else ():
        matched = (Policy(policy.sf_policy, reference.access) if match_by == "sf_policy"
                   else Policy(reference.sf_policy, policy.access))
        if matched not in policies:
            raise ValueError(f"missing matched reference policy {matched.sf_policy}/{matched.access}")
        if matched != policy:
            pairs.setdefault((policy, matched), "matched_reference")
    if not isinstance(additional, list):
        raise ValueError("additional_comparisons must be a list")
    for item in additional:
        _object(item, "additional_comparisons entry", {"policy", "reference"})
        pair = tuple(Policy.parse(item[key], f"comparison {key}") for key in ("policy", "reference"))
        if any(policy not in policies for policy in pair) or pair[0] == pair[1]:
            raise ValueError("additional comparison needs two different configured policies")
        if pair in pairs:
            raise ValueError("duplicate additional comparison")
        pairs[pair] = "additional"
    return [Comparison(*pair, scope) for pair, scope in pairs.items()]


def load_config(path):
    """Load one strict JSON plan and validate every engine scenario before any build."""
    raw = Path(path).read_bytes()
    plan = json.loads(raw, object_pairs_hook=_unique_object)
    _object(plan, "config", {
        "name", "purpose", "evidence", "engine", "base_scenario", "factors", "policies",
        "reference_policy", "primary_metric", "metric_families", "precision", "seed_start", "bootstrap",
    }, {"description", "factorial_blocks", "match_reference_by", "additional_comparisons"})
    for line in _list(plan["description"], "description") if "description" in plan else ():
        _text(line, "description line")
    name = _name(plan["name"], "name")
    purpose = _choice(plan["purpose"], tuple(SEED_STREAMS), "purpose")
    evidence = _choice(plan["evidence"], ("MODEL",), "engine evidence")
    entry = _object(plan["engine"], "engine", {"path", "build_command", "compiler_version_command", "sources"})
    engine = Engine(_text(entry["path"], "engine.path"),
                    _command(entry["build_command"], "engine.build_command"),
                    _command(entry["compiler_version_command"], "engine.compiler_version_command"),
                    _command(entry["sources"], "engine.sources"))

    policies = [Policy.parse(value, "policy") for value in _list(plan["policies"], "policies")]
    if len(policies) < 2 or len(set(policies)) != len(policies):
        raise ValueError("policies need at least two different pairs without duplicates")
    reference = Policy.parse(plan["reference_policy"], "reference_policy")
    if reference not in policies:
        raise ValueError("reference_policy is missing from policies")
    match_by = _choice(plan.get("match_reference_by"), (None, "sf_policy", "access"), "match_reference_by")
    comparisons = _comparisons(policies, reference, match_by, plan.get("additional_comparisons", []))

    primary = _choice(plan["primary_metric"], tuple(RUN_METRICS), "primary_metric (numeric run.csv column)")
    families = {}
    seen = set()
    for family, definitions in _object(plan["metric_families"], "metric_families").items():
        _name(family, "metric family name")
        if not _object(definitions, family):
            raise ValueError(f"metric family {family} is empty")
        families[family] = []
        for metric, direction in definitions.items():
            _choice(metric, RUN_METRICS, f"metric family {family}")
            _choice(direction, ("lower", "higher"), f"direction for {metric}")
            if metric in seen:
                raise ValueError(f"metric {metric} belongs to more than one family")
            seen.add(metric)
            families[family].append(Metric(metric, direction))
    if primary not in seen:
        raise ValueError("primary_metric must belong to a metric family")

    rule = _object(plan["precision"], "precision", {"start", "batch", "relative_half_width", "max"})
    start = _number(rule["start"], "precision.start", 2, 60, integer=True)
    batch = _number(rule["batch"], "precision.batch", 1, 60, integer=True)
    maximum = _number(rule["max"], "precision.max", start, 60, integer=True)
    relative = _number(rule["relative_half_width"], "precision.relative_half_width", high=1, positive=True)
    precision = Precision(start, batch, relative, maximum)
    if purpose == "evaluation" and precision != Precision(10, 10, 0.05, 60):
        raise ValueError("evaluation precision must start with 10, batch by 10, target 0.05 and cap at 60")
    seed_start = _number(plan["seed_start"], "seed_start", integer=True)
    first, last = SEED_STREAMS[purpose]
    if seed_start < first or seed_start + maximum - 1 > last:
        raise ValueError(f"seed range is outside the {purpose} stream ({first}–{last})")

    bootstrap = _object(plan["bootstrap"], "bootstrap", {"resamples", "seed"})
    resamples = _number(bootstrap["resamples"], "bootstrap.resamples", 1, integer=True)
    seed = _number(bootstrap["seed"], "bootstrap.seed", 0, integer=True)
    scenarios = expand_scenarios(plan["base_scenario"], plan["factors"], plan.get("factorial_blocks", {}))
    return Config(name, purpose, evidence, sha256(raw).hexdigest(), engine, scenarios, policies, reference,
                  comparisons, primary, families, precision, seed_start, resamples, seed, match_by)
