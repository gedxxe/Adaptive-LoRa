# SPDX-License-Identifier: GPL-3.0-only
"""Check selected current-document facts; historical records are intentionally excluded."""
import argparse
import configparser
from pathlib import Path
import re
import unicodedata

from model_multiclient import adaptive_report, extended_sf_rows, rotation_sweep_s, secure_report

READMES = ("README.md", "README.zh-CN.md")
GUIDES = ("docs/en/BENCH_RUNBOOK.md", "docs/zh-CN/BENCH_RUNBOOK.md")
PROTOCOLS = ("docs/en/SCHEDULED_LINK.md", "docs/zh-CN/SCHEDULED_LINK.md")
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
LINK_DOCS = CURRENT_DOCS + READMES + GUIDES + PROTOCOLS + AGENT_DOCS + (
    "docs/research/ALGORITHM_TRACEABILITY.md", "docs/references/FIGURE_SOURCE_REGISTER.md",
    "logs/README.md", ARCHIVE, CLAUDE,
)
APPROVED_SETTINGS = {
    "include/project_config.h": {"kDefaultHelloIntervalMs": "3000", "kAckTimeoutUs": "1000000", "kConfigSchema": "1"},
    "include/radio_config.h": {"frequencyMhz": "915.0f", "bandwidthKhz": "125.0f", "dataSf": "7", "controlSf": "9",
                               "maxDataSf": "10", "codingRateDenominator": "5", "txPowerDbm": "22", "txCurrentLimitMa": "140.0f",
                               "preambleSymbols": "8", "privateSyncWord": "0x12"},
    "src/common/config/device_config.h": {"networkId": "1", "gatewayId": "1", "nodeId": "2",
                                          "helloIntervalMs": "kDefaultHelloIntervalMs"},
    "src/common/protocol/multiclient_protocol.h": {"kVersion": "3", "kAttempts": "4", "kRetrySlots": "4",
                                                  "kTargetPeriodUs": "1000000", "kMaxPeriodUs": "10000000",
                                                  "kGuardUs": "50000", "kAdaptivePeriodUs": "15000000",
                                                  "kAdaptiveTailUs": "300000"},
    "src/common/protocol/scheduled_protocol.h": {"kVersion": "2", "kLegacyFeedbackBudgetUs": "10000000"},
}
SPDX = "SPDX-License-Identifier: GPL-3.0-only"
START = "<!-- current-state:start -->"
END = "<!-- current-state:end -->"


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


def check(root):
    root = Path(root).resolve()
    errors = []
    config = configparser.ConfigParser()
    config.read(root / "platformio.ini", encoding="utf-8")
    firmware = (root / "VERSION").read_text(encoding="utf-8").strip()
    legacy_protocol = (root / "PROTOCOL_VERSION").read_text(encoding="utf-8").strip()
    protocol = APPROVED_SETTINGS["src/common/protocol/multiclient_protocol.h"]["kVersion"]
    environment = config["platformio"]["default_envs"].strip()
    environments = {name[4:] for name in config.sections() if name.startswith("env:")}
    board = "heltec_wifi_lora_32_V3"
    base = config[f"env:{board}"]
    multiclient = board + "_multiclient"
    adaptive = board + "_adaptive"
    comparison = config[f"env:{multiclient}"] if multiclient in environments else {}
    if (environment != adaptive or environment not in environments
            or comparison.get("extends") != f"env:{board}" or base.get("board") != board):
        errors.append("platformio.ini: default firmware environment/board mismatch")
    if "jgromes/RadioLib@7.8.1" not in base.get("lib_deps", ""):
        errors.append("platformio.ini: RadioLib must remain pinned to 7.8.1")
    if ("ADAPTIVE_LORA_MULTICLIENT=1" not in comparison.get("build_flags", "")
            or "ADAPTIVE_LORA_OLED=1" not in base.get("build_flags", "")):
        errors.append("platformio.ini: default firmware must include the scheduled link and board display")
    candidate = config[f"env:{adaptive}"] if adaptive in environments else {}
    if (candidate.get("extends") != f"env:{multiclient}"
            or "ADAPTIVE_LORA_LINK_ADAPTATION=1" not in candidate.get("build_flags", "")):
        errors.append("platformio.ini: expected the adaptive walk-test environment")
    protocol_source = (root / "src/common/protocol/multiclient_protocol.h").read_text(encoding="utf-8")
    adaptive_version = re.search(r"kWireVersion\s*=\s*kAdaptive\s*\?\s*(\d+)\s*:", protocol_source)
    if not adaptive_version:
        errors.append("multiclient_protocol.h: adaptive wire version missing")
    rotating_version = re.search(r"kWireVersion\s*=\s*(\d+)\s*;", protocol_source)
    rotating = board + "_rotating"
    if not rotating_version or rotating not in environments:
        errors.append("platformio.ini and protocol: rotating environment or wire version missing")
    secure_source = (root / "src/common/protocol/secure_wire.h").read_text(encoding="utf-8")
    secure_version = re.search(r"\bwireVersion\s*=\s*(\d+)\s*;", secure_source)
    secure_schedule = re.search(
        r"#if defined\(ADAPTIVE_LORA_SECURE\)\s+constexpr uint16_t kScheduleVersion\s*=\s*(\d+)\s*;",
        protocol_source,
    )
    secure_env = board + "_secure"
    secure_config = config[f"env:{secure_env}"] if secure_env in environments else {}
    if (not secure_version or not secure_schedule or secure_config.get("extends") != f"env:{rotating}"
            or "ADAPTIVE_LORA_SECURE=1" not in secure_config.get("build_flags", "")):
        errors.append("platformio.ini and protocol: secure environment or wire version missing")
    roster = (root / "include/research_roster.h").read_text(encoding="utf-8")
    ceiling = re.search(r"kBenchPayloadBytes\s*=\s*kAdaptive\s*\?\s*(\d+)\s*:\s*kMaxData", roster)
    if not ceiling:
        errors.append("research_roster.h: adaptive bench payload ceiling missing")
    for name, settings in APPROVED_SETTINGS.items():
        contents = (root / name).read_text(encoding="utf-8")
        for key, value in settings.items():
            if not re.search(rf"\b{key}\s*=\s*{re.escape(value)}\s*;", contents):
                errors.append(f"{name}: approved {key} must equal {value}")
    ids = APPROVED_SETTINGS["src/common/config/device_config.h"]
    interval = APPROVED_SETTINGS["include/project_config.h"]["kDefaultHelloIntervalMs"]
    expected_commands = [
        [f"config set role {role}", f"config set network-id {ids['networkId']}",
         f"config set node-id {node}", f"config set gateway-id {ids['gatewayId']}",
         f"config set hello-interval-ms {interval}", "config show", "config save"]
        for role, node in (("gateway", ids["gatewayId"]), ("client", ids["nodeId"]))
    ]
    for name in GUIDES:
        text = (root / name).read_text(encoding="utf-8")
        blocks = re.findall(r"^```text\n(config set role [^\n]+\n.*?)^```", text, re.M | re.S)
        if [block.splitlines() for block in blocks] != expected_commands:
            errors.append(f"{name}: gateway and client provisioning examples must match IDs and {interval} ms")
        upload = f"pio run -e {adaptive} -t upload --upload-port $port"
        monitor = f"pio device monitor --port $port --baud {base.get('monitor_speed')}"
        if not {"pio device list", upload, monitor} <= set(text.splitlines()):
            errors.append(f"{name}: adaptive upload and serial commands must match platformio.ini")
        if adaptive_version and (f"`protocol={adaptive_version.group(1)}`" not in text
                                 or "`profile=adaptive`" not in text):
            errors.append(f"{name}: adaptive serial status must match the firmware")
        if secure_version and (f"`protocol={secure_version.group(1)}`" not in text or "`profile=secure`" not in text):
            errors.append(f"{name}: secure serial status must match the firmware")
        if secure_schedule and not all(token in text for token in (
            f"`SECURE_PROFILE,schedule_version={secure_schedule.group(1)}`",
            f"`fw={firmware}`", "`probe`", "`result=accepted`",
        )):
            errors.append(f"{name}: secure probe and schedule must match the firmware")
        if secure_version and not {
            f"pio run -e {secure_env} -t upload --upload-port COMx",
            "python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --clients 1",
            "python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --apply",
        } <= {line.strip() for line in text.splitlines()}:
            errors.append(f"{name}: secure flash and provisioning commands must match the operator workflow")
        if secure_version and not all(token in text for token in (
            "`auto_sample=1`", "`auto_sample=0`", "ADAPTIVE_LORA_SECURE_APP_ONLY=1", "`LAST STALE`",
        )):
            errors.append(f"{name}: secure automatic sampling and display guidance must match the firmware")
        if ceiling and f"`bench_payload_ceiling_bytes={ceiling.group(1)}`" not in text:
            errors.append(f"{name}: bench payload ceiling must match the firmware")
        for token in ("PLATFORMIO_BUILD_SRC_FLAGS=-DADAPTIVE_LORA_FIXED_SF_COMPARISON",
                      "PLATFORMIO_BUILD_DIR=.pio/comparison-build", "data_sf_policy=fixed_sf7", "data_sf_policy=adaptive"):
            if token not in text:
                errors.append(f"{name}: missing matched comparison setting {token}")

    for figure in (*ALGORITHM_FIGURES, ADR_FIGURE):
        path = root / figure
        if not path.is_file() or not path.read_bytes().startswith(b"\x89PNG\r\n\x1a\n"):
            errors.append(f"{figure}: missing or invalid algorithm PNG")
    for name, guide, protocol_page in zip(READMES, GUIDES, PROTOCOLS):
        text = (root / name).read_text(encoding="utf-8")
        if f"`{firmware}`" not in text or "`probe`" not in text:
            errors.append(f"{name}: secure field candidate version and probe must be visible")
        if not all(f"]({target})" in text for target in (guide, protocol_page)):
            errors.append(f"{name}: link directly to setup and protocol")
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
    expected_capacity_rows = {}
    for case in adaptive_report()["cases"]:
        capacity = case["most_sf9_that_fit"]
        expected_capacity_rows.setdefault(capacity["clients"], []).append(capacity["sf9_clients"])
    for page in PROTOCOLS:
        text = (root / page).read_text(encoding="utf-8")
        for clients, caps in expected_capacity_rows.items():
            row = "| " + " | ".join(map(str, (clients, *caps))) + " |"
            if row not in text.splitlines():
                errors.append(f"{page}: capacity row for {clients} Clients differs from the model")
        for row in extended_sf_rows():
            expected = (f"| SF{row['sf']} | {row['data_air_us'] / 1e6:.3f} | {row['headroom_one_us'] / 1e6:.3f} | "
                        f"{row['max_at_sf_with_others_at_sf7']} |")
            if row["sf"] >= 9 and expected not in text.splitlines():
                errors.append(f"{page}: SF{row['sf']} study row differs from the airtime model")
    secure = secure_report()
    for page in PROTOCOLS:
        lines = set((root / page).read_text(encoding="utf-8").splitlines())
        unit = "秒" if "/zh-CN/" in page else "s"
        for registered in (70, 84, 128):
            cells = [f"{rotation_sweep_s(registered, [sf] * registered):,} {unit}" for sf in range(7, 11)]
            if "| " + " | ".join([str(registered)] + cells) + " |" not in lines:
                errors.append(f"{page}: rotation sweep row for {registered} Clients differs from the model")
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
        if any(r"\operatorname" in block for document in equations for block in document):
            errors.append(f"{pair[0]}: use GitHub-compatible math macros")
    header = (root / "include/project_config.h").read_text(encoding="utf-8")
    if not re.search(r'kFirmwareVersion\[\]\s*=\s*"' + re.escape(firmware) + '"', header):
        errors.append("project_config.h: firmware version differs from VERSION")
    if not re.search(r"kProtocolVersion\s*=\s*" + re.escape(legacy_protocol) + r"\s*;", header):
        errors.append("project_config.h: protocol version differs from PROTOCOL_VERSION")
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
        if environment not in text or "SX1262" not in text:
            errors.append(f"{name}: current board environment or radio missing")
        for found in re.findall(r"pio run -e ([A-Za-z0-9_]+)", text):
            if found not in environments:
                errors.append(f"{name}: unknown build environment {found}")
        if name.endswith("PROGRESS.md"):
            body = (root / name).read_text(encoding="utf-8")
            row = re.search(r"\| (?:Firmware / protocol|固件 / 协议) \| `([^`]+)` / `([^`]+)`", text)
            if adaptive_version and (not row or row.groups() != (firmware, adaptive_version.group(1))):
                errors.append(f"{name}: current firmware/protocol row mismatch")
            wire_versions = dict(re.findall(r"\| `([A-Za-z0-9_]+)` \| (\d+) \|", body))
            if adaptive_version and rotating_version and secure_version and wire_versions != {
                board: legacy_protocol,
                board + "_research": APPROVED_SETTINGS["src/common/protocol/scheduled_protocol.h"]["kVersion"],
                multiclient: protocol,
                adaptive: adaptive_version.group(1),
                rotating: rotating_version.group(1),
                secure_env: secure_version.group(1),
            }:
                errors.append(f"{name}: comparison wire versions differ from firmware")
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
    errors.extend(check_agent_guide(root, firmware, environment))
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
