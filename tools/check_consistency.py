# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Compare the current pages, records and tool limits with the source.

Pages are found by discovery. A check looks for a value, a link or a number
that the source decides, not for a wording.
"""
import argparse
import configparser
import json
from fnmatch import fnmatch
import os
from pathlib import Path
import re
import runpy
import sys
import unicodedata
from urllib.parse import unquote

from model_multiclient import AIRTIME_BUCKETS, FRAME_US, TX_HEADROOM_US

# The complete set of pages under docs/. A new page needs a reason to exist (ADR-110).
LAYOUT = {
    "docs/agents": ("README", "STATE", "HISTORY", "REPO_MAP", "ROLES", "FIRMWARE", "VERIFY"),
    "docs/en": ("ASSURANCE", "BENCH_RUNBOOK", "BUILD_MEMORY", "CI", "CONFIGURATION", "DECISIONS", "ERROR_LOG",
                "EXPERIMENT_PROCEDURES", "OPERATIONS", "RF_PROFILES", "SCHEDULED_LINK", "THREAT_MODEL"),
    "docs/zh-CN": ("BENCH_RUNBOOK", "CONFIGURATION", "OPERATIONS", "RF_PROFILES", "SCHEDULED_LINK", "THREAT_MODEL"),
    "docs/research": ("README", "EXPERIMENTS", "CLAIMS"),
    "docs/references": ("README",),
}
PAGES = tuple(f"{folder}/{name}.md" for folder, names in LAYOUT.items() for name in names)
# English page and Chinese page with the same equations, figures and commands.
READMES = ("README.md", "README.zh-CN.md")
TRANSLATED = (READMES,) + tuple((f"docs/en/{name}.md", f"docs/zh-CN/{name}.md") for name in LAYOUT["docs/zh-CN"])
PROTOCOLS = ("docs/en/SCHEDULED_LINK.md", "docs/zh-CN/SCHEDULED_LINK.md")
RF_PAGES = ("docs/en/RF_PROFILES.md", "docs/zh-CN/RF_PROFILES.md")
REPORT = "docs/research/README.md"
CONFIGURATIONS = ("docs/en/CONFIGURATION.md", "docs/zh-CN/CONFIGURATION.md")
CONTRACT = "AGENTS.md"
CLAUDE = "CLAUDE.md"
AGENT_GUIDE = "docs/agents/README.md"
AGENT_STATE = "docs/agents/STATE.md"
STATUS = "docs/en/ASSURANCE.md"
THREAT_MODEL = "docs/en/THREAT_MODEL.md"
BUILD_MEMORY = "docs/en/BUILD_MEMORY.md"
ERROR_LOG = "docs/en/ERROR_LOG.md"
DECISIONS = "docs/en/DECISIONS.md"
RECORDS = (BUILD_MEMORY, ERROR_LOG, DECISIONS)
# History: may name a removed file, an old value or a closed item.
HISTORY = RECORDS + ("CHANGELOG.md", "docs/agents/HISTORY.md")
# Numbers that were never assigned.
NEVER_ASSIGNED = {"Iteration": {17}, "ERR": {39, 40}, "ADR": {29}}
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
    "src/common/protocol/multiclient_protocol.h": {"kWireVersion": "7", "kScheduleVersion": "4", "kMaxClients": "8", "kAttempts": "4",
                                                  "kRetrySlots": "4", "kAdaptivePeriodUs": str(FRAME_US),
                                                  "kAdaptiveTailUs": "300000", "kRadioGuardUs": "80000",
                                                  "kPopulationLimit": "128"},
    "src/common/protocol/beacon_frame.h": {"kTailUs": "400000", "kSinkBudgetUs": "20000", "kMaxEchoes": "6"},
    "src/common/protocol/secure_wire.h": {"cryptoTxBudgetUs": "40000",
                                         "signingBudgetUs": "200000", "verificationBudgetUs": "300000"},
}
WIRE_HEADER = "src/common/protocol/beacon_frame.h"
WIRE_NAMESPACE = "adaptive_lora::beacon_frame::v10"
WIRE_SETTINGS = {"kWireVersion": "11", "kScheduleVersion": "8", "kFrameUs": "7500000",
                 "kMinFrames": "2", "kMaxFrames": "32", "kMaxEntries": "64", "kListEntries": "62",
                 "kPlainSlots": "128", "kMaxSlots": "216", "kMaxFrameSlots": "32", "kClockGuardUs": "48000",
                 "kOpenBase": "kMaxSlots", "kReservedOpenBase": "kOpenBase + 30", "kReservedOpen": "2",
                 "kRescueEvery": "3", "kRescueSf": "phy::maxDataSf", "kRescueSlot": "kReservedOpenBase"}
RAM_MAX_BYTES = 71_680
SPDX = "SPDX-License-Identifier: GPL-3.0-only"
# The line below it in each source file. NOTICE has the terms, and check_citation() compares the name there.
SOURCES = (".cpp", ".h", ".c", ".inc", ".py", ".sh")
COPYRIGHT = re.compile(r"Copyright \(C\) \d{4}(?:[-, ]+\d{4})* I Gede Bagus Jayendra\. Attribution terms: see NOTICE\b")
# Fallback of each option macro: the default image has none of the experiments on (ERR-153).
OPTION_DEFAULTS = {
    "src/common/protocol/freshness_scheduler.h": {"SCHEDULER": "0"},
    "src/app/multiclient_link.h": {"ROTATION": "0"},
    "src/app/adr_policy.h": {"REQUEST_SF_START": "0", "EARLY_DOWNSHIFT": "0", "SF10_RETRY": "0"},
    "include/project_config.h": {"LOOP_WATCHDOG": "1"},
}
# Work that no agent may take over from the owner (AGENTS.md, boards and RF).
BOARD_WORK_OWNER = "Owner"
# Rules of the earlier format. The experiment engine compiles them as a baseline, and the firmware does not include them.
MODEL_ONLY = ("adr_policy", "freshness_scheduler")
ERROR_STATUS = {"open", "bench", "closed", "superseded"}
# First word of the status in a full entry, and the index word that means the same.
ENTRY_STATUS = {"OPEN": "open", "FIXED": "bench", "CLOSED": "closed", "WONTFIX": "closed"}
CODE = (".cpp", ".h", ".c", ".py", ".sh", ".ini", ".yml", ".ld")
START = "<!-- current-state:start -->"
END = "<!-- current-state:end -->"
MACRO = re.compile(r"\bADAPTIVE_LORA_[A-Z0-9_]+\b")
COMMAND = re.compile(r"(?:^|\s)(?:pio\s+(?:run|test|device)|\S*python\S*\s+(?:-m\s+)?tools[./])")
SKIPPED_FOLDERS = {"node_modules", "__pycache__", "build", "dist", "artifacts", "paper-references"}


def current_text(text):
    if text.count(START) != 1 or text.count(END) != 1 or text.index(END) < text.index(START):
        raise ValueError("current-state markers must form one ordered pair")
    return text.split(START, 1)[1].split(END, 1)[0]


def markdown_pages(root):
    """Every Markdown file of the tree, without build output and private folders."""
    found = []
    for folder, names, files in os.walk(root):
        names[:] = sorted(name for name in names
                          if (not name.startswith(".") or name == ".github") and name not in SKIPPED_FOLDERS)
        found.extend(Path(folder, name).relative_to(root).as_posix() for name in files if name.endswith(".md"))
    return sorted(found)


def split_fences(text):
    """The lines outside fenced blocks, and the blocks as (language, body)."""
    outside, blocks, mark = [], [], None
    for line in text.splitlines():
        fence = re.match(r"\s*(```+|~~~+)\s*(\w*)", line)
        if mark is None and fence:
            mark, body = fence[1], []
            blocks.append((fence[2].lower(), body))
        elif mark is not None and fence and fence[1].startswith(mark) and not fence[2]:
            mark = None
        elif mark is None:
            outside.append(line)
        else:
            body.append(line)
    return outside, [(language, "\n".join(body)) for language, body in blocks]


def prose(text):
    """The text without fenced blocks and inline code, where a link is not a link."""
    return re.sub(r"`[^`\n]*`", "", "\n".join(split_fences(text)[0]))


def link_targets(text):
    text = prose(text)
    return (re.findall(r"\]\(\s*<?([^\s)>]+)>?(?:\s+\"[^\"]*\")?\s*\)", text)
            + re.findall(r"^\[[^\]]+\]:\s+(\S+)", text, re.M)
            + re.findall(r"<(?:img|a)\b[^>]*?\b(?:src|href)=\"([^\"]+)\"", text))


def images(text):
    """Local images of a page in their order, in Markdown or HTML form."""
    found = re.findall(r"!\[[^\]]*\]\(([^\s)]+)[^)]*\)|<img\b[^>]*?\bsrc=\"([^\"]+)\"", prose(text))
    return [first or second for first, second in found]


def equations(text):
    return [body for language, body in split_fences(text)[1] if language == "math"]


def commands(text):
    """Command lines of the fenced blocks and table cells, without prompt and comment."""
    lines = [span for line in split_fences(text)[0] if line.lstrip().startswith("|")
             for span in re.findall(r"`([^`]+)`", line) if COMMAND.search(span)]
    for _, body in split_fences(text)[1]:
        for line in body.splitlines():
            line = re.sub(r"\s+#.*$", "", line.strip().removeprefix("$ "))
            if COMMAND.search(line):
                lines.append(line)
    return lines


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
    found, counts = set(), {}
    for line in split_fences(text)[0]:
        found.update(re.findall(r'<a\s+(?:name|id)="([^"]+)"', line))
        heading = re.match(r"^#{1,6}\s+(.*?)\s*#*\s*$", line)
        if heading:
            base = heading_slug(heading.group(1))
            seen = counts.get(base, 0)
            counts[base] = seen + 1
            found.add(base if not seen else f"{base}-{seen}")
    return found


def record_numbers(root):
    """Iteration, ERR and ADR numbers of the records, from full entries and index rows."""
    numbers = {}
    for name, kind, row in ((BUILD_MEMORY, "Iteration", r"^\| (\d+) \|"), (ERROR_LOG, "ERR", r"^\| ERR-(\d+) \|"),
                            (DECISIONS, "ADR", r"^\| ADR-(\d+) \|")):
        text = (root / name).read_text(encoding="utf-8")
        # Other tables of a record repeat numbers. Only the index defines them.
        index = re.search(r"^## Index.*?\n(.*?)(?=^## |\Z)", text, re.M | re.S)
        entry = rf"^## {kind}[ -](\d+)"
        numbers[kind] = [int(n) for n in re.findall(entry, text, re.M) + re.findall(row, index[1] if index else "", re.M)]
    return numbers


def check_error_index(tables, index):
    """The status of an index row or a full entry agrees with the tables of open and of board errors."""
    errors = []
    current, _, board = tables.partition("\n## Fixed on the host")
    listed = {"open": set(re.findall(r"^\| ERR-(\d+)", current, re.M)),
              "bench": {number for cell in re.findall(r"^\| B[^|]*\|([^|]*)\|", board, re.M)
                        for number in re.findall(r"ERR-(\d+)", cell)}}
    rows, *entries = re.split(r"^## ", index, flags=re.M)
    stated = re.findall(r"^\| ERR-(\d+) \|.*\| *([^|]*?) *\|$", rows, re.M)
    for entry in entries:
        head = re.match(r"ERR-(\d+)", entry)
        word = re.search(r"\bStatus\s+(OPEN|FIXED\s+—\s+UNVERIFIED|CLOSED|WONTFIX)\b", entry)
        if head:
            stated.append((head[1], ENTRY_STATUS.get(word[1].split()[0], "") if word else "missing"))
    for number, status in stated:
        where = {name for name, found in listed.items() if number in found}
        if status not in ERROR_STATUS or where != {status} & set(listed):
            errors.append(f"{ERROR_LOG}: ERR-{number} has the status {status} and is in {sorted(where) or 'no table'}")
    return errors


def check_records(root, numbers):
    """Each number exactly once, no gap, and no citation of a number or open item that does not exist."""
    errors = []
    for (kind, found), name in zip(numbers.items(), RECORDS):
        expected = set(range(0 if kind == "Iteration" else 1, max(found, default=0) + 1)) - NEVER_ASSIGNED[kind]
        for number in sorted(expected - set(found)):
            errors.append(f"{name}: {kind} {number:03d} has no entry and no index row")
        for number in sorted({n for n in found if found.count(n) > 1}):
            errors.append(f"{name}: {kind} {number:03d} appears more than once")
        for number in sorted(set(found) & NEVER_ASSIGNED[kind]):
            errors.append(f"{name}: {kind} {number:03d} was never assigned")
    items = {"B": set(), "H": set(), "TD": set()}
    for heading in re.findall(r"^- \*\*(.+?)\*\*", (root / AGENT_STATE).read_text(encoding="utf-8"), re.M | re.S):
        for kind, number in re.findall(r"\b([BH])(\d+)\b", heading.split(".")[0]):
            items[kind].add(number)
    items["TD"].update(re.findall(r"^\| TD(\d+) \|", (root / STATUS).read_text(encoding="utf-8"), re.M))
    known = {kind: set(found) | NEVER_ASSIGNED[kind] for kind, found in numbers.items()}
    for name in markdown_pages(root):
        text = (root / name).read_text(encoding="utf-8")
        # The state table names the next free numbers. check_agent_guide() compares it.
        text = re.sub(r"^\| Next numbers \|.*$", "", text, flags=re.M) if name == AGENT_STATE else text
        for kind in ("ERR", "ADR"):
            for number in sorted({int(n) for n in re.findall(rf"\b{kind}-(\d{{3}})\b", text)} - known[kind]):
                errors.append(f"{name}: {kind}-{number:03d} is not in the records")
        if name == ERROR_LOG:  # Its two tables name open work, the entries are history.
            text, _, index = text.partition("\n## Index")
            errors.extend(check_error_index(text, index))
        elif name in HISTORY or not name.startswith(("docs/", "README")):
            continue
        if name == AGENT_STATE:  # "Open work" names the retired numbers.
            text = re.sub(r"^## Open work\n.*?(?=^### )", "", text, flags=re.M | re.S)
        for kind, defined in items.items():
            if kind == "B" and name in (THREAT_MODEL, "docs/zh-CN/THREAT_MODEL.md"):
                continue  # B1 to B6 are trust boundaries there.
            for number in sorted(set(re.findall(rf"(?<![\w-]){kind}(\d+)\b", prose(text))) - defined, key=int):
                home = STATUS if kind == "TD" else AGENT_STATE
                errors.append(f"{name}: open item {kind}{number} is not in {home}")
    return errors


def check_agent_guide(root, firmware, environment, wire, schedule, numbers):
    """The entry points, page index and STATE table of docs/agents."""
    errors = []
    guide_path = root / AGENT_GUIDE
    guide = guide_path.read_text(encoding="utf-8")
    linked = {(guide_path.parent / target.split("#", 1)[0]).resolve() for target in link_targets(guide)}
    for page in sorted((root / "docs/agents").rglob("*.md")):
        if page != guide_path and page.resolve() not in linked:
            errors.append(f"{AGENT_GUIDE}: page {page.relative_to(root).as_posix()} is missing from the guide")
    if f"]({AGENT_GUIDE}" not in (root / CONTRACT).read_text(encoding="utf-8"):
        errors.append(f"{CONTRACT}: link the agent guide")
    if "@AGENTS.md" not in (root / CLAUDE).read_text(encoding="utf-8").splitlines():
        errors.append(f"{CLAUDE}: must import AGENTS.md")
    text = (root / AGENT_STATE).read_text(encoding="utf-8")
    block = re.search(r"<!-- state:start -->(.*?)<!-- state:end -->", text, re.S)
    rows = dict(re.findall(r"^\| ([^|]+?) \| (.+?) \|$", block[1], re.M)) if block else {}
    iteration, fault, decision = (max(found, default=0) for found in numbers.values())
    expected = {
        "Firmware": f"`{firmware}`",
        "Default build": f"`{environment}`",
        "Wire version": f"`{wire}`",
        "Schedule revision": f"`{schedule}`",
        "Work on boards": BOARD_WORK_OWNER,
        "Last iteration": f"{iteration:03d}",
        "Last error entry": f"ERR-{fault:03d}",
        "Last decision": f"ADR-{decision:03d}",
        "Next numbers": f"Iteration {iteration + 1:03d}, ERR-{fault + 1:03d}, ADR-{decision + 1:03d}",
    }
    for field, value in expected.items():
        if rows.get(field) != value:
            errors.append(f"{AGENT_STATE}: {field} must be {value}, found {rows.get(field, 'nothing')}")
    return errors


def check_links(root):
    """Local links and anchors, and file paths in source and workflows."""
    errors, cache = [], {}
    for name in markdown_pages(root):
        path = root / name
        for target in sorted(set(link_targets(path.read_text(encoding="utf-8")))):
            if re.match(r"[a-z][a-z0-9+.-]*:", target, re.I):
                continue  # External addresses are not opened.
            file_part, _, fragment = target.partition("#")
            destination = path.parent / unquote(file_part) if file_part else path
            if not destination.exists():
                errors.append(f"{name}: broken relative link {file_part}")
            elif (destination.resolve().is_relative_to(root / "logs") and not destination.is_file()
                  and (name in RECORDS + (STATUS,) or destination.suffix)):
                errors.append(f"{name}: log link must name a file: {file_part}")
            elif fragment and destination.suffix == ".md":
                key = destination.resolve()
                if key not in cache:
                    cache[key] = anchors(destination.read_text(encoding="utf-8"))
                if unquote(fragment) not in cache[key]:
                    errors.append(f"{name}: broken anchor {target}")
    for path in [root / "platformio.ini", *(p for folder in ("src", "include", "test", "tools", ".github")
                                            for p in sorted((root / folder).rglob("*")))]:
        if path.suffix in CODE and path.is_file() and path.name != "test_check_consistency.py":
            text = path.read_text(encoding="utf-8")
            for page in sorted(set(re.findall(r"\bdocs/[\w./-]+\.md\b", text))):
                if not (root / page).is_file():
                    errors.append(f"{path.relative_to(root).as_posix()}: names the missing page {page}")
    for path in sorted((root / ".github/workflows").glob("*.yml")):
        text = path.read_text(encoding="utf-8")
        invocations = re.findall(
            r"\b(?:bash|sh|python3?)\s+(?:-m\s+(tools[\w.]+)|(tools/[\w./-]+\.(?:py|sh)))\b",
            text,
        )
        for module, script in sorted(set(invocations)):
            name = script or module.replace(".", "/") + ".py"
            if not (root / name).is_file():
                errors.append(f"{path.relative_to(root)}: command names the missing tool {name}")
    return errors


def check_names(root):
    """Paths, suites and test cases that the agent pages and the requirements table name exist."""
    errors = []
    folders = [root / name for name in ("src", "include", "test", "tools", ".github")]
    paths = [path for folder in folders for path in folder.rglob("*") if "__pycache__" not in path.parts]
    names = {path.name for path in paths}
    cases = "\n".join(path.read_text(encoding="utf-8") for path in paths
                      if path.suffix in (".cpp", ".h", ".py") and path.is_relative_to(root / "test"))
    pages = {name: "\n".join(split_fences((root / name).read_text(encoding="utf-8"))[0])
             for name in PAGES if name.startswith("docs/agents/")}
    for name, text in pages.items():
        for token in sorted(set(re.findall(r"`([^`\s]+)`", text))):
            if re.match(r"(src|include|test|tools|docs|logs|\.github)/", token):
                found = (root / token).exists() or any(root.glob(token))
            elif re.fullmatch(r"test_[\w*]+(\.py)?|\w+\.(py|h|cpp)", token):
                found = any(fnmatch(name, token) for name in names)
            else:
                continue
            if not found:
                errors.append(f"{name}: `{token}` does not exist")
    section = re.search(r"^## Requirements\n(.*?)(?=^## )", (root / STATUS).read_text(encoding="utf-8"), re.M | re.S)
    for row in re.findall(r"^\| R\d.*$", section[1] if section else "", re.M):
        cells = row.split(" | ")
        for token in re.findall(r"`(\w+(?:[\w*./]*))`", cells[3] if len(cells) > 3 else ""):
            if not (any(fnmatch(name, token) for name in names) or (root / token).exists()
                    or re.search(rf"\b{re.escape(token)}\b", cases)):
                errors.append(f"{STATUS}: {cells[0].strip('| ')} names the missing test {token}")
    return errors


def check_status_evidence(root, status):
    """The sizes and test counts of the status table are those of the logs that its rows link."""
    errors = []
    for row in status.splitlines():
        for target in link_targets(row):
            path = (root / STATUS).parent / target
            if not target.endswith(".log") or not path.is_file():
                continue
            log = path.read_text(encoding="utf-8", errors="replace")
            stated = [f"{int(value):,} B" for value in re.findall(r"\(used (\d+) bytes from", log)]
            stated += [f"{passed}/{total}" for total, passed in re.findall(r"(\d+) test cases: (\d+) succeeded", log)]
            stated += [f"{total}/{total}" for total in re.findall(r"^Ran (\d+) tests? in .*\s+OK\b", log, re.M)]
            if not stated or set(re.findall(r"^Exit code: (\d+)", log, re.M)) != {"0"}:
                errors.append(f"{STATUS}: {path.name} shows no passed run")
            for value in sorted(set(stated)):
                if value not in row:
                    errors.append(f"{STATUS}: {path.name} gives {value}")
    return errors


# How a page names a partition in the sentence before the command that erases it.
ERASED_REGION = re.compile(r"`(alora_nvs|alora_fifo|nvs|coredump)`|(waiting samples|等待发送的样本)|(core dump|核心转储)")
ERASE = re.compile(r"\berase-region (0x[0-9a-fA-F]+) (0x[0-9a-fA-F]+)|`(0x[0-9a-fA-F]+)`[,、]\s*`(0x[0-9a-fA-F]+)`")


def check_erase_commands(name, text, partitions):
    """An erase command has the range of the partition that its section named last before it."""
    errors = []
    for command in ERASE.finditer(text):
        start, size = (int(value, 0) for value in command.groups() if value)
        section = text[text.rfind("\n#", 0, command.start()) + 1:command.start()]
        named = [found[1] or ("alora_fifo" if found[2] else "coredump") for found in ERASED_REGION.finditer(section)]
        if not named or partitions.get(named[-1]) != (start, size):
            errors.append(f"{name}: erase of {start:#x} {size:#x} is not the partition that the text before it names, "
                          f"{named[-1] if named else 'none'}")
    return errors


def flash_partitions(root):
    """The name and range of each partition, and the partition table."""
    rows = [[cell.strip() for cell in line.split(",")]
            for line in (root / PARTITIONS).read_text(encoding="utf-8").splitlines()
            if line.strip() and not line.lstrip().startswith("#")]
    partitions = {row[0]: (int(row[3], 0), int(row[4], 0)) for row in rows if len(row) >= 5}
    return {"partition table": (0x8000, 0xc00), **partitions}


def with_imports(script):
    """A script and the modules beside it that it imports, where an option can be read."""
    source = script.read_text(encoding="utf-8")
    words = set(re.findall(r"\w+", " ".join(re.findall(r"^(?:from|import) .*$", source, re.M))))
    beside = [path for path in sorted(script.parent.glob("*.py")) if path.stem in words and path != script]
    return "\n".join([source, *(path.read_text(encoding="utf-8") for path in beside)])


def check_commands(root, environments, monitor):
    """Commands on current pages and in the workflows name real builds, tools, options and flash ranges."""
    errors, partitions = [], flash_partitions(root)
    for path in sorted((root / ".github/workflows").glob("*.yml")):
        name, text = path.relative_to(root).as_posix(), path.read_text(encoding="utf-8")
        for found in (re.findall(r"\bpio (?:run|test)\b.*?\s-e ([A-Za-z0-9_]+)", text)
                      + re.findall(r"^\s*(?:- )?(?:FIRMWARE_ENV|preset): (?:.*')?(\w+)", text, re.M)):
            if found not in environments:
                errors.append(f"{name}: unknown build environment {found}")
        # PlatformIO runs nothing and exits 0 for a suite that does not exist.
        for found in sorted(set(re.findall(r"(?<![\w-])-[fi] (test_\w+)", text))):
            if not (root / "test" / found).is_dir():
                errors.append(f"{name}: unknown test suite {found}")
    for name in markdown_pages(root):
        if name in HISTORY or name.startswith("logs/"):
            continue
        text = (root / name).read_text(encoding="utf-8")
        errors.extend(check_erase_commands(name, text, partitions))
        for start, size in re.findall(r"\bread-flash (0x[0-9a-fA-F]+) (0x[0-9a-fA-F]+)", text):
            if (int(start, 0), int(size, 0)) not in partitions.values():
                errors.append(f"{name}: read-flash {start} {size} is no partition")
        for line in commands(text):
            for found in re.findall(r"\bpio (?:run|test)\b.*?\s-e ([A-Za-z0-9_]+)", line):
                if found not in environments:
                    errors.append(f"{name}: unknown build environment {found}")
            for baud in re.findall(r"\bpio device monitor\b.*?--baud (\d+)", line):
                if baud != monitor:
                    errors.append(f"{name}: the monitor speed is {monitor}, not {baud}")
            tool = re.search(r"python\S*\s+(?:-m\s+(tools[\w.]+)|(tools/[\w/]+\.py))", line)
            if tool:
                script = tool[2] or tool[1].replace(".", "/") + ".py"
                if not (root / script).is_file():
                    errors.append(f"{name}: command names the missing tool {script}")
                    continue
                source = with_imports(root / script)
                for option in re.findall(r"\s(--[a-z][a-z0-9-]+)", line[tool.end():].split("|")[0].split("&&")[0]):
                    if f'"{option}"' not in source:
                        errors.append(f"{name}: {script} has no option {option}")
    return errors


def check_translations(root):
    """Chinese pages repeat the equations, figures and commands of the English page."""
    errors = []
    for english, chinese in TRANSLATED:
        pair = [(root / name).read_text(encoding="utf-8") for name in (english, chinese)]
        for what, extract in (("equations", equations),
                              ("figures", images), ("commands", commands)):
            first, second = map(extract, pair)
            if first != second:
                differing = next((a or b for a, b in zip(first + [""], second + [""]) if a != b), "")
                errors.append(f"{chinese}: {what} differ from {english} ({differing.strip().splitlines()[0][:80]})"
                              if differing.strip() else f"{chinese}: {what} differ from {english}")
    return errors


def check_stated_values(root, firmware, wire, schedule, period, group):
    """Versions, settings and printed values on every current page are those of the firmware (ERR-112)."""
    errors = []
    printed = {"fw": firmware, "protocol": wire, "schedule_version": schedule, "period_us": period, "max_group": group}
    versions = ((r"(?<![\w.])(\d+\.\d+\.\d+-(?:alpha|beta|rc)\.\d+)", firmware, "firmware version"),
                (r"\b(?:schedule\s+revision|调度版本)\s+(\d+)", schedule, "schedule revision"),
                (r"\brole\s+record\s+schema\s+(\d+)", APPROVED_SETTINGS["include/project_config.h"]["kConfigSchema"],
                 "role record schema"))
    network = APPROVED_SETTINGS["src/common/config/device_config.h"]
    project, radio = APPROVED_SETTINGS["include/project_config.h"], APPROVED_SETTINGS["include/radio_config.h"]
    defaults = {"network-id": network["networkId"], "node-id": network["nodeId"], "gateway-id": network["gatewayId"],
                "hello-interval-ms": project["kDefaultHelloIntervalMs"], "frequency-khz": radio["defaultFrequencyKhz"],
                "tx-power-dbm": radio["defaultTxPowerDbm"], "payload-bytes": project["kDefaultPayloadCeiling"]}
    for name in markdown_pages(root):
        if name in HISTORY or name.startswith(("logs/", "tools/")):
            continue
        text = (root / name).read_text(encoding="utf-8")
        for pattern, value, what in versions:
            for found in sorted(set(re.findall(pattern, text)) - {value}):
                errors.append(f"{name}: the {what} is {value}, not {found}")
        for number, line in enumerate(text.splitlines(), 1):
            stated = re.findall(r"\b(fw|protocol|schedule_version|period_us|max_group)=(\d[\w.-]*)", line)
            cell = re.match(r"\s*\|.*`(protocol|schedule_version|period_us|max_group)`.*\| *`(\d+)`[^|`]*\|\s*$", line)
            for token, value in stated + ([cell.groups()] if cell else []):
                if value.rstrip(".-") != printed[token]:
                    errors.append(f"{name}:{number}: {token} {value}, the firmware prints {printed[token]}")
    for name in CONFIGURATIONS:
        text = (root / name).read_text(encoding="utf-8")
        rows = re.findall(r"^\|[^|]*\| `([\w-]+)` \|[^|]*\|[^|]*\| (\d[\d,]*)", text, re.M)
        rows += [(field.replace("_", "-").replace("interval-ms", "hello-interval-ms"), value) for field, value in
                 re.findall(r"^\| `(payload_bytes|interval_ms)` \|.*?(?:default|默认) (\d+)", text, re.M)]
        for key in sorted(set(defaults) - {key for key, _ in rows}):
            errors.append(f"{name}: no default for {key}")
        for key, value in rows:
            if value.replace(",", "") != defaults.get(key, value):
                errors.append(f"{name}: the default of {key} is {defaults[key]}, not {value}")
    for folder, label in (("en", "Wire version"), ("zh-CN", "空口版本")):
        name = f"docs/{folder}/SCHEDULED_LINK.md"
        if f"\n| 2 | 1 | {label} | {wire} | {wire} |\n" not in (root / name).read_text(encoding="utf-8"):
            errors.append(f"{name}: the header table must give wire version {wire} for Beacon and DATA")
    previous_wire = int(wire) - 1
    for folder, phrase in (("en", rf"wire\s+v{previous_wire}\s+or\s+older"),
                           ("zh-CN", rf"空口\s+v{previous_wire}\s+或更早")):
        name = f"docs/{folder}/BENCH_RUNBOOK.md"
        if not re.search(phrase, (root / name).read_text(encoding="utf-8")):
            errors.append(f"{name}: last incompatible wire is v{previous_wire}")
    return errors


def check_copies(root):
    """Rescue slot, span rules, queue, flash limit and log names have copies in the engine, the tools and the pages."""
    def read(name):
        return (root / name).read_text(encoding="utf-8")

    def number(name, key, after=""):
        match = re.search(rf"\b{key}\s*=\s*([0-9.]+)f?\s*[;,]", read(name).partition(after)[2] if after else read(name))
        return float(match.group(1)) if match else None

    engine, rules = "tools/experiments/engine/v8_schedule.inc", "src/common/protocol/span_schedule.h"
    every, start, end = (number(WIRE_HEADER, key) for key in ("kRescueEvery", "kRescueFromUs", "kRescueUntilUs"))
    rescue = {key: number(WIRE_HEADER, key) for key in (
        "kRescueLongUs", "kOftenPercent", "kSeldomPercent", "kLoad", "kDriftChangePpm", "kDriftLeastUs", "kBits"
    )}
    queue = number("include/project_config.h", "kPayloadQueueDepth")
    limits = {key: number(rules, key, "struct Rules {")
              for key in ("load", "margin", "steady", "open", "turnMin", "turnMax", "quiet", "steadyMax")}
    flash = json.loads(read("tools/ci/size_budget.json"))["flash"]["max_bytes"]
    source = {"kRescueEvery": every, "kRescueFromUs": start, "kRescueUntilUs": end, "kPayloadQueueDepth": queue, **limits, **rescue}
    lost = [name for name, value in source.items() if value is None]
    if lost:
        return [f"check_copies cannot read {name} in the firmware" for name in lost]
    errors = []
    span = runpy.run_path(str(root / "tools/model_span_frame.py"))
    scorer = runpy.run_path(str(root / "tools/bench_acceptance.py"))
    drift = number("src/common/protocol/multiclient_protocol.h", "kClockDriftPpm")
    search = "tools/experiments/bounds/wait_search.cpp"
    for name, found, value in (
            ("tools/model_span_frame.py: RESCUE_EVERY", span["RESCUE_EVERY"], every),
            ("tools/model_span_frame.py: rescue rule bits", span["header_bits"](11) - span["header_bits"](10), rescue["kBits"]),
            ("tools/model_span_frame.py: RESCUE_FROM_US", span["RESCUE_FROM_US"], start),
            ("tools/model_span_frame.py: RESCUE_US", span["RESCUE_US"], end),
            ("tools/model_span_frame.py: DRIFT_PPM", span["DRIFT_PPM"], drift),
            (f"{engine}: kLateEvery", number(engine, "kLateEvery"), every),
            (f"{engine}: kRescueFromS", number(engine, "kRescueFromS"), start / 1e6),
            (f"{engine}: kRescueUntilS", number(engine, "kRescueUntilS"), end / 1e6),
            ("tools/bench_acceptance.py: QUEUE_DEPTH", scorer["QUEUE_DEPTH"], queue),
            *((f"{search}: {key}", number(search, rf"r\.{key}"), value) for key, value in limits.items())):
        if found != value:
            errors.append(f"{name} must be {value:g}, as in the firmware")

    # A page writes 0.8 as 0.8 in a formula and as 80 % in a sentence.
    times = (f"{start / 1e6:,.0f} s", f"{end / 1e6:,.0f} s")
    words = {8: ("eight", "八")}.get(int(queue), (f"{queue:g}",) * 2)
    algorithm = "docs/research/figures/adaptive-algorithm.tex"
    hours = rescue["kRescueLongUs"] / 3.6e9
    baseline = rescue["kDriftLeastUs"] / 1e6
    ppm = rescue["kDriftChangePpm"]
    often, seldom = rescue["kOftenPercent"], rescue["kSeldomPercent"]
    silent = {2: ("two", "两个")}.get(rescue["kLoad"], (f"{rescue['kLoad']:g}",) * 2)
    for page, texts in (
            (PROTOCOLS[0], (*times, f"a multiple of {every:g},", f"gives {hours:g} h", f"at least {baseline:g} s",
                            f"{ppm:g} ppm for later change", rf"{ppm:g}\cdot10^{{-6}}",
                            f"at {often:g} % or more silent", f"cleared below {seldom:g} %",
                            f"at most {silent[0]} silent Clients")),
            (PROTOCOLS[1], (*times, f"帧号为 {every:g} 的倍数", f"达到 {hours:g} h", f"至少相隔 {baseline:g} s",
                            f"变化的 {ppm:g} ppm", rf"{ppm:g}\cdot10^{{-6}}",
                            f"静默比例达到 {often:g} %", f"低于 {seldom:g} %", f"最多有{silent[1]}静默客户端")),
            (REPORT, (f"{start / 1e6:.0f} to {end / 1e6:,.0f} s | $`k\\bmod{every:g}=0`$", f"each {every:g}rd frame",
                      f"The limits of {limits['load'] * 100:g} % and {limits['margin']:g}",
                      f"$`g_{{\\mathrm{{s}}}}`$ is {limits['steady']:g},", f"only where {limits['open']:g} open slots")),
            (algorithm, (rf"$S<{limits['load']:g}\,F", f"is above {limits['margin']:g} times the best",
                         rf"\texttt{{often}}$ or $k'\bmod{every:g}=0$",
                         f"let $T={end / 1e6:,.0f}".replace(",", "{,}"), f"at most {hours:g} h",
                         rf"{start / 1e6:g}\ \mathrm{{s}}<a\le T", r"chance $2^{-(1+\texttt{shift})}$")),
            ("docs/en/OPERATIONS.md", (f"The queue in flash holds {words[0]} records",)),
            ("docs/zh-CN/OPERATIONS.md", (f"闪存队列可存{words[1]}条记录",)),
            *((page, (f"{flash:,} B",)) for page in CONFIGURATIONS)):
        text = " ".join(read(page).split())
        errors += [f"{page}: must state \"{wanted}\", as in the source" for wanted in texts if wanted not in text]

    # The tools find a line by its event name. A name that the firmware does not print finds nothing, without an error.
    prefix = f"V{WIRE_SETTINGS['kWireVersion']}_"
    printed = {name for source in ("src/app/multiclient_link.cpp", "src/app/firmware_runtime.cpp")
               for name in re.findall(rf"\b{prefix}([A-Z_]+)", read(source))}
    for tool in ("tools/capture_join.py", "tools/bench_acceptance.py"):
        for name in sorted(set(re.findall(rf"(?:\bV\{{wire\}}_|\b{prefix})([A-Z_]+)", read(tool))) - printed):
            errors.append(f"{tool}: the firmware prints no event {prefix}{name}")
    return errors


def check_stated_limits(root):
    """Frame timing, frame capacity, RF profiles and setting ranges state the limits of the firmware."""
    errors, times = [], {}
    for name in ("secure_wire.h", "multiclient_protocol.h", "beacon_frame.h"):
        source = (root / "src/common/protocol" / name).read_text(encoding="utf-8")
        for key, value in re.findall(r"^constexpr uint32_t (\w+Us) = ([\w\s:+*/]+);", source, re.M):
            times[key] = eval(value.replace("secure::", "").replace("/", "//"), {}, times)  # Trusted source.
    launch = times["kLaunchUs"]
    frame = runpy.run_path(str(root / "tools/model_beacon_frame.py"))
    span = runpy.run_path(str(root / "tools/model_span_frame.py"))
    guard = times["kDataSlotGuardUs"] + times["kClockGuardUs"]
    scorer = runpy.run_path(str(root / "tools/bench_acceptance.py"))["LAUNCH_US"]
    copies = [(f"tools/model_beacon_frame.py: {name}", frame[name], value) for name, value in (
        ("LAUNCH_US", launch), ("VERIFY_US", times["kVerifyGapUs"]), ("RX_WORK_US", times["kRxWorkUs"]),
        ("RETUNE_US", times["kRetuneLeadUs"]), ("TAIL_US", times["kTailUs"]), ("PREPARE_US", times["kPrepareUs"]),
        ("FRAME_US", FRAME_US))]
    copies += [(f"tools/bench_acceptance.py: LAUNCH_US {event}", value, launch) for event, value in scorer.items()]
    for model_key, wire_key, builder_key in (
        ("FRAME_US", "kFrameUs", "kFrameUs"), ("MIN_FRAMES", "kMinFrames", "kMinFrames"),
        ("MAX_FRAMES", "kMaxFrames", "kMaxFrames"), ("MAX_ENTRIES", "kMaxEntries", "kEntries"),
        ("MAX_SLOTS", "kPlainSlots", "kSlots"), ("GROUP_SLOTS", "kMaxSlots", "kGroupSlots"), ("MAX_FRAME_SLOTS", "kMaxFrameSlots", "kFrameSlots"),
    ):
        approved = int(WIRE_SETTINGS[wire_key])
        copies.append((f"tools/model_span_frame.py: {model_key}", span[model_key], approved))
        found = header_number(root, "src/common/protocol/span_schedule.h", builder_key)
        copies.append((f"span_schedule.h: {builder_key}", found, approved))
    copies.extend((("tools/model_span_frame.py: CLOCK_GUARD_US", span["CLOCK_GUARD_US"], times["kClockGuardUs"]),
                   ("tools/model_span_frame.py: MAX_ECHOES", span["MAX_ECHOES"], int(
                       APPROVED_SETTINGS[WIRE_HEADER]["kMaxEchoes"]))))
    errors += [f"{name} must be {value}, as in the firmware" for name, found, value in copies if found != value]
    fixed = times["kBeaconLaunchUs"] + times["kVerifyGapUs"] + times["kTailUs"] + times["kPrepareUs"]
    payload = int(APPROVED_SETTINGS["include/project_config.h"]["kDefaultPayloadCeiling"])
    base_guard = times["kDataSlotGuardUs"]
    clock_step = times["kClockGuardUs"] / int(WIRE_SETTINGS["kMaxFrames"])
    table_guard = rf"+{base_guard // 1000}\ \mathrm{{ms}}+{clock_step / 1000:g}\,(f+1)\ \mathrm{{ms}}"
    for page in PROTOCOLS + RF_PAGES:
        text = (root / page).read_text(encoding="utf-8")
        if f"{guard // 1000} ms" not in text:
            errors.append(f"{page}: the slot guard is {guard // 1000} ms")
    if table_guard not in (root / REPORT).read_text(encoding="utf-8"):
        errors.append(f"{REPORT}: the table guard must state {table_guard}")
    longest = span["airtime_us"](span["PACKET_LIMIT"], span["Phy"](sf=span["BEACON_SF"]))
    for page in PROTOCOLS:
        text = (root / page).read_text(encoding="utf-8")
        if table_guard not in text:
            errors.append(f"{page}: the table guard must state {table_guard}")
        last_table_slot = int(WIRE_SETTINGS["kMaxSlots"]) - 1
        first_open = last_table_slot + 1
        first_reserved = first_open + 30
        slot_range = (rf"0 (?:to|至) {last_table_slot}.*{first_open} (?:to|至) {first_reserved - 1}"
                      rf".*{first_reserved}[,、] ?{first_reserved + 1}.*(?:{first_reserved} at SF10|SF10 的 {first_reserved})")
        if not re.search(slot_range, text):
            errors.append(f"{page}: the DATA header must state the wire v11 slot numbers")
        if rf"+{fixed // 1000}\ \mathrm{{ms}}" not in text:
            errors.append(f"{page}: the fixed frame time is {fixed // 1000} ms")
        for name in ("kVerifyGapUs", "kTailUs"):
            if f"{times[name] // 1000} ms" not in text:
                errors.append(f"{page}: {name} is {times[name] // 1000} ms")
        for sf in range(7, 11):
            slot = span["slot_us"]
            capacity = span["slots_in_frame"]
            row = (f"| {sf} | {span['data_us'](payload, sf) / 1000:.3f} | {slot(payload, sf, offset=0) / 1000:.3f} | "
                   f"{slot(payload, sf) / 1000:.3f} | {capacity(payload, sf, longest, offset=0)} | "
                   f"{capacity(payload, sf, offset=1)} | {capacity(payload, sf)} |")
            if row not in text:
                errors.append(f"{page}: the capacity row of SF{sf} must be {row}")
    regional = runpy.run_path(str(root / "tools/regional_profiles.py"))
    tool = runpy.run_path(str(root / "tools/secure_provision.py"))
    for page in RF_PAGES:
        text = (root / page).read_text(encoding="utf-8").replace("−", "-")
        for name, profile in regional["PROFILES"].items():
            row = re.search(rf"^\| `{name}`[,，]\s*(\d+) \|(.*)$", text, re.M)
            power = re.search(r"\| (-?[\d.]+) / (-?[\d.]+) dBm", row[2]) if row else None
            duty = re.search(r"(?:Duty cycle|占空比) ([\d.]+) %", row[2]) if row else None
            limits = [round(float(value) * 10) for value in power.groups()] if power else []
            ppm = round(float(duty[1]) * 10000) if duty else regional["NO_DUTY_LIMIT"]
            if (not row or int(row[1]) != profile["revision"] or limits != list(profile["eirp_ddbm"].values())
                    or {ppm} != set(profile["duty_ppm"].values())):
                errors.append(f"{page}: revision, EIRP or duty limit of {name} differs from tools/regional_profiles.py")
    ranges = {"hello-interval-ms": "INTERVAL_MS", "frequency-khz": "FREQUENCY_KHZ", "tx-power-dbm": "TX_POWER_DBM",
              "payload-bytes": "PAYLOAD_BYTES"}
    budget_path = "tools/ci/size_budget.json"
    budget = json.loads((root / budget_path).read_text(encoding="utf-8"))
    if budget["ram"]["max_bytes"] != RAM_MAX_BYTES:
        errors.append(f"{budget_path}: RAM limit must be {RAM_MAX_BYTES:,} B")
    for page in CONFIGURATIONS:
        text = (root / page).read_text(encoding="utf-8").replace("−", "-").replace(",", "")
        if f"{RAM_MAX_BYTES} B" not in text:
            errors.append(f"{page}: RAM limit must be {RAM_MAX_BYTES:,} B")
        for key in ("kMaxFrames", "kMaxEntries", "kPlainSlots", "kMaxSlots"):
            if not re.search(rf"^\|[^|]+\| {WIRE_SETTINGS[key]} \| `{key}` \|$", text, re.M):
                errors.append(f"{page}: {key} must be {WIRE_SETTINGS[key]} in the compile-time table")
        for key, limit in ranges.items():
            low, high = tool.get(f"MIN_{limit}", 1), tool[f"MAX_{limit}"]
            if not re.search(rf"^\|[^|]*\| `{key}` \|[^|]*\| {low}(?:–| to | 至 ){high} \|", text, re.M):
                errors.append(f"{page}: the range of {key} is {low} to {high}")
    return errors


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
            ("TEST_PAYLOAD", "include/project_config.h", "kDefaultPayloadCeiling"),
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
    """The firmware and native environments, the flash layout and the build options."""
    errors = []
    environments = {name[4:] for name in config.sections() if name.startswith("env:")}
    if (config["platformio"].get("default_envs", "").strip() != FIRMWARE_ENV
            or environments != {FIRMWARE_ENV, "heltec_rotation", "heltec_static_tdma", "native"}):
        errors.append(f"platformio.ini: expected only {FIRMWARE_ENV} (default), heltec_rotation, heltec_static_tdma and native")
        return errors, environments
    for name, macro, mode in (("heltec_rotation", "ADAPTIVE_LORA_ROTATION", "Rotation Mode"),
                              ("heltec_static_tdma", "ADAPTIVE_LORA_STATIC_TDMA", "static TDMA")):
        variant = config[f"env:{name}"]
        if (set(variant) != {"extends", "build_src_flags"}
                or variant.get("extends") != f"env:{FIRMWARE_ENV}"
                or variant.get("build_src_flags", "").split()
                != [f"${{env:{FIRMWARE_ENV}.build_src_flags}}", f"-D{macro}=1"]):
            errors.append(f"platformio.ini: {name} must inherit the default and enable only {mode}")
    firmware = config[f"env:{FIRMWARE_ENV}"]
    if any("ADAPTIVE_LORA_" in firmware.get(key, "") for key in ("build_flags", "build_src_flags")):
        errors.append("platformio.ini: the default image sets no build option, their defaults are in the source")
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
    for name, options in OPTION_DEFAULTS.items():
        source = (root / name).read_text(encoding="utf-8")
        for option, value in options.items():
            if re.findall(rf"^\s*#\s*define ADAPTIVE_LORA_{option} +(\S+)", source, re.M) != [value]:
                errors.append(f"{name}: the default of ADAPTIVE_LORA_{option} must be {value}")
    if "enum class SchedulerRule : uint8_t { ROTATION = 0, FRESHNESS = 1 };" not in (
            root / "src/common/protocol/freshness_scheduler.h").read_text(encoding="utf-8"):
        errors.append("freshness_scheduler.h: ROTATION must be 0 and FRESHNESS 1")
    errors.extend(check_provisioning_limits(root, provision))
    errors.extend(check_regional_profiles(root))
    firmware_macros = set()
    for path in sorted(path for folder in ("src", "include") for path in (root / folder).rglob("*")
                       if path.suffix in (".cpp", ".h", ".c") and path.stem not in MODEL_ONLY):
        source = path.read_text(encoding="utf-8")
        firmware_macros.update(MACRO.findall(source))
        errors += [f"{path.relative_to(root).as_posix()}: {name}.h belongs to the model baseline"
                   for name in MODEL_ONLY if re.search(rf'#include ".*\b{name}\.h"', source)]
    every_macro = firmware_macros | source_macros(root, ("test", "tools"))
    defaults = {option: value for options in OPTION_DEFAULTS.values() for option, value in options.items()}
    for name in CONFIGURATIONS:
        text = (root / name).read_text(encoding="utf-8")
        for option, value in re.findall(r"^\| `ADAPTIVE_LORA_([A-Z0-9_]+)` \|[^|]*\| `(\d+)` \|", text, re.M):
            if value != defaults.get(option, value):
                errors.append(f"{name}: the default of ADAPTIVE_LORA_{option} is {defaults[option]}, not {value}")
        documented = set(re.findall(r"`(?:-D)?(ADAPTIVE_LORA_[A-Z0-9_]+)", text))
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
        if fence == "math" and re.search(r"(?<!\\)\\[ \t]*$", line):
            errors.append((number, "use double backslashes for aligned math row breaks"))
        if fence is None:
            if line.lstrip().startswith("|") and any("|" in formula for formula in formulas):
                errors.append((number, r"write \lvert and \rvert in a table, a bar ends the cell"))
            prose = re.sub(r"\$`[^`]*`\$|`[^`]*`", "", line)
            if re.search(r"(?<!\\)\$[^\s$][^$]*\$", prose):
                errors.append((number, "write inline math as $`...`$, Markdown changes a plain $...$"))
    return errors


def cut_rows(text):
    """First rows of tables without a header line, which GitHub shows as plain text."""
    lines = ["", *split_fences(text)[0], ""]
    return [line for before, line, after in zip(lines, lines[1:], lines[2:])
            if line.startswith("|") and not before.startswith("|") and not re.fullmatch(r"\|[\s:|-]+", after)]


CITATION = "CITATION.cff"
MONTHS = ("jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec")


def bibtex_entries(text):
    """The fields of each entry, without the braces around a value."""
    return {key: {name: value.strip("{}") for name, value in re.findall(r"^\s*(\w+)\s*=\s*(.*?),?$", body, re.M)}
            for key, body in re.findall(r"^@\w+\{(\w+),\n(.*?)^\}$", text, re.M | re.S)}


def check_citation(root, firmware):
    """CITATION.cff has the version of the firmware, and the other citation files and the notice repeat its data."""
    errors = []
    source, bib, ris, notice = ((root / name).read_text(encoding="utf-8")
                                for name in (CITATION, "CITATION.bib", "CITATION.ris", "NOTICE"))
    # Top-level scalars only, so that the check needs no YAML package.
    stated = dict(re.findall(r"^([\w-]+): *\"?(.*?)\"?$", source, re.M))
    person = dict(re.findall(r"^\s+(?:- )?(family-names|given-names|orcid): *\"?(.*?)\"?$", source, re.M))
    family, given, orcid = (person.get(key, "nothing") for key in ("family-names", "given-names", "orcid"))
    author = f"{family}, {given}"
    title, version, address = (stated.get(key, "") for key in ("title", "version", "repository-code"))
    if version != firmware:
        errors.append(f"{CITATION}: the version is {firmware}, not {version}. Change date-released with it")
    date = re.fullmatch(r"(\d{4})-(0[1-9]|1[0-2])-(\d{2})", stated.get("date-released", ""))
    if not date:
        return errors + [f"{CITATION}: date-released must be YYYY-MM-DD"]
    year, month, _ = date.groups()
    heading = re.search(r"^# (.+)$", (root / REPORT).read_text(encoding="utf-8"), re.M)
    works = (("adaptive_lora", "COMP", "Software", title, address),
             ("adaptive_lora_report", "RPRT", "Research report", heading[1] if heading else "", f"{address}/blob/main/{REPORT}"))
    entries = bibtex_entries(bib)
    records = {record.get("TY"): record for record in
               (dict(re.findall(r"^([A-Z][A-Z0-9])  - (.*)$", part, re.M)) for part in re.split(r"^ER  -.*$", ris, flags=re.M))}
    for key, kind, what, name, url in works:
        for page, found, expected in (
                (f"CITATION.bib: {key}", entries.get(key, {}),
                 {"author": author, "title": name, "year": year, "month": MONTHS[int(month) - 1],
                  "howpublished": f"{what}, version {version}", "url": url}),
                (f"CITATION.ris: {kind}", records.get(kind, {}),
                 {"AU": author, "TI": name, "PY": year, "DA": date[0].replace("-", "/"), "ET": version, "UR": url})):
            errors += [f"{page}: {field} must be {value}, found {found.get(field, 'nothing')}"
                       for field, value in expected.items() if found.get(field) != value]
    for page in READMES:
        blocks = [body.strip() for _, body in split_fences((root / page).read_text(encoding="utf-8"))[1]]
        for name, text in (("CITATION.bib", bib), ("CITATION.ris", ris)):
            if text.split("\n\n")[0].strip() not in blocks:
                errors.append(f"{page}: repeat the first entry of {name} without a change")
        if orcid not in "\n".join(split_fences((root / page).read_text(encoding="utf-8"))[0]):
            errors.append(f"{page}: the ORCID must be {orcid}")
    if orcid not in notice:
        errors.append(f"NOTICE: the ORCID must be {orcid}")
    # The heading and the lines that the additional term protects.
    holder = f"{given} {family}"
    if len(re.findall(rf"^ *Copyright \(C\) 2026(?:[-, ]+\d{{4}})* {re.escape(holder)}\n *{re.escape(address)}$", notice, re.M)) != 2:
        errors.append(f"NOTICE: both copyright lines must name {holder} and {address}")
    return errors


def check(root):
    root = Path(root).resolve()
    errors = []
    config = configparser.ConfigParser(inline_comment_prefixes=(";",))
    config.read(root / "platformio.ini", encoding="utf-8")
    firmware = (root / "VERSION").read_text(encoding="utf-8").strip()
    build_errors, environments = check_build(root, config)
    errors.extend(build_errors)
    wire, schedule = WIRE_SETTINGS["kWireVersion"], WIRE_SETTINGS["kScheduleVersion"]
    period, group = WIRE_SETTINGS["kFrameUs"], WIRE_SETTINGS["kMaxEntries"]
    for name, settings in (*APPROVED_SETTINGS.items(), (WIRE_HEADER, WIRE_SETTINGS)):
        contents = (root / name).read_text(encoding="utf-8")
        if settings is WIRE_SETTINGS:
            contents = contents.partition(f"namespace {WIRE_NAMESPACE} {{")[2].partition(f"}}  // namespace {WIRE_NAMESPACE}")[0]
        for key, value in settings.items():
            if not re.search(rf"\b{key}\s*=\s*{re.escape(value)}\s*;", contents):
                errors.append(f"{name}: approved {key} must equal {value}")
    runtime = (root / "src/app/firmware_runtime.cpp").read_text(encoding="utf-8")
    if ",scheduler=%s" not in runtime:
        errors.append("firmware_runtime.cpp: SCHEDULE_CONFIG must report scheduler")
    found, expected = {name for name in markdown_pages(root) if name.startswith("docs/")}, set(PAGES)
    for name in sorted(found - expected):
        errors.append(f"{name}: merge the page into an existing one or add it to LAYOUT")
    missing = sorted(expected - found)
    if missing:
        # The other checks read these pages.
        return errors + [f"{name}: missing page" for name in missing]
    monitor = config[f"env:{FIRMWARE_ENV}"].get("monitor_speed", "") if FIRMWARE_ENV in environments else ""
    numbers = record_numbers(root)
    errors.extend(check_records(root, numbers))
    errors.extend(check_agent_guide(root, firmware, FIRMWARE_ENV, wire, schedule, numbers))
    errors.extend(check_links(root))
    errors.extend(check_names(root))
    errors.extend(check_commands(root, environments, monitor))
    errors.extend(check_translations(root))

    errors.extend(check_stated_values(root, firmware, wire, schedule, period, group))
    errors.extend(check_stated_limits(root))
    errors.extend(check_copies(root))
    errors.extend(check_citation(root, firmware))
    for page in markdown_pages(root):
        text = (root / page).read_text(encoding="utf-8")
        errors += [f"{page}:{number}: {problem}" for number, problem in math_errors(text)]
        errors += [f"{page}: a blank line cuts this row from its table: {row[:60]}" for row in cut_rows(text)]
    header = (root / "include/project_config.h").read_text(encoding="utf-8")
    if not re.search(r'kFirmwareVersion\[\]\s*=\s*"' + re.escape(firmware) + '"', header):
        errors.append("project_config.h: firmware version differs from VERSION")
    status = current_text((root / STATUS).read_text(encoding="utf-8"))
    errors.extend(check_status_evidence(root, status))
    contract = (root / CONTRACT).read_text(encoding="utf-8")
    if f"wire v{wire}" not in contract or f"`{FIRMWARE_ENV}`" not in contract:
        errors.append(f"{CONTRACT}: wire version or default build differs from the source")
    if f"| Firmware / protocol | `{firmware}` / `{wire}` |" not in status or f"`{FIRMWARE_ENV}`" not in status:
        errors.append(f"{STATUS}: firmware, protocol or default build differs from the source")
    # Change this row, and this check, only together with a saved field capture.
    if "| Field test | Radio range and timing measurements pending |" not in status:
        errors.append(f"{STATUS}: field test and timing measurements must remain pending")
    # Empty files are placeholders in the checker's own test tree.
    for folder in ("src", "include", "test", "tools"):
        for path in sorted((root / folder).rglob("*")):
            if path.suffix in SOURCES and path.is_file():
                head = path.read_text(encoding="utf-8").splitlines()[:3]
                place = next((i for i, line in enumerate(head[:2]) if SPDX in line), None)
                if head and place is None:
                    errors.append(f"{path.relative_to(root).as_posix()}: missing {SPDX} in the first two lines")
                elif head and not COPYRIGHT.search("".join(head[place + 1:place + 2])):
                    errors.append(f"{path.relative_to(root).as_posix()}: missing the copyright line below the SPDX line")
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
    print(f"{'FAIL' if errors else 'PASS'}: documents, records and source ({len(errors)} errors)")
    return 1 if errors else 0


if __name__ == "__main__":
    raise SystemExit(main())
