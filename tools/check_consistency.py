# SPDX-License-Identifier: GPL-3.0-only
"""Check selected current-document facts; historical records are intentionally excluded."""
import argparse
import configparser
from functools import lru_cache
from pathlib import Path
import re
import sys
import unicodedata

from model_multiclient import AIRTIME_BUCKETS, FRAME_US, TX_HEADROOM_US, secure_report

READMES = ("README.md", "README.zh-CN.md")
GUIDES = ("docs/en/BENCH_RUNBOOK.md", "docs/zh-CN/BENCH_RUNBOOK.md")
OPERATOR_DOCS = GUIDES + (
    "docs/en/SECURE_DEPLOYMENT.md", "docs/zh-CN/SECURE_DEPLOYMENT.md", "docs/en/OPERATIONS.md",
    "docs/zh-CN/OPERATIONS.md", "docs/en/THREAT_MODEL.md", "docs/en/EXPERIMENT_PROCEDURES.md")
PROTOCOLS = ("docs/en/SCHEDULED_LINK.md", "docs/zh-CN/SCHEDULED_LINK.md")
BUILD_OPTIONS = ("docs/en/BUILD_OPTIONS.md", "docs/zh-CN/BUILD_OPTIONS.md")
CURRENT_DOCS = ("AGENTS.md", "docs/en/PROGRESS.md", "docs/zh-CN/PROGRESS.md")
ARCHITECTURE = "docs/research/figures/adaptive-architecture.svg"
ROTATION = "docs/research/figures/rotation.svg"
ALGORITHM_FIGURES = tuple(f"docs/research/figures/adaptive-algorithm-{role}.png"
                          for role in ("gateway", "client"))
ALGORITHM_SOURCE = "docs/research/figures/adaptive-algorithm.tex"
ADR_FIGURE = "docs/research/figures/adaptive-algorithm-adr.png"
TIMELINE = "../research/figures/adaptive-frame.svg"
AGENT_GUIDE = "docs/agents/README.md"
AGENT_STATE = "docs/agents/STATE.md"
# Steps 2-5 of the reading order, in order. Step 1 is AGENTS.md and the guide itself.
READING_ORDER = ("CONTEXT.md", "STATE.md", "REPO_MAP.md", "roles/SOLO.md", "roles/SUPERVISOR.md", "roles/WORKER.md")
AGENT_DOCS = tuple(f"docs/agents/{name}.md" for name in (
    "README", "CONTEXT", "STATE", "REPO_MAP", "FIRMWARE", "VERIFY", "WRITING", "ORCHESTRATION", "BACKLOG",
    "INTEGRATION_PROMPT", "roles/SOLO", "roles/SUPERVISOR", "roles/WORKER", "templates/TASK_BRIEF",
    "templates/HANDOFF", "templates/AUDIT_REPORT", "templates/SESSION_HANDOVER", "adapters/CODEX",
    "adapters/CLAUDE_CODE"))
ARCHIVE = "docs/agents/archive/CODEX_START_PROMPT.md"
CLAUDE = "CLAUDE.md"
BUILD_MEMORY = "docs/en/BUILD_MEMORY.md"
ERROR_LOG = "docs/en/ERROR_LOG.md"
DECISIONS = ("docs/en/DECISIONS.md", "docs/zh-CN/DECISIONS.md")
RECORDS = (BUILD_MEMORY, ERROR_LOG, *DECISIONS, "CHANGELOG.md")
# Append-only records keep the formulas they were written with.
MATH_RECORDS = ("BUILD_MEMORY.md", "ERROR_LOG.md", "DECISIONS.md")
LINK_DOCS = CURRENT_DOCS + READMES + GUIDES + PROTOCOLS + BUILD_OPTIONS + AGENT_DOCS + (
    "docs/en/ASSURANCE.md", "docs/en/CONFIGURATION.md", "docs/zh-CN/CONFIGURATION.md",
    "docs/en/RF_PROFILES.md", "docs/zh-CN/RF_PROFILES.md",
    "docs/en/OPERATIONS.md", "docs/zh-CN/OPERATIONS.md",
    "docs/en/THREAT_MODEL.md", "docs/en/SECURE_DEPLOYMENT.md", "docs/zh-CN/SECURE_DEPLOYMENT.md", "SECURITY.md",
    "docs/research/ALGORITHM_TRACEABILITY.md", "docs/research/FRESHNESS_SCHEDULING.md",
    "docs/research/EXPERIMENTS.md", "docs/research/CLAIMS.md", "docs/research/experiments/CONTRACT.md",
    "docs/research/EXPERIMENT_RESULTS.md", "docs/research/SCHEDULER_COMPARISON.md",
    "docs/en/EXPERIMENT_PROCEDURES.md", "tools/experiments/engine/README.md", "docs/en/CI.md",
    "docs/en/RELEASE_READINESS.md",
    "docs/references/FIGURE_SOURCE_REGISTER.md", "docs/references/README.md",
    "logs/README.md", "logs/test/RUN_RECORD_TEMPLATE.md", ARCHIVE, CLAUDE,
)
BOARD = "heltec_wifi_lora_32_V3"
FIRMWARE_ENV = BOARD + "_secure"
PARTITIONS = "partitions.csv"
NVS_PARTITION = ("alora_nvs", "data", "nvs", 0x670000, 0x5000)
APPROVED_SETTINGS = {
    "include/project_config.h": {"kDefaultHelloIntervalMs": "3000", "kConfigSchema": "3",
                                 "kDefaultPayloadCeiling": "32", "kSyntheticSampleBytes": "32",
                                 "kTxTimeoutUs": str(TX_HEADROOM_US)},
    "include/regional_profiles.h": {"kAirtimeBucketsPerWindow": str(AIRTIME_BUCKETS)},
    "include/radio_config.h": {"defaultFrequencyKhz": "915000", "bandwidthKhz": "125.0f", "dataSf": "7", "controlSf": "9",
                               "maxDataSf": "10", "codingRateDenominator": "5", "defaultTxPowerDbm": "22",
                               "preambleSymbols": "8", "privateSyncWord": "0x12"},
    "include/board_profile.h": {"txCurrentLimitMa": "140.0f", "spiClockHz": "1000000", "tcxoVoltage": "1.8f",
                                "bandLowKhz": "902000", "bandHighKhz": "928000", "minTxPowerDbm": "-9",
                                "maxTxPowerDbm": "22", "txPowerAllowanceDdb": "10"},
    "src/common/config/device_config.h": {"networkId": "1", "gatewayId": "1", "nodeId": "2",
                                          "helloIntervalMs": "kDefaultHelloIntervalMs"},
    "src/common/protocol/multiclient_protocol.h": {"kScheduleVersion": "4", "kMaxClients": "8", "kAttempts": "4",
                                                  "kRetrySlots": "4", "kAdaptivePeriodUs": str(FRAME_US),
                                                  "kAdaptiveTailUs": "300000", "kRadioGuardUs": "80000",
                                                  "kPopulationLimit": "128"},
    "src/common/protocol/secure_wire.h": {"wireVersion": "7", "cryptoTxBudgetUs": "40000",
                                         "signingBudgetUs": "200000", "verificationBudgetUs": "300000"},
}
SPDX = "SPDX-License-Identifier: GPL-3.0-only"
START = "<!-- current-state:start -->"
END = "<!-- current-state:end -->"
MACRO = re.compile(r"\bADAPTIVE_LORA_[A-Z0-9_]+\b")


def current_text(text):
    if START in text or END in text:
        if text.count(START) != 1 or text.count(END) != 1 or text.index(END) < text.index(START):
            raise ValueError("current-state markers must form one ordered pair")
        return text.split(START, 1)[1].split(END, 1)[0]
    return text


def heading_slug(heading):
    """GitHub heading anchor: lowercase, keep letters, marks, numbers, '_' and '-', spaces become '-'."""
    text = re.sub(r"<[^>]+>", "", heading).replace("`", "").strip().lower()
    kept = []
    for character in text:
        category = unicodedata.category(character)
        if character == " ":
            kept.append("-")
        elif character in "-_" or category[0] in "LN" or category[0] == "M":
            kept.append(character)
    return "".join(kept)


def anchors(text):
    """Heading slugs, with GitHub's numeric suffixes for repeats, plus explicit <a name> targets."""
    found, counts, fenced = set(), {}, False
    for line in text.splitlines():
        if line.startswith("```"):
            fenced = not fenced
            continue
        if fenced:
            continue
        found.update(re.findall(r'<a\s+(?:name|id)="([^"]+)"', line))
        heading = re.match(r"^#{1,6}\s+(.*?)\s*#*\s*$", line)
        if heading:
            base = heading_slug(heading.group(1))
            seen = counts.get(base, 0)
            counts[base] = seen + 1
            found.add(base if not seen else f"{base}-{seen}")
    return found


def record_numbers(root):
    """Highest iteration, ERR and ADR numbers in the append-only records."""
    memory = (root / BUILD_MEMORY).read_text(encoding="utf-8")
    errors = (root / ERROR_LOG).read_text(encoding="utf-8")
    iterations = [int(n) for n in re.findall(r"^## (?:ITERATION-|Iteration )(\d+)", memory, re.M)]
    faults = [int(n) for n in re.findall(r"^## ERR-(\d+)", errors, re.M)]
    decisions = [[int(n) for n in re.findall(r"^## ADR-(\d+)", (root / name).read_text(encoding="utf-8"), re.M)]
                 for name in DECISIONS]
    return (max(iterations, default=0), max(faults, default=0), *(max(found, default=0) for found in decisions))


def check_agent_guide(root, firmware, environment):
    """The reading order, page index and STATE ledger of docs/agents."""
    errors = []
    guide_path = root / AGENT_GUIDE
    guide = guide_path.read_text(encoding="utf-8")
    linked = {(guide_path.parent / target.split("#", 1)[0]).resolve()
              for target in re.findall(r"\]\(([^\s)#:]+)(?:#[^\s)]*)?\)", guide)}
    for page in sorted((root / "docs/agents").rglob("*.md")):
        if "archive" not in page.relative_to(root / "docs/agents").parts and page != guide_path \
                and page.resolve() not in linked:
            errors.append(f"{AGENT_GUIDE}: page {page.relative_to(root).as_posix()} is missing from the guide")
    section = re.search(r"^## Reading order\n(.*?)^## ", guide, re.M | re.S)
    order = [target for target in re.findall(r"\]\(([^\s)#]+)\)", section.group(1))] if section else []
    positions = [order.index(page) if page in order else -1 for page in READING_ORDER]
    if -1 in positions or positions[:3] != sorted(positions[:3]) or max(positions[:3]) > min(positions[3:]):
        errors.append(f"{AGENT_GUIDE}: reading order must list context, state, map, then the role cards")
    if "docs/agents/README.md#reading-order" not in (root / "AGENTS.md").read_text(encoding="utf-8"):
        errors.append("AGENTS.md: link the agent reading order")
    text = (root / AGENT_STATE).read_text(encoding="utf-8")
    block = re.search(r"<!-- state:start -->(.*?)<!-- state:end -->", text, re.S)
    rows = dict(re.findall(r"^\| ([^|]+?) \| (.+?) \|$", block.group(1), re.M)) if block else {}
    iteration, fault, decision, chinese = record_numbers(root)
    expected = {
        "Firmware": f"`{firmware}`",
        "Default build": f"`{environment}`",
        "Last iteration": f"{iteration:03d}",
        "Last error entry": f"ERR-{fault:03d}",
        "Last decision": f"ADR-{decision:03d}",
        "Next numbers": f"Iteration {iteration + 1:03d}, ERR-{fault + 1:03d}, ADR-{decision + 1:03d}",
    }
    for field, value in expected.items():
        if rows.get(field) != value:
            errors.append(f"{AGENT_STATE}: {field} must be {value}, found {rows.get(field, 'nothing')}")
    if chinese != decision:
        errors.append(f"{DECISIONS[1]}: last decision ADR-{chinese:03d} differs from ADR-{decision:03d}")
    return errors


@lru_cache(maxsize=1)
def cached_secure_report():
    return secure_report()


def source_macros(root, folders):
    """Every ADAPTIVE_LORA_* name in the C++ and Python sources of the given folders."""
    found = set()
    for folder in folders:
        for path in sorted((root / folder).rglob("*")):
            if path.suffix in (".cpp", ".h", ".c", ".py") and path.is_file():
                found.update(MACRO.findall(path.read_text(encoding="utf-8")))
    return found


# Each value that the provisioning tool writes or validates, and its source
# in the firmware (docs/en/CONFIGURATION.md).
PROVISIONING_LIMITS = {
    "MAX_CLIENTS": ("src/common/protocol/multiclient_protocol.h", "kPopulationLimit"),
    "MAX_NODE_ID": ("include/project_config.h", "kMaxNodeId"),
    "MIN_INTERVAL_MS": ("include/project_config.h", "kMinHelloIntervalMs"),
    "MAX_INTERVAL_MS": ("include/project_config.h", "kMaxHelloIntervalMs"),
    "CONFIG_SCHEMA": ("include/project_config.h", "kConfigSchema"),
    "SYNTHETIC_SAMPLE_BYTES": ("include/project_config.h", "kSyntheticSampleBytes"),
    "DEFAULT_PAYLOAD_BYTES": ("include/project_config.h", "kDefaultPayloadCeiling"),
    "DEFAULT_INTERVAL_MS": ("include/project_config.h", "kDefaultHelloIntervalMs"),
}


def header_number(root, path, name):
    match = re.search(rf"\b{name}\s*=\s*(-?[0-9][0-9.]*)f?\s*;", (root / path).read_text(encoding="utf-8"))
    return float(match.group(1)) if match else None


# Board facts that tools/regional_profiles.py mirrors for the compliance check.
REGIONAL_BOARD_FACTS = {
    "MIN_TX_POWER_DBM": ("include/board_profile.h", "minTxPowerDbm"),
    "MAX_TX_POWER_DBM": ("include/board_profile.h", "maxTxPowerDbm"),
    "BOARD_BAND_LOW_KHZ": ("include/board_profile.h", "bandLowKhz"),
    "BOARD_BAND_HIGH_KHZ": ("include/board_profile.h", "bandHighKhz"),
    "TX_POWER_ALLOWANCE_DDB": ("include/board_profile.h", "txPowerAllowanceDdb"),
    "CHANNELS_USED": ("include/board_profile.h", "channelsUsed"),
    "MIN_ANTENNA_GAIN_DDBI": ("include/regional_profiles.h", "kMinAntennaGainDdbi"),
    "MAX_ANTENNA_GAIN_DDBI": ("include/regional_profiles.h", "kMaxAntennaGainDdbi"),
    "MAX_FEEDER_LOSS_DDB": ("include/regional_profiles.h", "kMaxFeederLossDdb"),
    "TABLE_VERSION": ("include/regional_profiles.h", "kTableVersion"),
    "NO_POWER_LIMIT": ("include/regional_profiles.h", "kNoPowerLimit"),
    "NO_DUTY_LIMIT": ("include/regional_profiles.h", "kNoDutyLimit"),
}
PROFILE_ROW = re.compile(r"^\s*\{ProfileId::(\w+), (.*)\},\s*$", re.M)


def check_regional_profiles(root):
    """The firmware's regional table and the provisioning tool's mirror agree."""
    errors = []
    mirror = (root / "tools/regional_profiles.py").read_text(encoding="utf-8")

    def tool(name):
        match = re.search(rf"^{name} = (-?\d+|True|False)$", mirror, re.M)
        return match.group(1) if match else None

    for name, (path, source) in REGIONAL_BOARD_FACTS.items():
        value = header_number(root, path, source)
        if tool(name) is None or value is None or float(tool(name)) != value:
            errors.append(f"tools/regional_profiles.py: {name} must equal {source} in {path}")
    bandwidth = header_number(root, "include/radio_config.h", "bandwidthKhz")
    if bandwidth is None or tool("BANDWIDTH_HZ") is None or float(tool("BANDWIDTH_HZ")) != 1000 * bandwidth:
        errors.append("tools/regional_profiles.py: BANDWIDTH_HZ must match firmware bandwidthKhz")
    namespace = {}
    try:
        exec(compile(mirror, "regional_profiles.py", "exec"), namespace)  # Trusted repository source.
    except Exception as error:  # noqa: BLE001 - report any failure as a check error
        return errors + [f"tools/regional_profiles.py: cannot load ({error})"]
    profiles = namespace["PROFILES"]
    header = (root / "include/regional_profiles.h").read_text(encoding="utf-8")
    constants = {"kNoPowerLimit": str(namespace["NO_POWER_LIMIT"]), "kNoDutyLimit": str(namespace["NO_DUTY_LIMIT"]),
                 "true": "True", "false": "False", "Evidence::VERIFIED": "VERIFIED",
                 "Evidence::NOT_VERIFIED": "NOT_VERIFIED"}
    rows = {}
    for name, body in PROFILE_ROW.findall(header):
        cells = [cell.strip() for cell in body.split(",")]
        rows[name] = [constants.get(cell, cell) for cell in cells]
    if set(rows) != set(profiles):
        errors.append("include/regional_profiles.h and tools/regional_profiles.py: different profile names")
    for name, cells in rows.items():
        p = profiles.get(name)
        if p is None:
            continue
        expected = [str(p["revision"]), f'"{name}"', str(p["band_khz"][0]), str(p["band_khz"][1]),
                    str(p["max_bandwidth_hz"]), str(p["eirp_ddbm"]["gateway"]), str(p["eirp_ddbm"]["client"]),
                    str(p["conducted_ddbm"]["gateway"]), str(p["conducted_ddbm"]["client"]),
                    str(p["duty_ppm"]["gateway"]), str(p["duty_ppm"]["client"]), str(p["duty_window_s"]),
                    str(p["dwell_limit_us"]), str(p["dwell_window_s"]), str(p["min_channels"]), str(p["lbt"]),
                    str(p["gateway_band_filter"]), p["evidence"]]
        if cells != expected:
            errors.append(f"include/regional_profiles.h: {name} differs from tools/regional_profiles.py")
        id_match = re.search(rf"\b{name} = (\d+)", header)
        if not id_match or int(id_match.group(1)) != p["id"]:
            errors.append(f"include/regional_profiles.h: {name} ProfileId differs from tools/regional_profiles.py")
    return errors


def check_provisioning_limits(root, provision):
    """The provisioning tool writes only what the firmware accepts."""
    errors = []

    def tool(name):
        match = re.search(rf"^{name} = (-?\d+)$", provision, re.M)
        return float(match.group(1)) if match else None

    for name, (path, source) in PROVISIONING_LIMITS.items():
        if tool(name) is None or tool(name) != header_number(root, path, source):
            errors.append(f"tools/secure_provision.py: {name} must equal {source} in {path}")
    model = (root / "tools/model_multiclient.py").read_text(encoding="utf-8")
    for name, path, source in (
            ("MAX_REGISTERED", "src/common/protocol/multiclient_protocol.h", "kPopulationLimit"),
            ("MIN_DEPLOYMENT_SF", "include/radio_config.h", "dataSf"),
            ("MAX_DEPLOYMENT_SF", "include/radio_config.h", "maxDataSf")):
        match = re.search(rf"^{name} = (\d+)$", model, re.M)
        if not match or int(match.group(1)) != header_number(root, path, source):
            errors.append(f"tools/model_multiclient.py: {name} must equal {source} in {path}")
    data_limit = (header_number(root, "include/project_config.h", "kMaxFrameSize") -
                  header_number(root, "include/project_config.h", "kHeaderSize") -
                  header_number(root, "src/common/protocol/multiclient_protocol.h", "kPayloadPrefix"))
    if tool("MAX_PAYLOAD_BYTES") != data_limit:
        errors.append("tools/secure_provision.py: MAX_PAYLOAD_BYTES must equal the DATA frame limit kMaxData")
    return errors


def check_build(root, config):
    """The firmware and native environments, the flash layout and the build options pages."""
    errors = []
    environments = {name[4:] for name in config.sections() if name.startswith("env:")}
    if (config["platformio"].get("default_envs", "").strip() != FIRMWARE_ENV
            or environments != {FIRMWARE_ENV, "heltec_freshness", "native"}):
        errors.append(f"platformio.ini: expected only {FIRMWARE_ENV} (default), heltec_freshness and native")
        return errors, environments
    freshness = config["env:heltec_freshness"]
    if (set(freshness) != {"extends", "build_src_flags"}
            or freshness.get("extends") != f"env:{FIRMWARE_ENV}"
            or freshness.get("build_src_flags", "").split()
            != [f"${{env:{FIRMWARE_ENV}.build_src_flags}}", "-DADAPTIVE_LORA_SCHEDULER=1"]):
        errors.append("platformio.ini: heltec_freshness must inherit the default and enable only FRESHNESS")
    firmware = config[f"env:{FIRMWARE_ENV}"]
    if any("ADAPTIVE_LORA_SCHEDULER" in firmware.get(key, "") for key in ("build_flags", "build_src_flags")):
        errors.append("platformio.ini: keep the default scheduler selection in the firmware")
    if firmware.get("board") != BOARD or "jgromes/RadioLib@7.8.1" not in firmware.get("lib_deps", ""):
        errors.append("platformio.ini: board or pinned RadioLib 7.8.1 differs")
    if "RADIOLIB_STATIC_ONLY=1" not in firmware.get("build_flags", ""):
        errors.append("platformio.ini: RadioLib must build with RADIOLIB_STATIC_ONLY=1 (ERR-009)")
    if firmware.get("board_build.partitions", "").strip() != PARTITIONS:
        errors.append(f"platformio.ini: the firmware must use {PARTITIONS}")
    rows = [[cell.strip() for cell in line.split(",")]
            for line in (root / PARTITIONS).read_text(encoding="utf-8").splitlines()
            if line.strip() and not line.lstrip().startswith("#")]
    layout = {row[0]: (row[1], row[2], int(row[3], 0), int(row[4], 0)) for row in rows if len(row) >= 5}
    label, *entry = NVS_PARTITION
    if layout.get(label) != tuple(entry) or layout.get("nvs", (None,))[0] != "data":
        errors.append(f"{PARTITIONS}: expected the default nvs and {label} at 0x{entry[2]:X}, 0x{entry[3]:X} bytes")
    existing = {"nvs": ("data", "nvs", 0x9000, 0x5000),
                "otadata": ("data", "ota", 0xe000, 0x2000),
                "app0": ("app", "ota_0", 0x10000, 0x330000),
                "app1": ("app", "ota_1", 0x340000, 0x330000),
                "coredump": ("data", "coredump", 0x7f0000, 0x10000)}
    if any(layout.get(name) != expected for name, expected in existing.items()):
        errors.append(f"{PARTITIONS}: original firmware and system ranges must be preserved")
    fifo = (root / "src/app/flash_record_store.h").read_text(encoding="utf-8")
    fifo_row = ("data", "0x40", 0x680000, 0x40000)
    if (len(layout) != len(rows) or len(layout) != len(existing) + 2 or layout.get("alora_fifo") != fifo_row
            or any(token not in fifo for token in ('kDeliveryPartition[] = "alora_fifo";',
                    "kDeliverySubtype = 0x40;", "kDeliveryOffset = 0x680000;", "kDeliverySize = 0x40000;"))):
        errors.append(f"{PARTITIONS}: expected the alora_fifo partition and matching firmware constants")
    header = (root / "include/project_config.h").read_text(encoding="utf-8")
    provision = (root / "tools/secure_provision.py").read_text(encoding="utf-8")
    if (f'kNvsPartition[] = "{label}";' not in header
            or not re.search(rf'^PARTITION_LABEL = "{label}"', provision, re.M)):
        errors.append(f"project_config.h and secure_provision.py: the NVS partition label must be {label}")
    errors.extend(check_provisioning_limits(root, provision))
    errors.extend(check_regional_profiles(root))
    firmware_macros = source_macros(root, ("src", "include"))
    every_macro = firmware_macros | source_macros(root, ("test", "tools"))
    for name in BUILD_OPTIONS:
        text = (root / name).read_text(encoding="utf-8")
        documented = set(re.findall(r"`(ADAPTIVE_LORA_[A-Z0-9_]+)", text))
        for macro in sorted(firmware_macros - documented):
            errors.append(f"{name}: build option {macro} used in the source is undocumented")
        for macro in sorted(documented - every_macro):
            errors.append(f"{name}: {macro} does not exist in the source")
    return errors, environments


def math_errors(text):
    """Formulas that GitHub refuses or changes before it draws them."""
    errors, fence = [], None
    for number, line in enumerate(text.splitlines(), 1):
        mark = re.match(r"\s*(```+|~~~+)(\w*)", line)
        if mark:
            fence = None if fence is not None else mark[2]
            continue
        formulas = [line] if fence == "math" else re.findall(r"\$`([^`]*)`\$", line) if fence is None else []
        if any(re.search(r"\\(operatorname|DeclareMathOperator|newcommand|def)\b", formula) for formula in formulas):
            errors.append((number, "use GitHub-compatible math macros"))
        if fence is None:
            if line.lstrip().startswith("|") and any("|" in formula for formula in formulas):
                errors.append((number, r"write \lvert and \rvert in a table, a bar ends the cell"))
            prose = re.sub(r"\$`[^`]*`\$|`[^`]*`", "", line)
            if re.search(r"(?<!\\)\$[^\s$][^$]*\$", prose):
                errors.append((number, "write inline math as $`...`$, Markdown changes a plain $...$"))
    return errors


def check(root):
    root = Path(root).resolve()
    errors = []
    config = configparser.ConfigParser(inline_comment_prefixes=(";",))
    config.read(root / "platformio.ini", encoding="utf-8")
    firmware = (root / "VERSION").read_text(encoding="utf-8").strip()
    build_errors, environments = check_build(root, config)
    errors.extend(build_errors)
    protocol_source = (root / "src/common/protocol/multiclient_protocol.h").read_text(encoding="utf-8")
    wire = APPROVED_SETTINGS["src/common/protocol/secure_wire.h"]["wireVersion"]
    schedule = APPROVED_SETTINGS["src/common/protocol/multiclient_protocol.h"]["kScheduleVersion"]
    period = APPROVED_SETTINGS["src/common/protocol/multiclient_protocol.h"]["kAdaptivePeriodUs"]
    group = APPROVED_SETTINGS["src/common/protocol/multiclient_protocol.h"]["kMaxClients"]
    ceiling = APPROVED_SETTINGS["include/project_config.h"]["kDefaultPayloadCeiling"]
    if "kWireVersion = secure::wireVersion;" not in protocol_source:
        errors.append("multiclient_protocol.h: the wire version must come from secure_wire.h")
    for name, settings in APPROVED_SETTINGS.items():
        contents = (root / name).read_text(encoding="utf-8")
        for key, value in settings.items():
            if not re.search(rf"\b{key}\s*=\s*{re.escape(value)}\s*;", contents):
                errors.append(f"{name}: approved {key} must equal {value}")
    runtime = (root / "src/app/firmware_runtime.cpp").read_text(encoding="utf-8")
    if 'profile = "secure";' not in runtime or "loop_watchdog=%u" not in runtime:
        errors.append("firmware_runtime.cpp: status must report profile=secure and loop_watchdog")
    monitor = config[f"env:{FIRMWARE_ENV}"].get("monitor_speed", "") if FIRMWARE_ENV in environments else ""
    commands = {
        "pio device list",
        f"pio run -e {FIRMWARE_ENV} -t upload --upload-port COMx",
        f"pio device monitor --port COMx --baud {monitor}",
        "python tools/secure_provision.py --check --profile SITE_PROFILE.json",
        "python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile SITE_PROFILE.json",
        "python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --apply",
        "python tools/install_secure_nvs.py --port COMx --from-default-nvs --apply",
        "& $python tools/capture_join.py $run --out (Join-Path $run 'frames.csv')",
    }
    tokens = (f"`fw={firmware}`", f"`protocol={wire}`", "`profile=secure`", "`loop_watchdog=1`",
              f"`SECURE_PROFILE,schedule_version={schedule}`", f"`period_us={period}`", f"`max_group={group}`",
              f"`payload_ceiling_bytes={ceiling}`", "`adr_options=none`", "`scheduler=ROTATION`", "`probe`", "`result=accepted`",
              "`auto_sample=1`", "`auto_sample=0`", "`ADAPTIVE_LORA_SECURE_APP_ONLY=1`", "`LAST STALE`", "`--replace`")
    for name in GUIDES:
        text = (root / name).read_text(encoding="utf-8")
        missing = sorted(commands - {line.strip() for line in text.splitlines()})
        if missing:
            errors.append(f"{name}: flash and provisioning commands must match the firmware ({missing[0]})")
        absent = [token for token in tokens if token not in text]
        if absent:
            errors.append(f"{name}: serial status and provisioning tokens must match the firmware ({absent[0]})")
        if any(value != wire for value in re.findall(r"`protocol=([^`\s]+)`", text)):
            errors.append(f"{name}: serial status must report protocol={wire} in every example")
        for found in re.findall(r"pio (?:run|test) -e ([A-Za-z0-9_]+)", text):
            if found not in environments:
                errors.append(f"{name}: unknown build environment {found}")
    # Operator pages tell people which schedule version a correct board prints
    # (ERR-112): every value they state must be the firmware's.
    for name in OPERATOR_DOCS:
        path = root / name
        if not path.is_file():
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            stated = re.findall(r"schedule_version=(\d+)", line)
            if line.lstrip().startswith("|") and "`schedule_version`" in line:
                stated += re.findall(r"`(\d+)`", line.rstrip().rstrip("|").rsplit("|", 1)[-1])
            for value in stated:
                if value != str(schedule):
                    errors.append(f"{name}:{number}: schedule_version {value}, the firmware prints {schedule}")
    for name in BUILD_OPTIONS:
        text = (root / name).read_text(encoding="utf-8")
        if f"pio run -e {FIRMWARE_ENV}" not in text or "PLATFORMIO_BUILD_DIR=" not in text:
            errors.append(f"{name}: show an option build in its own build directory")

    for figure in (*ALGORITHM_FIGURES, ADR_FIGURE):
        path = root / figure
        if not path.is_file() or not path.read_bytes().startswith(b"\x89PNG\r\n\x1a\n"):
            errors.append(f"{figure}: missing or invalid algorithm PNG")
    for name, guide, protocol_page, options in zip(READMES, GUIDES, PROTOCOLS, BUILD_OPTIONS):
        text = (root / name).read_text(encoding="utf-8")
        if f"`{firmware}`" not in text or "`probe`" not in text:
            errors.append(f"{name}: the firmware version and probe must be visible")
        if not all(f"]({target})" in text for target in (guide, protocol_page, options)):
            errors.append(f"{name}: link directly to setup, protocol and build options")
        images = re.findall(r"!\[[^\]]+\]\(([^\s]+)\)", text)
        if images != [ARCHITECTURE, ROTATION]:
            errors.append(f"{name}: expected the shared architecture figure and rotating schedule")
        protocol_text = (root / protocol_page).read_text(encoding="utf-8")
        if f"]({TIMELINE})" not in protocol_text:
            errors.append(f"{protocol_page}: expected the frame timeline")
        if not re.search(r'<img\s+src="../research/figures/' + re.escape(Path(ADR_FIGURE).name) +
                         r'"\s+alt="[^"]+"', protocol_text):
            errors.append(f"{protocol_page}: expected the SF recovery figure with alt text")
        algorithms = re.findall(r'<img\s+src="([^"]+)"\s+alt="[^"]+"[^>]*>', text)
        if tuple(algorithms) != ALGORITHM_FIGURES or f"]({ALGORITHM_SOURCE})" not in text:
            errors.append(f"{name}: embed both algorithm figures with alt text and link the LaTeX source")
    secure = cached_secure_report()
    for page in PROTOCOLS:
        lines = set((root / page).read_text(encoding="utf-8").splitlines())
        unit = "秒" if "/zh-CN/" in page else "s"
        for registered, sweeps in secure["sweep_s"].items():
            cells = [f"{value:,} {unit}" for value in sweeps]
            if "| " + " | ".join([str(registered)] + cells) + " |" not in lines:
                errors.append(f"{page}: v7 sweep row for {registered} Clients differs from the model")
        for row in secure["budget"]:
            values = [row[key] / 1e6 for key in ("reserved_us", "gateway_control_tx_us", "request_tx_us",
                                                  "primary_data_tx_us", "retry_data_tx_us",
                                                  "guards_processing_tail_us")]
            expected = f"| SF{row['sf']} | {row['clients']} | " + " | ".join(f"{v:.3f}" for v in values) + " |"
            if expected not in lines:
                errors.append(f"{page}: v7 frame budget row for SF{row['sf']} differs from the model")
    for pair, expected in ((READMES, 1), (PROTOCOLS, 9)):
        equations = [re.findall(r"^```math\n(.*?)^```$",
                                (root / name).read_text(encoding="utf-8"), re.M | re.S) for name in pair]
        if len(equations[0]) != expected or equations[0] != equations[1] or not all(equations[0]):
            errors.append(f"{pair[0]}: use the same airtime equations in both languages")
        if pair == READMES and any(re.search(r"(?<!\\)\\[ \t]*$", block, re.M)
                                   for document in equations for block in document):
            errors.append(f"{pair[0]}: use double backslashes for aligned math row breaks")
    for page in sorted({*READMES, *(path.relative_to(root).as_posix() for path in (root / "docs").rglob("*.md"))}):
        if (root / page).is_file() and not page.endswith(MATH_RECORDS):
            errors += [f"{page}:{number}: {problem}"
                       for number, problem in math_errors((root / page).read_text(encoding="utf-8"))]
    header = (root / "include/project_config.h").read_text(encoding="utf-8")
    if not re.search(r'kFirmwareVersion\[\]\s*=\s*"' + re.escape(firmware) + '"', header):
        errors.append("project_config.h: firmware version differs from VERSION")
    adapter = (root / "src/common/radio/sx1262_hardware.h").read_text(encoding="utf-8")
    composition = (root / "src/app/esp32_firmware.h").read_text(encoding="utf-8")
    if not re.search(r"\bSX1262\s+radio_", adapter) or not re.search(r"\bSx1262Hardware\s+radioHardware_", composition):
        errors.append("production composition: expected sole SX1262 adapter")
    for name in CURRENT_DOCS:
        try:
            text = current_text((root / name).read_text(encoding="utf-8"))
        except (OSError, ValueError) as error:
            errors.append(f"{name}: {error}")
            continue
        versions = set(re.findall(r"(?:\bFirmware|固件)(?: / (?:protocol|协议) \|)?\s*`([^`]+)`", text))
        if versions != {firmware}:
            errors.append(f"{name}: current firmware references differ from VERSION")
        if FIRMWARE_ENV not in text or "SX1262" not in text:
            errors.append(f"{name}: current board environment or radio missing")
        for found in re.findall(r"pio run -e ([A-Za-z0-9_]+)", text):
            if found not in environments:
                errors.append(f"{name}: unknown build environment {found}")
        if name.endswith("PROGRESS.md"):
            row = re.search(r"\| (?:Firmware / protocol|固件 / 协议) \| `([^`]+)` / `([^`]+)`", text)
            if not row or row.groups() != (firmware, wire):
                errors.append(f"{name}: current firmware/protocol row mismatch")
            field_status = ("| 现场试验 | 覆盖距离与无线时序仍待实测 |" if "/zh-CN/" in name
                            else "| Field test | Radio range and timing measurements pending |")
            if field_status not in text:
                errors.append(f"{name}: field test and timing measurements must remain pending")
    anchor_cache = {}
    for name in LINK_DOCS:
        path = root / name
        if not path.exists():
            errors.append(f"{name}: missing current document")
            continue
        text = path.read_text(encoding="utf-8")
        current_text(text)  # Rejects malformed current-state markers.
        # Local Markdown links and their fragments; external URLs are not crawled.
        for target in re.findall(r"\]\(([^\s)]+)(?:\s+\"[^\"]*\")?\)", text):
            if ":" in target:
                continue
            file_part, _, fragment = target.partition("#")
            destination = path.parent / file_part if file_part else path
            if file_part and not destination.exists():
                errors.append(f"{name}: broken relative link {file_part}")
                continue
            if fragment and destination.suffix == ".md" and destination.is_file():
                key = destination.resolve()
                if key not in anchor_cache:
                    anchor_cache[key] = anchors(destination.read_text(encoding="utf-8"))
                if fragment not in anchor_cache[key]:
                    errors.append(f"{name}: broken anchor {target}")
    for name in AGENT_DOCS:
        path = root / name
        if path.exists():
            for found in re.findall(r"pio (?:run|test) -e ([A-Za-z0-9_]+)", path.read_text(encoding="utf-8")):
                if found not in environments:
                    errors.append(f"{name}: unknown build environment {found}")
    errors.extend(check_agent_guide(root, firmware, FIRMWARE_ENV))
    claude = root / CLAUDE
    if not claude.exists() or "@AGENTS.md" not in claude.read_text(encoding="utf-8").splitlines():
        errors.append(f"{CLAUDE}: must import AGENTS.md")
    # Empty files are placeholders in the checker's own test tree.
    for folder in ("src", "include", "test", "tools"):
        for path in sorted((root / folder).rglob("*")):
            if path.suffix in (".cpp", ".h", ".py") and path.is_file():
                head = path.read_text(encoding="utf-8").splitlines()[:2]
                if head and not any(SPDX in line for line in head):
                    errors.append(f"{path.relative_to(root).as_posix()}: missing {SPDX} in the first two lines")
    archive = (root / ARCHIVE).read_text(encoding="utf-8").splitlines()[:8]
    notice = "\n".join(archive)
    if "<!-- archived-contract -->" not in notice or "AGENTS.md" not in notice or "en/PROGRESS.md" not in notice:
        errors.append(f"{ARCHIVE}: archival notice/current-contract links missing")
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args()
    # Chinese anchors must print on any console code page.
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="backslashreplace")
    try:
        errors = check(args.root)
    except (OSError, KeyError, ValueError) as error:
        errors = [str(error)]
    for error in errors:
        print(error)
    print(f"{'FAIL' if errors else 'PASS'}: selected current-document consistency ({len(errors)} errors)")
    return 1 if errors else 0


if __name__ == "__main__":
    raise SystemExit(main())
