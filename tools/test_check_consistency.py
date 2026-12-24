# SPDX-License-Identifier: GPL-3.0-only
from pathlib import Path
import shutil
import tempfile
import unittest

from check_consistency import (ADR_FIGURE, AGENT_STATE, ALGORITHM_FIGURES, APPROVED_SETTINGS, ARCHIVE, CLAUDE, LINK_DOCS,
                               OPERATOR_DOCS, RECORDS, anchors, check, current_text, heading_slug, math_errors)


class ConsistencyTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        source = Path(__file__).resolve().parents[1]
        # Empty targets suffice for link existence checks; copy only inspected inputs.
        for folder in ("docs", "logs"):
            for original in (source / folder).rglob("*"):
                if original.is_file() and original.suffix in (".md", ".py", ".svg", ".png", ".cpp", ".h", ".tex", ".log", ".csv", ".txt", ".gz", ".json"):
                    target = self.root / original.relative_to(source)
                    target.parent.mkdir(parents=True, exist_ok=True)
                    target.touch()
        # The build option check reads every source, test and tool file.
        for folder in ("src", "include", "test", "tools"):
            shutil.copytree(source / folder, self.root / folder, dirs_exist_ok=True,
                            ignore=shutil.ignore_patterns("__pycache__"))
        shutil.copytree(source / ".github/workflows", self.root / ".github/workflows")
        names = set(LINK_DOCS) | set(OPERATOR_DOCS) | set(APPROVED_SETTINGS) | set(ALGORITHM_FIGURES) | set(RECORDS) | {
                ADR_FIGURE, ARCHIVE, CLAUDE, "VERSION", "platformio.ini", "partitions.csv", "LICENSE", "THIRD_PARTY.md",
                "CHANGELOG.md", "docs/research/DUTY_LIMITED_MODE.md", "tools/secure_provision.py",
                ".github/pull_request_template.md"}
        for name in names:
            target = self.root / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source / name, target)

    def mutate(self, name, old, new):
        path = self.root / name
        text = path.read_text(encoding="utf-8")
        self.assertIn(old, text)
        path.write_text(text.replace(old, new, 1), encoding="utf-8")

    def test_current_repository_passes(self):
        self.assertEqual([], check(self.root))

    def test_history_cannot_hide_wrong_current_version(self):
        version = (self.root / "VERSION").read_text().strip()
        self.mutate("docs/en/PROGRESS.md", f"`{version}`", "`9.9.9-alpha.9`")
        self.mutate("docs/zh-CN/PROGRESS.md", f"`{version}` / `7`", f"`{version}` / `6`")
        failures = check(self.root)
        self.assertTrue(any("en/PROGRESS.md: current firmware" in e for e in failures))
        self.assertTrue(any("zh-CN/PROGRESS.md: current firmware/protocol row" in e for e in failures))

    def test_operator_pages_state_the_firmware_schedule_version(self):
        self.mutate("docs/en/SECURE_DEPLOYMENT.md", "`schedule_version` | `4`", "`schedule_version` | `3`")
        self.mutate("docs/en/THREAT_MODEL.md", "schedule_version=4", "schedule_version=5")
        failures = check(self.root)
        self.assertTrue(any("SECURE_DEPLOYMENT.md:" in e and "schedule_version 3" in e for e in failures))
        self.assertTrue(any("THREAT_MODEL.md:" in e and "schedule_version 5" in e for e in failures))

    def test_unknown_build_environment_is_rejected(self):
        path = self.root / "platformio.ini"
        path.write_text(path.read_text(encoding="utf-8") + "\n[env:heltec_wifi_lora_32_V3_adaptive]\nboard = x\n",
                        encoding="utf-8")
        self.assertTrue(any("expected only heltec_wifi_lora_32_V3_secure" in e for e in check(self.root)))

    def test_freshness_environment_keeps_default_firmware_settings(self):
        self.mutate("platformio.ini", "-DADAPTIVE_LORA_SCHEDULER=1", "-DADAPTIVE_LORA_SCHEDULER=0")
        self.assertTrue(any("heltec_freshness must inherit the default" in e for e in check(self.root)))

    def test_default_environment_cannot_silently_select_freshness(self):
        self.mutate("platformio.ini", "-Werror", "-Werror\n    -D ADAPTIVE_LORA_SCHEDULER=1")
        self.assertTrue(any("default scheduler" in e for e in check(self.root)))
        self.mutate("platformio.ini", "-D ADAPTIVE_LORA_SCHEDULER", "-DADAPTIVE_LORA_SCHEDULER")
        self.assertTrue(any("default scheduler" in e for e in check(self.root)))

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
        header = self.root / "include/project_config.h"
        header.write_text(header.read_text(encoding="utf-8") + "\n#if defined(ADAPTIVE_LORA_UNDOCUMENTED)\n#endif\n",
                          encoding="utf-8")
        # Built at run time, so the name does not occur in this test's own source.
        missing = "ADAPTIVE_LORA_" + "SF10_RETRIES"
        self.mutate("docs/zh-CN/BUILD_OPTIONS.md", "`ADAPTIVE_LORA_SF10_RETRY`", f"`{missing}`")
        failures = check(self.root)
        self.assertTrue(any("en/BUILD_OPTIONS.md: build option ADAPTIVE_LORA_UNDOCUMENTED" in e for e in failures))
        self.assertTrue(any(f"zh-CN/BUILD_OPTIONS.md: {missing} does not exist" in e for e in failures))

    def test_bad_build_environment_is_reported(self):
        self.mutate("docs/en/BENCH_RUNBOOK.md", "pio run -e heltec_wifi_lora_32_V3_secure -t upload",
                    "pio run -e heltec_wifi_lora_32_V3_adaptive -t upload")
        failures = check(self.root)
        self.assertTrue(any("flash and provisioning commands" in e for e in failures))
        self.assertTrue(any("unknown build environment heltec_wifi_lora_32_V3_adaptive" in e for e in failures))

    def test_broken_current_link_is_reported(self):
        self.mutate("AGENTS.md", "(docs/agents/CONTEXT.md)", "(docs/en/MISSING.md)")
        self.assertTrue(any("broken relative link" in e for e in check(self.root)))

    def test_physical_pass_claim_is_rejected(self):
        self.mutate("docs/en/PROGRESS.md", "| Field test | Radio range and timing measurements pending |",
                    "| Field test | PASS |")
        self.assertTrue(any("field test and timing" in e for e in check(self.root)))

    def test_archived_body_is_preserved_but_notice_is_required(self):
        path = self.root / ARCHIVE
        with path.open("a", encoding="utf-8") as output:
            output.write("\nHistorical board and pio run -e historical_board\n")
        self.assertEqual([], check(self.root))
        self.mutate(ARCHIVE, "<!-- archived-contract -->", "<!-- missing -->")
        self.assertTrue(any("archival notice" in e for e in check(self.root)))

    def test_agent_pages_name_real_builds_and_links(self):
        self.mutate("docs/agents/VERIFY.md", "pio test -e native -v", "pio test -e native_missing -v")
        self.mutate("docs/agents/BACKLOG.md", "(../en/PROGRESS.md)", "(../en/MISSING.md)")
        failures = check(self.root)
        self.assertTrue(any("docs/agents/VERIFY.md" in e and "native_missing" in e for e in failures))
        self.assertTrue(any("docs/agents/BACKLOG.md" in e and "broken relative link" in e for e in failures))

    def test_github_heading_anchors(self):
        self.assertEqual("err-089--audit-gaps-in-procedures-and-references",
                         heading_slug("ERR-089 — Audit gaps in procedures and references"))
        self.assertEqual("migrate-a-board-provisioned-before-030",
                         heading_slug("Migrate a board provisioned before 0.3.0"))
        self.assertEqual({"a", "a-1", "b-c", "kept"}, anchors("# A\n## A\n```\n# Fenced\n```\n### B `c`\n<a name=\"kept\"></a>"))

    def test_broken_anchor_in_current_page_is_reported(self):
        self.mutate("AGENTS.md", "docs/agents/README.md#reading-order", "docs/agents/README.md#missing-section")
        failures = check(self.root)
        self.assertTrue(any("broken anchor docs/agents/README.md#missing-section" in e for e in failures))
        self.assertTrue(any("link the agent reading order" in e for e in failures))

    def test_research_result_anchor_is_checked_in_both_progress_pages(self):
        self.mutate("docs/research/DUTY_LIMITED_MODE.md",
                    "### Iteration 073 paired 1 % duty comparison", "### Changed results heading")
        failures = check(self.root)
        for language in ("en", "zh-CN"):
            self.assertTrue(any(f"docs/{language}/PROGRESS.md: broken anchor" in error for error in failures))

    def test_state_ledger_follows_the_records(self):
        state = (self.root / AGENT_STATE).read_text(encoding="utf-8")
        iteration = next(line for line in state.splitlines() if line.startswith("| Last iteration |"))
        self.mutate(AGENT_STATE, iteration, "| Last iteration | 001 |")
        self.mutate("VERSION", (self.root / "VERSION").read_text(encoding="utf-8").strip(), "9.9.9")
        failures = check(self.root)
        self.assertTrue(any("STATE.md: Last iteration must be" in e for e in failures))
        self.assertTrue(any("STATE.md: Firmware must be `9.9.9`" in e for e in failures))

    def test_agent_pages_need_the_index_and_reading_order(self):
        extra = self.root / "docs/agents/roles/EXTRA.md"
        extra.write_text("# Extra\n", encoding="utf-8")
        self.mutate("docs/agents/README.md", "## Reading order", "## Reading list")
        failures = check(self.root)
        self.assertTrue(any("roles/EXTRA.md is missing from the guide" in e for e in failures))
        self.assertTrue(any("reading order must list" in e for e in failures))

    def test_claude_entry_point_imports_the_contract(self):
        self.mutate(CLAUDE, "@AGENTS.md", "AGENTS.md")
        self.assertTrue(any("must import AGENTS.md" in e for e in check(self.root)))

    def test_rotation_tables_follow_the_published_equations(self):
        self.mutate("docs/en/SCHEDULED_LINK.md", "| 128 | 645 s | 960 s |", "| 128 | 640 s | 960 s |")
        self.mutate("docs/zh-CN/SCHEDULED_LINK.md", "| 84 | 420 秒 | 630 秒 |", "| 84 | 420 秒 | 600 秒 |")
        self.mutate("docs/en/SCHEDULED_LINK.md", "| SF7 | 3 | 13.648 |", "| SF7 | 3 | 13.600 |")
        failures = check(self.root)
        self.assertTrue(any("en/SCHEDULED_LINK.md: v7 sweep row for 128" in e for e in failures))
        self.assertTrue(any("zh-CN" in e and "v7 sweep row for 84" in e for e in failures))
        self.assertTrue(any("v7 frame budget row for SF7" in e for e in failures))

    def test_project_sources_keep_the_license_line(self):
        self.mutate("include/radio_config.h", "// SPDX-License-Identifier: GPL-3.0-only", "// Radio settings")
        self.assertTrue(any("include/radio_config.h: missing SPDX" in e for e in check(self.root)))

    def test_bad_current_region_markers_are_rejected(self):
        with self.assertRaises(ValueError):
            current_text("<!-- current-state:start --> no end")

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

    def test_readmes_share_the_same_figures(self):
        self.mutate("README.zh-CN.md", "adaptive-architecture.svg", "adaptive-frame.svg")
        self.assertTrue(any("shared architecture figure" in e for e in check(self.root)))

    def test_readmes_share_the_two_role_algorithm(self):
        self.mutate("README.zh-CN.md", "adaptive-algorithm-client.png", "missing-client.png")
        self.assertTrue(any("embed both algorithm figures" in e for e in check(self.root)))

    def test_readmes_link_the_build_options(self):
        path = self.root / "README.md"
        path.write_text(path.read_text(encoding="utf-8").replace("](docs/en/BUILD_OPTIONS.md)", "](docs/en/PROGRESS.md)"),
                        encoding="utf-8")
        self.assertTrue(any("README.md: link directly to setup, protocol and build options" in e
                            for e in check(self.root)))

    def test_algorithm_requires_a_png(self):
        (self.root / ALGORITHM_FIGURES[0]).write_text("", encoding="utf-8")
        self.assertTrue(any("missing or invalid algorithm PNG" in e for e in check(self.root)))

    def test_both_protocol_guides_show_the_sf_recovery_algorithm(self):
        self.mutate("docs/zh-CN/SCHEDULED_LINK.md", Path(ADR_FIGURE).name, "adaptive-algorithm-gateway.png")
        self.assertTrue(any("expected the SF recovery figure" in e for e in check(self.root)))

    def test_protocol_pages_share_the_symbolic_reservation(self):
        self.mutate("docs/zh-CN/SCHEDULED_LINK.md", r"\le T_{\mathrm{frame}}", r"\le 15")
        self.assertTrue(any("same airtime equations" in e for e in check(self.root)))

    def test_rejects_github_incompatible_operator_macro(self):
        self.mutate("docs/en/SCHEDULED_LINK.md", r"\mathrm{hdr}", r"\operatorname{hdr}")
        self.assertTrue(any("GitHub-compatible math macros" in e for e in check(self.root)))

    def test_inline_math_that_github_changes_is_rejected(self):
        for text, reason in (("The rate $\\lambda_i$ grows.", "plain"), ("| $`|S|`$ | size |", "bar"),
                             ("| $`\\lvert S\\rvert`$ | `$HOME/$USER` |", ""), ("```sh\necho $A $B\n```", ""),
                             ("Use $`\\operatorname{x}`$.", "macros")):
            with self.subTest(text=text):
                found = " ".join(problem for _, problem in math_errors(text))
                self.assertIn(reason, found) if reason else self.assertEqual(found, "")

    def test_matching_readmes_can_still_have_invalid_math_row_breaks(self):
        for name in ("README.md", "README.zh-CN.md"):
            self.mutate(name, r"T_{\mathrm{sym}}(s)&=2^{s}/B,\\", r"T_{\mathrm{sym}}(s)&=2^{s}/B," + "\\")
        self.assertTrue(any("aligned math row breaks" in e for e in check(self.root)))

    def test_serial_status_must_match_the_firmware(self):
        self.mutate("docs/zh-CN/BENCH_RUNBOOK.md", "`protocol=7`", "`protocol=5`")
        self.mutate("docs/en/BENCH_RUNBOOK.md", "`loop_watchdog=1`", "`loop_watchdog=on`")
        failures = check(self.root)
        self.assertTrue(any("zh-CN/BENCH_RUNBOOK.md: serial status" in e and "protocol=7" in e for e in failures))
        self.assertTrue(any("en/BENCH_RUNBOOK.md: serial status" in e and "loop_watchdog=1" in e for e in failures))

    def test_probe_and_app_only_guidance_are_required(self):
        path = self.root / "docs/zh-CN/BENCH_RUNBOOK.md"
        path.write_text(path.read_text(encoding="utf-8").replace("`probe`", "`ping`"), encoding="utf-8")
        self.mutate("docs/en/BENCH_RUNBOOK.md", "ADAPTIVE_LORA_SECURE_APP_ONLY=1", "ADAPTIVE_LORA_SECURE_DEMO=1")
        failures = check(self.root)
        self.assertTrue(any("zh-CN/BENCH_RUNBOOK.md" in e and "`probe`" in e for e in failures))
        self.assertTrue(any("en/BENCH_RUNBOOK.md" in e and "SECURE_APP_ONLY" in e for e in failures))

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

    def test_install_and_migration_commands_are_required(self):
        self.mutate("docs/zh-CN/BENCH_RUNBOOK.md", "gateway-1.bin --apply", "gateway-1.bin --force")
        self.mutate("docs/en/BENCH_RUNBOOK.md", "--from-default-nvs --apply", "--from-default-nvs")
        failures = check(self.root)
        self.assertTrue(any("zh-CN/BENCH_RUNBOOK.md: flash and provisioning commands" in e for e in failures))
        self.assertTrue(any("en/BENCH_RUNBOOK.md: flash and provisioning commands" in e for e in failures))

    def test_option_pages_show_a_separate_build_directory(self):
        path = self.root / "docs/en/BUILD_OPTIONS.md"
        path.write_text(path.read_text(encoding="utf-8").replace("PLATFORMIO_BUILD_DIR=", "BUILD_DIR="),
                        encoding="utf-8")
        self.assertTrue(any("en/BUILD_OPTIONS.md: show an option build" in e for e in check(self.root)))


if __name__ == "__main__":
    unittest.main()
