# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
from pathlib import Path
import shutil
import tempfile
import unittest

from check_consistency import (AGENT_GUIDE, AGENT_STATE, BUILD_MEMORY, CLAUDE, CONTRACT,
                               DECISIONS, ERROR_LOG, PAGES, STATUS, anchors, check, check_copies, commands, current_text, cut_rows,
                               check_citation, heading_slug,
                               link_targets, markdown_pages, math_errors)


class ConsistencyTests(unittest.TestCase):
    """Each test breaks one fact in a copy of the repository and expects the message for it."""

    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.root = Path(temp.name)
        source = Path(__file__).resolve().parents[1]
        private = shutil.ignore_patterns("__pycache__", "*.local.h", ".env*", "paper-references")
        for folder in ("docs", "src", "include", "test", "tools", ".github"):
            shutil.copytree(source / folder, cls.root / folder, ignore=private)
        for name in ("VERSION", "LICENSE", "NOTICE", "CITATION.cff", "CITATION.bib", "CITATION.ris", "platformio.ini", "partitions.csv",
                     *(p.name for p in source.glob("*.md"))):
            shutil.copy2(source / name, cls.root / name)
        # A link to a log needs only the file. The status table also needs the content of its logs.
        evidence = {(source / STATUS).parent.joinpath(target).resolve()
                    for target in link_targets((source / STATUS).read_text(encoding="utf-8"))}
        for original in (source / "logs").rglob("*"):
            target = cls.root / original.relative_to(source)
            if original.is_dir():
                target.mkdir(parents=True, exist_ok=True)
            else:
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(original, target) if original.suffix == ".md" or original in evidence else target.touch()

    def write(self, name, content):
        """Change a file for this test only."""
        path = self.root / name
        self.addCleanup(path.write_bytes, path.read_bytes()) if path.exists() else self.addCleanup(path.unlink)
        path.write_text(content, encoding="utf-8")

    def read(self, name):
        return (self.root / name).read_text(encoding="utf-8")

    def mutate(self, name, old, new):
        text = self.read(name)
        self.assertIn(old, text)
        self.write(name, text.replace(old, new, 1))

    def append(self, name, text):
        self.write(name, self.read(name) + text)

    def expect(self, *messages):
        failures = check(self.root)
        for message in messages:
            self.assertTrue(any(message in error for error in failures), f"no message: {message}")

    def test_current_repository_passes(self):
        self.assertEqual([], check(self.root))

    # Citation

    def test_citation_files_agree_with_the_source(self):
        for name, old, new, message in (
                ("VERSION", "0.4.0", "0.5.0", "CITATION.cff: the version is 0.5.0-alpha.1"),
                ("CITATION.cff", 'date-released: "2026-12-27"', 'date-released: "2027-01-02"', "CITATION.bib: adaptive_lora: year must be 2027"),
                ("CITATION.cff", 'date-released: "2026-12-27"', "", "CITATION.cff: date-released must be"),
                ("CITATION.cff", "Adaptive-LoRa: ", "Another: ", "CITATION.ris: COMP: TI must be Another"),
                ("CITATION.cff", 'given-names: "I Gede Bagus"', 'given-names: "Another"', "NOTICE: both copyright lines must name Another"),
                ("CITATION.cff", "0009-0003-5797-5538", "0000-0000-0000-0000", "README.md: the ORCID must be"),
                ("CITATION.bib", "month        = dec", "month        = nov", "adaptive_lora: month must be dec"),
                ("CITATION.bib", "@misc{adaptive_lora_report,", "@misc{other,", "adaptive_lora_report: title must be"),
                ("CITATION.ris", "DA  - 2026/12/27", "DA  - 2026/12/28", "COMP: DA must be 2026/12/27"),
                ("CITATION.ris", "ET  - 0.4.0", "ET  - 0.3.0", "COMP: ET must be"),
                ("docs/research/README.md", "# Adaptive TDMA", "# Another TDMA", "CITATION.ris: RPRT: TI must be Another"),
                ("README.md", "year         = {2026}", "year         = {2025}", "README.md: repeat the first entry of CITATION.bib"),
                ("README.zh-CN.md", "PY  - 2026", "PY  - 2025", "README.zh-CN.md: repeat the first entry of CITATION.ris"),
                ("NOTICE", "       Copyright (C) 2026 I Gede Bagus Jayendra", "", "NOTICE: both copyright lines")):
            with self.subTest(name=name, new=new):
                original = self.read(name)
                self.mutate(name, old, new)
                failures = check_citation(self.root, self.read("VERSION").strip())
                (self.root / name).write_text(original, encoding="utf-8")
                self.assertTrue(any(message in error for error in failures), failures)
        self.mutate("CITATION.cff", "version: \"0.4.0", "version: \"0.3.0")
        self.expect("CITATION.cff: the version is")

    # Pages, links and commands

    def test_the_set_of_pages_is_fixed(self):
        self.write("docs/research/EXTRA.md", "# Extra\n")
        self.expect("docs/research/EXTRA.md: merge the page")
        page = self.root / PAGES[-1]
        content = page.read_bytes()
        self.addCleanup(page.write_bytes, content)
        page.unlink()
        self.expect(f"{PAGES[-1]}: missing page")

    def test_links_are_checked_on_every_page_without_a_list(self):
        self.write("tools/NEW.md", "[a](missing.md) ![b](missing.svg)\n<img src=\"missing.png\" alt=\"c\">\n[d]: missing.txt\n")
        self.append(DECISIONS, "\n[gone](../en/MISSING.md)\n")
        self.append("CHANGELOG.md", f"\n[gone]({STATUS}#no-such-heading)\n")
        self.expect(*(f"tools/NEW.md: broken relative link missing.{kind}" for kind in ("md", "svg", "png", "txt")),
                    f"{DECISIONS}: broken relative link ../en/MISSING.md",
                    f"CHANGELOG.md: broken anchor {STATUS}#no-such-heading")

    def test_log_link_needs_a_file(self):
        path = self.root / "logs/not-a-file.log"
        path.mkdir()
        self.addCleanup(path.rmdir)
        self.append("README.md", "\n[Evidence](logs/not-a-file.log)\n")
        self.append(BUILD_MEMORY, "\n[Python](../../logs/test/)\n")
        self.expect("log link must name a file: logs/not-a-file.log",
                    f"{BUILD_MEMORY}: log link must name a file: ../../logs/test/")

    def test_workflow_commands_link_to_existing_scripts(self):
        self.mutate(".github/workflows/ci.yml", "python tools/ci/inventory.py", "python tools/ci/no_such_tool.py")
        self.expect(f"{Path('.github/workflows/ci.yml')}: command names the missing tool tools/ci/no_such_tool.py")

    def test_link_targets_skip_code(self):
        text = "[a](one.md \"title\") `[b](two.md)`\n```text\n[c](three.md)\n```\n   ```sh\n   [d](four.md)\n   ```\n[`e`](five.md#x)"
        self.assertEqual(["one.md", "five.md#x"], link_targets(text))

    def test_private_and_generated_folders_are_not_pages(self):
        for folder in (".private", ".pio", "node_modules"):
            (self.root / folder).mkdir()
            self.addCleanup((self.root / folder).rmdir)
            self.write(f"{folder}/NOTE.md", "[a](missing.md)\n")
        self.assertFalse([name for name in markdown_pages(self.root) if name.endswith("NOTE.md")])

    def test_source_comments_name_existing_pages(self):
        # Built at run time, so the name does not occur in this test's own source.
        page = "docs/en/" + "OLD_PAGE.md"
        self.append("src/app/adr_policy.h", f"\n// See {page}.\n")
        self.expect(f"src/app/adr_policy.h: names the missing page {page}")

    def test_commands_name_real_builds_tools_and_options(self):
        self.append("docs/agents/VERIFY.md", "\n1. Run:\n\n   ```sh\n   pio test -e native_missing -v\n"
                    "   pio device monitor --port COMx --baud 9600\n   python tools/no_such_tool.py\n"
                    "   python tools/secure_provision.py --chekc\n   ```\n")
        self.expect("VERIFY.md: unknown build environment native_missing", "VERIFY.md: the monitor speed is",
                    "command names the missing tool tools/no_such_tool.py", "secure_provision.py has no option --chekc")

    def test_a_command_in_a_table_is_checked(self):
        self.mutate("docs/agents/VERIFY.md", "pio run -e heltec_rotation", "pio run -e heltec_missing")
        self.expect("VERIFY.md: unknown build environment heltec_missing")

    def test_a_workflow_builds_an_existing_environment(self):
        self.mutate(".github/workflows/ci.yml", "pio test -e native $SELECT", "pio test -e native_missing $SELECT")
        self.expect(".github/workflows/ci.yml: unknown build environment native_missing")

    def test_a_workflow_names_existing_builds_and_suites(self):
        self.mutate(".github/workflows/nightly.yml", "FIRMWARE_ENV: heltec_wifi_lora_32_V3_secure", "FIRMWARE_ENV: heltec_old")
        self.mutate(".github/workflows/ci.yml", "preset: heltec_rotation", "preset: heltec_gone")
        self.mutate(".github/workflows/ci.yml", "args: -f test_secure_link", "args: -f test_gone")
        self.mutate(".github/workflows/ci.yml", "select: -f test_span_evidence", "select: -f test_lost")
        self.expect("nightly.yml: unknown build environment heltec_old", "ci.yml: unknown build environment heltec_gone",
                    "ci.yml: unknown test suite test_gone", "ci.yml: unknown test suite test_lost")

    def test_an_erase_command_has_the_range_of_the_partition_that_its_text_names(self):
        pages = ("docs/en/BENCH_RUNBOOK.md", "docs/zh-CN/BENCH_RUNBOOK.md", "docs/en/OPERATIONS.md",
                 "docs/zh-CN/OPERATIONS.md")
        for name in pages:  # Each is the range of an existing partition, the default nvs or alora_fifo.
            text = self.read(name).replace("erase-region 0x680000 0x40000", "erase-region 0x9000 0x5000")
            self.write(name, text.replace("erase-region 0x7F0000 0x10000", "erase-region 0x680000 0x40000"))
        failures = check(self.root)
        for name in pages:
            self.assertIn(f"{name}: erase of 0x9000 0x5000 is not the partition that the text before it names, alora_fifo",
                          failures)
        for name in pages[2:]:
            self.assertIn(f"{name}: erase of 0x680000 0x40000 is not the partition that the text before it names, coredump",
                          failures)
        self.append("docs/en/OPERATIONS.md", "\n## New\n\n`erase-region 0x9000 0x5000` `read-flash 0x9000 0x9000`\n")
        self.expect("text before it names, none", "read-flash 0x9000 0x9000 is no partition")

    def test_command_lines_drop_prompt_and_comment(self):
        self.assertEqual(["pio run -e native", "python -m tools.x --a"],
                         commands("```sh\n$ pio run -e native  # build\necho pio\npython -m tools.x --a\n```\npio run -e no\n"))

    # Records

    def test_a_gap_in_an_index_is_reported(self):
        self.mutate(DECISIONS, "| ADR-001 |", "| ADR-1x1 |")
        self.mutate(ERROR_LOG, "| ERR-001 |", "| ERR-1x1 |")
        self.mutate(BUILD_MEMORY, "| 016 |", "| 01x |")
        self.expect("ADR 001 has no entry and no index row", "ERR 001 has no entry and no index row",
                    "Iteration 016 has no entry and no index row")

    def test_a_number_is_used_once_and_029_stays_free(self):
        self.mutate(DECISIONS, "| ADR-002 |", "| ADR-001 |")
        self.mutate(DECISIONS, "| ADR-030 |", "| ADR-029 |")
        self.expect("ADR 001 appears more than once", "ADR 002 has no entry", "ADR 029 was never assigned")

    def test_a_citation_needs_a_record_or_an_open_item(self):
        self.append("docs/en/OPERATIONS.md", "\nSee ADR-998, ERR-998, TD998 and H998. Hypothesis 058-H1.\n")
        self.expect("OPERATIONS.md: ADR-998 is not in the records", "OPERATIONS.md: ERR-998 is not in the records",
                    "OPERATIONS.md: open item TD998", "OPERATIONS.md: open item H998")
        self.assertFalse([e for e in check(self.root) if "OPERATIONS.md: open item H1 " in e])

    def test_state_ledger_follows_the_records(self):
        iteration = next(line for line in self.read(AGENT_STATE).splitlines() if line.startswith("| Last iteration |"))
        self.mutate(AGENT_STATE, iteration, "| Last iteration | 001 |")
        self.append(ERROR_LOG, "\n## ERR-997 Example\n")
        self.write("VERSION", "9.9.9\n")
        self.expect("STATE.md: Last iteration must be", "STATE.md: Firmware must be `9.9.9`",
                    "STATE.md: Last error entry must be ERR-997")

    def test_an_error_table_needs_a_defined_bench_item(self):
        self.mutate(ERROR_LOG, "| B1 | ERR-085", "| B99 | ERR-085")
        self.expect(f"{ERROR_LOG}: open item B99 is not in docs/agents/STATE.md")

    def test_index_status_follows_the_error_tables(self):
        self.mutate(ERROR_LOG, "| ERR-007 | Driver header-error filter needs valid-header qualification | bench |",
                    "| ERR-007 | Driver header-error filter needs valid-header qualification | closed |")
        self.mutate(ERROR_LOG, "| Build tools require cache/process access outside sandbox | closed |",
                    "| Build tools require cache/process access outside sandbox | done |")
        self.expect("ERR-007 has the status closed and is in ['bench']", "ERR-001 has the status done")

    def test_a_full_error_entry_follows_the_error_tables(self):
        self.append(ERROR_LOG, "\n## ERR-997 — A\n\nSeverity LOW. Status OPEN.\n"
                    "\n## ERR-998 — B\n\nSeverity LOW. Status FIXED — UNVERIFIED.\n\n## ERR-999 — C\n\nSeverity LOW.\n")
        self.expect("ERR-997 has the status open and is in no table", "ERR-998 has the status bench and is in no table",
                    "ERR-999 has the status missing")

    # Agent guide and status

    def test_named_files_and_tests_exist(self):
        self.mutate("docs/agents/REPO_MAP.md", "`src/app/adr_policy.*`", "`src/app/no_policy.*`")
        self.mutate("docs/agents/REPO_MAP.md", "`test_v8_study.py`", "`test_no_study.py`")
        self.mutate(AGENT_GUIDE, "`test_wire_v9_pair`", "`test_no_pair`")
        self.mutate(STATUS, "`revoked_or_wrong_key_cannot_open_data`", "`old_grant_is_never_used`")
        self.expect("REPO_MAP.md: `src/app/no_policy.*` does not exist", "REPO_MAP.md: `test_no_study.py` does not exist",
                    f"{AGENT_GUIDE}: `test_no_pair` does not exist",
                    "names the missing test old_grant_is_never_used")

    def test_status_figures_are_those_of_the_linked_logs(self):
        row = next(line for line in self.read(STATUS).splitlines() if line.startswith("| Default image |"))
        saved_build, = link_targets(row)
        log = (self.root / STATUS).parent.joinpath(saved_build).read_text(encoding="utf-8")
        size = next(line.split("(used ", 1)[1].split(" bytes", 1)[0] for line in log.splitlines()
                    if line.startswith("RAM:") and "(used " in line)
        size = f"{int(size):,}"
        self.mutate(STATUS, f"{size} B", "1 B")
        log = "logs/" + next(line for line in self.read(STATUS).splitlines()
                             if line.startswith("| Python tests |")).split("logs/", 1)[1].split(")", 1)[0]
        self.append(log, "Exit code: 1\n")
        self.expect(f"gives {size} B", f"{Path(log).name} shows no passed run")

    def test_the_contract_states_the_current_versions(self):
        self.mutate(CONTRACT, "wire v11, schedule revision 8, role record schema 3",
                    "wire v7, schedule revision 4, role record schema 2")
        self.expect("AGENTS.md: wire version or default build differs", "AGENTS.md: the schedule revision is 8, not 4",
                    "AGENTS.md: the role record schema is 3, not 2")

    def test_state_names_wire_schedule_and_the_owner_of_board_work(self):
        self.mutate(AGENT_STATE, "| Wire version | `11` |", "| Wire version | `99` |")
        self.mutate(AGENT_STATE, "| Schedule revision | `8` |", "| Schedule revision | `3` |")
        self.mutate(AGENT_STATE, "| Work on boards | Owner |\n", "")
        self.expect("Wire version must be `11`, found `99`", "Schedule revision must be `8`, found `3`",
                    "Work on boards must be Owner, found nothing")

    def test_agent_pages_are_listed_in_the_guide(self):
        self.write("docs/agents/EXTRA.md", "# Extra\n")
        self.expect("docs/agents/EXTRA.md is missing from the guide")

    def test_schedule_config_reports_the_scheduler_token(self):
        self.mutate("src/app/firmware_runtime.cpp", ",scheduler=%s", ",scheduling=%s")
        self.expect("SCHEDULE_CONFIG must report scheduler")

    def test_entry_points_lead_to_the_guide(self):
        self.write(CONTRACT, self.read(CONTRACT).replace("docs/agents/README.md", "docs/agents/STATE.md"))
        self.mutate(CLAUDE, "@AGENTS.md", "AGENTS.md")
        self.expect("AGENTS.md: link the agent guide", "must import AGENTS.md")

    def test_history_cannot_hide_a_wrong_current_version(self):
        version = self.read("VERSION").strip()
        self.mutate(STATUS, f"`{version}` / `11`", f"`{version}` / `6`")
        self.append(STATUS, f"\nEarlier: `{version}` / `9`\n")
        self.expect(f"{STATUS}: firmware, protocol or default build differs")

    def test_physical_pass_claim_is_rejected(self):
        self.mutate(STATUS, "| Field test | Radio range and timing measurements pending |", "| Field test | PASS |")
        self.expect("field test and timing")

    def test_bad_current_region_markers_are_rejected(self):
        with self.assertRaises(ValueError):
            current_text("<!-- current-state:start --> no end")

    def test_pages_state_the_values_that_the_firmware_prints(self):
        self.append("docs/en/THREAT_MODEL.md", "\nThe board prints `schedule_version=4` and `fw=0.0.1`.\n")
        self.append("docs/zh-CN/OPERATIONS.md", "\n| `schedule_version` | `3` |\n")
        self.expect("schedule_version 4, the firmware prints", "fw 0.0.1, the firmware prints",
                    "schedule_version 3, the firmware prints")

    def test_runbooks_include_the_latest_incompatible_wire_version(self):
        self.mutate("docs/en/BENCH_RUNBOOK.md", "wire v10 or older", "wire v9 or older")
        self.mutate("docs/zh-CN/BENCH_RUNBOOK.md", "空口 v10 或更早", "空口 v9 或更早")
        self.expect("docs/en/BENCH_RUNBOOK.md: last incompatible wire is v10",
                    "docs/zh-CN/BENCH_RUNBOOK.md: last incompatible wire is v10")

    def test_a_version_on_any_current_page_is_the_firmware_version(self):
        version = self.read("VERSION").strip()
        self.write("SECURITY.md", self.read("SECURITY.md").replace(f"firmware `{version}`", "firmware `0.0.1-alpha.1`"))
        self.append("docs/en/OPERATIONS.md", "\nThe tag `v0.0.2-alpha.1` is old.\n")
        failures = check(self.root)
        self.assertIn(f"SECURITY.md: the firmware version is {version}, not 0.0.1-alpha.1", failures)
        self.assertFalse([e for e in failures if "0.0.2" in e])

    def test_documented_defaults_are_those_of_the_firmware(self):
        self.mutate("docs/en/CONFIGURATION.md", "| B | 7–64 | 32 |", "| B | 7–64 | 48 |")
        self.mutate("docs/zh-CN/CONFIGURATION.md", "载荷上限，默认 32", "载荷上限，默认 48")
        self.mutate("tools/model_multiclient.py", "TEST_PAYLOAD = 32", "TEST_PAYLOAD = 48")
        self.expect("docs/en/CONFIGURATION.md: the default of payload-bytes is 32, not 48",
                    "docs/zh-CN/CONFIGURATION.md: the default of payload-bytes is 32, not 48",
                    "TEST_PAYLOAD must equal kDefaultPayloadCeiling")

    def test_documented_limits_are_those_of_the_firmware(self):
        self.mutate("docs/en/SCHEDULED_LINK.md", "+140\\ \\mathrm{ms}", "+150\\ \\mathrm{ms}")
        self.mutate("docs/zh-CN/RF_PROFILES.md", "| 26 / 20 dBm |", "| 27 / 20 dBm |")
        self.mutate("docs/en/RF_PROFILES.md", "Duty cycle 1 % per", "Duty cycle 10 % per")
        self.mutate("docs/en/CONFIGURATION.md", "−9 to 22 |", "−9 to 20 |")
        self.expect("docs/en/SCHEDULED_LINK.md: the table guard must state",
                    "docs/zh-CN/RF_PROFILES.md: revision, EIRP or duty limit of ID_920_923",
                    "docs/en/RF_PROFILES.md: revision, EIRP or duty limit of ID_920_923",
                    "docs/en/CONFIGURATION.md: the range of tx-power-dbm is -9 to 22")

    def test_a_new_time_budget_needs_new_pages_and_tools(self):
        self.mutate("src/common/protocol/secure_wire.h", "signingBudgetUs = 200000", "signingBudgetUs = 250000")
        self.mutate("src/common/protocol/beacon_frame.h", "kSinkBudgetUs = 20000", "kSinkBudgetUs = 30000")
        self.expect("docs/zh-CN/SCHEDULED_LINK.md: the fixed frame time is 1070 ms",
                    *(f"{page}: the slot guard is 198 ms" for page in (
                        "docs/en/SCHEDULED_LINK.md", "docs/zh-CN/SCHEDULED_LINK.md", "docs/en/RF_PROFILES.md",
                        "docs/zh-CN/RF_PROFILES.md")),
                    "docs/research/README.md: the table guard must state",
                    "tools/model_beacon_frame.py: PREPARE_US must be 270000",
                    "tools/model_beacon_frame.py: RX_WORK_US must be 70000")

    def test_span_capacity_follows_the_frame_model(self):
        self.mutate("tools/model_beacon_frame.py", "TAIL_US = 400_000", "TAIL_US = 410_000")
        self.expect("tools/model_beacon_frame.py: TAIL_US must be 400000")

    def test_wire10_limits_are_independent_of_the_legacy_frame(self):
        self.mutate("src/common/protocol/beacon_frame.h", "kMaxSlots = 216", "kMaxSlots = 32")
        self.mutate("src/common/protocol/span_schedule.h", "kMaxFrames = 32", "kMaxFrames = 16")
        self.mutate("tools/model_span_frame.py", "FRAME_US = 7_500_000", "FRAME_US = 15_000_000")
        self.expect("approved kMaxSlots must equal 216", "span_schedule.h: kMaxFrames must be 32",
                    "tools/model_span_frame.py: FRAME_US must be 7500000")

    def test_wire11_slot_map_and_ram_limit_are_pinned(self):
        self.mutate("src/common/protocol/beacon_frame.h", "kReservedOpenBase = kOpenBase + 30",
                    "kReservedOpenBase = kOpenBase + 29")
        self.mutate("docs/en/SCHEDULED_LINK.md", "216 to 245: open slot", "216 to 246: open slot")
        self.mutate("tools/ci/size_budget.json", '"max_bytes": 71680', '"max_bytes": 61440')
        self.expect("approved kReservedOpenBase must equal kOpenBase + 30",
                    "docs/en/SCHEDULED_LINK.md: the DATA header must state the wire v11 slot numbers",
                    "tools/ci/size_budget.json: RAM limit must be 71,680 B")

    def test_copies_of_firmware_values_follow_the_firmware(self):
        header, rules = "src/common/protocol/beacon_frame.h", "src/common/protocol/span_schedule.h"
        engine, search = "tools/experiments/engine/v8_schedule.inc", "tools/experiments/bounds/wait_search.cpp"
        self.assertEqual([], check_copies(self.root))
        for name, old, new, *messages in (
                (header, "kRescueEvery = 3", "kRescueEvery = 9", f"{engine}: kLateEvery must be 9",
                 "model_span_frame.py: RESCUE_EVERY must be 9", 'docs/en/SCHEDULED_LINK.md: must state "a multiple of 9,"',
                 "docs/zh-CN/SCHEDULED_LINK.md: must state", 'README.md: must state "each 9rd frame"'),
                (header, "kRescueUntilUs = 2400000000", "kRescueUntilUs = 1800000000", f"{engine}: kRescueUntilS must be 1800",
                 "RESCUE_US must be 1.8e+09", 'docs/zh-CN/SCHEDULED_LINK.md: must state "1,800 s"'),
                (header, "kRescueLongUs = 14400000000", "kRescueLongUs = 18000000000", "gives 5 h", "at most 5 h"),
                (header, "kOftenPercent = 10", "kOftenPercent = 12", "at 12 % or more silent"),
                (header, "kSeldomPercent = 5", "kSeldomPercent = 6", "cleared below 6 %"),
                (header, "kLoad = 2", "kLoad = 3", "at most 3 silent Clients"),
                (header, "kDriftChangePpm = 7", "kDriftChangePpm = 8", "8 ppm for later change"),
                (header, "kDriftLeastUs = 900000000", "kDriftLeastUs = 960000000", "at least 960 s"),
                (header, "kBits = 3, kOften", "kBits = 4, kOften", "rescue rule bits must be 4"),
                ("docs/research/figures/adaptive-algorithm.tex", r"\bmod3=0", r"\bmod7=0",
                 "adaptive-algorithm.tex: must state"),
                (engine, "kRescueFromS = 480", "kRescueFromS = 240", f"{engine}: kRescueFromS must be 480"),
                ("tools/model_span_frame.py", "RESCUE_US = 480_000_000", "RESCUE_US = 240_000_000", "RESCUE_FROM_US must be 4.8e+08"),
                ("tools/model_span_frame.py", "DRIFT_PPM = 100", "DRIFT_PPM = 50", "DRIFT_PPM must be 100"),
                (rules, "float load = 0.8f", "float load = 0.7f", f"{search}: load must be 0.7",
                 'README.md: must state "The limits of 70 % and 1.2"', 'adaptive-algorithm.tex: must state "$S<0.7'),
                (rules, "float margin = 1.2f", "float margin = 1.3f", 'adaptive-algorithm.tex: must state "is above 1.3 times'),
                (rules, "float steady = 0.15f", "float steady = 0.2f", f"{search}: steady must be 0.2", "is 0.2,"),
                (rules, "float open = 2.5f", "float open = 3.5f", f"{search}: open must be 3.5", '"only where 3.5 open slots"'),
                (search, "r.turnMin = 4", "r.turnMin = 6", f"{search}: turnMin must be 4"),
                (rules, "float margin = ", "float gain = ", "check_copies cannot read margin"),
                ("include/project_config.h", "kPayloadQueueDepth = 8", "kPayloadQueueDepth = 16", "QUEUE_DEPTH must be 16",
                 "docs/en/OPERATIONS.md: must state", "docs/zh-CN/OPERATIONS.md: must state"),
                ("tools/ci/size_budget.json", '"max_bytes": 524288', '"max_bytes": 589824',
                 *(f'{page}: must state "589,824 B"' for page in ("docs/en/CONFIGURATION.md", "docs/zh-CN/CONFIGURATION.md"))),
                ("tools/capture_join.py", "V{wire}_OPEN", "V{wire}_OPENED", "capture_join.py: the firmware prints no event V11_OPENED"),
                ("tools/bench_acceptance.py", '"V11_DATA_TX"', '"V11_DATA_SENT"', "bench_acceptance.py: the firmware prints no event V11_DATA_SENT")):
            with self.subTest(name=name, new=new):
                original = self.read(name)
                self.mutate(name, old, new)
                failures = check_copies(self.root)
                for message in messages:
                    self.assertTrue(any(message in error for error in failures), f"no message: {message}\n{failures}")
                self.write(name, original)

    def test_printed_period_and_entry_count_are_v10_limits(self):
        self.mutate("docs/en/BENCH_RUNBOOK.md", "period_us=7500000", "period_us=15000000")
        self.mutate("docs/zh-CN/BENCH_RUNBOOK.md", "max_group=64", "max_group=128")
        self.mutate("docs/zh-CN/CONFIGURATION.md", "| 216 | `kMaxSlots` |", "| 64 | `kMaxSlots` |")
        self.expect("period_us 15000000, the firmware prints 7500000",
                    "max_group 128, the firmware prints 64",
                    "CONFIGURATION.md: kMaxSlots must be 216")

    def test_header_table_gives_the_wire_version_of_both_packets(self):
        self.mutate("docs/en/SCHEDULED_LINK.md", "| Wire version | 11 | 11 |", "| Wire version | 10 | 10 |")
        self.mutate("docs/zh-CN/SCHEDULED_LINK.md", "| 空口版本 | 11 | 11 |", "| 空口版本 | 11 | 10 |")
        self.expect("docs/en/SCHEDULED_LINK.md: the header table must give wire version 11",
                    "docs/zh-CN/SCHEDULED_LINK.md: the header table must give wire version 11")

    def test_the_firmware_does_not_include_the_baseline_rules(self):
        self.mutate("src/app/payload_port.h", '#include "common/protocol/demand_schedule.h"',
                    '#include "common/protocol/freshness_scheduler.h"')
        self.expect("src/app/payload_port.h: freshness_scheduler.h belongs to the model baseline")

    def test_a_blank_line_inside_a_table_is_reported(self):
        table = "| a |\n|---|\n| 1 |\n"
        self.assertEqual([], cut_rows(table + "\n```text\n| x |\n```\n"))
        self.assertEqual(["| 2 |"], cut_rows(table + "\n| 2 |\n| 3 |\n"))

    # Build and source

    def test_unknown_build_environment_is_rejected(self):
        self.append("platformio.ini", "\n[env:heltec_wifi_lora_32_V3_adaptive]\nboard = x\n")
        self.expect("expected only heltec_wifi_lora_32_V3_secure")

    def test_rotation_environment_keeps_default_firmware_settings(self):
        self.mutate("platformio.ini", "-DADAPTIVE_LORA_ROTATION=1", "-DADAPTIVE_LORA_ROTATION=0")
        self.assertTrue(any("heltec_rotation must inherit the default" in e for e in check(self.root)))

    def test_static_tdma_environment_is_required(self):
        self.mutate("platformio.ini", "[env:heltec_static_tdma]", "[env:missing]")
        self.expect("expected only heltec_wifi_lora_32_V3_secure (default), heltec_rotation, heltec_static_tdma and native")

    def test_static_tdma_environment_requires_its_flag_alone(self):
        flag = "-DADAPTIVE_LORA_STATIC_TDMA=1"
        original = self.read("platformio.ini")
        for flags in ("", flag + "\n    -DADAPTIVE_LORA_ROTATION=1"):
            with self.subTest(flags=flags):
                self.write("platformio.ini", original.replace(flag, flags, 1))
                self.expect("heltec_static_tdma must inherit the default and enable only static TDMA")

    def test_option_defaults_in_the_source_are_fixed(self):
        self.mutate("src/common/protocol/freshness_scheduler.h", "#define ADAPTIVE_LORA_SCHEDULER 0",
                    "#define ADAPTIVE_LORA_SCHEDULER 1")
        self.mutate("src/app/adr_policy.h", "#define ADAPTIVE_LORA_SF10_RETRY 0", "#define ADAPTIVE_LORA_SF10_RETRY 1")
        self.mutate("docs/en/CONFIGURATION.md", "| `ADAPTIVE_LORA_LOOP_WATCHDOG` | `0`, `1` | `1` |",
                    "| `ADAPTIVE_LORA_LOOP_WATCHDOG` | `0`, `1` | `0` |")
        self.expect("the default of ADAPTIVE_LORA_SCHEDULER must be 0", "the default of ADAPTIVE_LORA_SF10_RETRY must be 0",
                    "en/CONFIGURATION.md: the default of ADAPTIVE_LORA_LOOP_WATCHDOG is 1, not 0")

    def test_default_environment_cannot_silently_set_an_option(self):
        text = self.read("platformio.ini")
        for flag in ("-D ADAPTIVE_LORA_SCHEDULER=1", "-DADAPTIVE_LORA_SCHEDULER=1", "-DADAPTIVE_LORA_SF10_RETRY=1"):
            self.write("platformio.ini", text.replace("-Werror", f"-Werror\n    {flag}", 1))
            self.expect("the default image sets no build option")

    def test_static_radiolib_and_partition_table_are_required(self):
        self.mutate("platformio.ini", "-D RADIOLIB_STATIC_ONLY=1", "")
        self.mutate("partitions.csv", "alora_nvs, data, nvs,      0x670000", "alora_nvs, data, nvs,      0x680000")
        failures = check(self.root)
        self.assertTrue(any("RADIOLIB_STATIC_ONLY=1" in e for e in failures))
        self.assertTrue(any("partitions.csv: expected the default nvs and alora_nvs" in e for e in failures))

    def test_partition_label_matches_in_firmware_and_tools(self):
        self.mutate("tools/secure_provision.py", 'PARTITION_LABEL = "alora_nvs"', 'PARTITION_LABEL = "nvs"')
        self.assertTrue(any("NVS partition label must be alora_nvs" in e for e in check(self.root)))

    def test_fifo_partition_preserves_firmware_and_matches_adapter(self):
        self.mutate("partitions.csv", "0x680000", "0x670000")
        self.mutate("partitions.csv", "0x340000", "0x341000")
        failures = check(self.root)
        self.assertTrue(any("original firmware and system ranges" in e for e in failures))
        self.assertTrue(any("expected the alora_fifo partition" in e for e in failures))

    def test_every_build_option_is_documented_in_both_languages(self):
        self.append("include/project_config.h", "\n#if defined(ADAPTIVE_LORA_UNDOCUMENTED)\n#endif\n")
        # Built at run time, so the name does not occur in this test's own source.
        missing = "ADAPTIVE_LORA_" + "SF10_RETRIES"
        self.append("docs/zh-CN/CONFIGURATION.md", f"\n`{missing}`\n")
        self.expect("en/CONFIGURATION.md: build option ADAPTIVE_LORA_UNDOCUMENTED",
                    "zh-CN/CONFIGURATION.md: build option ADAPTIVE_LORA_UNDOCUMENTED",
                    f"zh-CN/CONFIGURATION.md: {missing} does not exist")

    def test_github_heading_anchors(self):
        self.assertEqual("err-089--audit-gaps-in-procedures-and-references",
                         heading_slug("ERR-089 — Audit gaps in procedures and references"))
        self.assertEqual("migrate-a-board-provisioned-before-030",
                         heading_slug("Migrate a board provisioned before 0.3.0"))
        self.assertEqual({"a", "a-1", "b-c", "kept"}, anchors("# A\n## A\n```\n# Fenced\n```\n### B `c`\n<a name=\"kept\"></a>"))

    def test_capacity_table_follows_the_frame_model(self):
        self.mutate("docs/en/SCHEDULED_LINK.md", "| 9 | 472.064 | 613.564 | 660.064 | 5 | 7 | 7 |", "| 9 | 472.064 | 613.564 | 660.064 | 5 | 8 | 7 |")
        self.mutate("docs/zh-CN/SCHEDULED_LINK.md", "| 7 | 143.616 |", "| 7 | 143.6 |")
        self.expect("docs/en/SCHEDULED_LINK.md: the capacity row of SF9", "docs/zh-CN/SCHEDULED_LINK.md: the capacity row of SF7")

    def test_project_sources_keep_the_license_line(self):
        self.mutate("include/radio_config.h", "// SPDX-License-Identifier: GPL-3.0-only", "// Radio settings")
        self.assertTrue(any("include/radio_config.h: missing SPDX" in e for e in check(self.root)))

    def test_new_sources_need_the_copyright_line(self):
        spdx = "SPDX-License-Identifier: GPL-3.0-only"
        line = "Copyright (C) 2026-2027 I Gede Bagus Jayendra. Attribution terms: see NOTICE"
        for name, mark in (("src/new.cpp", "//"), ("include/new.h", "//"), ("test/new.c", "//"), ("tools/new.inc", "//"),
                           ("tools/new.py", "#"), ("tools/new.sh", "#!/bin/sh\n#")):
            self.write(name, f"{mark} {spdx}\n\n{mark} {line}\n")
        self.write("src/good.h", f"// {spdx}\n// {line}\n")
        self.write("tools/good.sh", f"#!/bin/sh\n# {spdx}\n# {line}\n")
        failures = [error.split(":")[0] for error in check(self.root) if "missing the copyright line" in error]
        self.assertEqual(["src/new.cpp", "include/new.h", "test/new.c", "tools/new.inc", "tools/new.py", "tools/new.sh"], failures)

    def test_timing_and_wire_constants_are_pinned(self):
        self.mutate("src/common/protocol/multiclient_protocol.h", "kRadioGuardUs = 80000", "kRadioGuardUs = 60000")
        self.mutate("src/common/protocol/secure_wire.h", "signingBudgetUs = 200000", "signingBudgetUs = 100000")
        failures = check(self.root)
        self.assertTrue(any("approved kRadioGuardUs" in error for error in failures))
        self.assertTrue(any("approved signingBudgetUs" in error for error in failures))

    def test_phy_and_payload_regressions(self):
        self.mutate("include/radio_config.h", "dataSf = 7", "dataSf = 9")
        self.mutate("include/project_config.h", "kDefaultPayloadCeiling = 32", "kDefaultPayloadCeiling = 48")
        failures = check(self.root)
        self.assertTrue(any("approved dataSf" in error for error in failures))
        self.assertTrue(any("approved kDefaultPayloadCeiling" in error for error in failures))

    def test_provisioning_tool_limits_follow_the_firmware(self):
        self.assertEqual([], [e for e in check(self.root) if "secure_provision.py" in e])
        self.mutate("tools/regional_profiles.py", "MAX_TX_POWER_DBM = 22", "MAX_TX_POWER_DBM = 20")
        self.mutate("include/board_profile.h", "bandLowKhz = 902000", "bandLowKhz = 863000")
        self.mutate("tools/secure_provision.py", "MAX_PAYLOAD_BYTES = 64", "MAX_PAYLOAD_BYTES = 68")
        failures = check(self.root)
        self.assertTrue(any("MAX_TX_POWER_DBM must equal maxTxPowerDbm" in e for e in failures))
        self.assertTrue(any("BAND_LOW_KHZ must equal bandLowKhz" in e for e in failures))
        self.assertTrue(any("MAX_PAYLOAD_BYTES must equal the DATA frame limit" in e for e in failures))

    def test_rejects_github_incompatible_operator_macro(self):
        self.mutate("docs/en/SCHEDULED_LINK.md", r"\mathrm{air}", r"\operatorname{air}")
        self.assertTrue(any("GitHub-compatible math macros" in e for e in check(self.root)))

    def test_inline_math_that_github_changes_is_rejected(self):
        for text, reason in (("The rate $\\lambda_i$ grows.", "plain"), ("| $`|S|`$ | size |", "bar"),
                             ("| $`\\lvert S\\rvert`$ | `$HOME/$USER` |", ""), ("```sh\necho $A $B\n```", ""),
                             ("Use $`\\operatorname{x}`$.", "macros")):
            with self.subTest(text=text):
                found = " ".join(problem for _, problem in math_errors(text))
                self.assertIn(reason, found) if reason else self.assertEqual(found, "")

    def test_regional_profiles_follow_the_firmware_table(self):
        self.assertEqual([], [e for e in check(self.root) if "regional_profiles" in e])
        self.mutate("tools/regional_profiles.py", '"eirp_ddbm": {"gateway": 260, "client": 200}',
                    '"eirp_ddbm": {"gateway": 270, "client": 200}')
        self.mutate("include/regional_profiles.h", '"US_FCC_15_249", 902000', '"US_FCC_15_249", 903000')
        self.mutate("include/board_profile.h", "txPowerAllowanceDdb = 10", "txPowerAllowanceDdb = 0")
        failures = check(self.root)
        self.assertTrue(any("ID_920_923 differs from tools/regional_profiles.py" in e for e in failures))
        self.assertTrue(any("US_FCC_15_249 differs from tools/regional_profiles.py" in e for e in failures))
        self.assertTrue(any("TX_POWER_ALLOWANCE_DDB must equal txPowerAllowanceDdb" in e for e in failures))


    # Figures, equations and translations

    def test_translations_share_equations_figures_and_commands(self):
        self.append("docs/zh-CN/RF_PROFILES.md", "\n```math\nx=1\n```\n")
        self.append("docs/en/OPERATIONS.md", "\n![Frame](../assets/adaptive-frame.svg)\n")
        self.append("docs/zh-CN/BENCH_RUNBOOK.md", "\n```sh\npio run -e native\n```\n")
        self.expect("docs/zh-CN/RF_PROFILES.md: equations differ from", "docs/zh-CN/OPERATIONS.md: figures differ from",
                    "docs/zh-CN/BENCH_RUNBOOK.md: commands differ from")

    def test_single_backslash_row_breaks_are_rejected(self):
        self.assertEqual([(3, "use double backslashes for aligned math row breaks")],
                         math_errors("```math\na&=b,\\\\\nc&=d,\\\ne&=f\n```"))


if __name__ == "__main__":
    unittest.main()
