# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Firmware module boundaries: the include graph follows the documented layers."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
INCLUDE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', re.M)

# Each firmware module and the modules it may include, lowest layer first
# (docs/en/CONFIGURATION.md#module-boundaries). Dependencies point down only.
ALLOWED = {
    "config": set(),
    "protocol": {"config"},
    "settings": {"config", "protocol"},
    "radio": {"config"},
    "diagnostics": {"config", "protocol", "settings", "radio"},
    "app": {"config", "protocol", "settings", "radio", "diagnostics"},
    "entry": {"app"},
}
MODULE_DIRS = {
    "include": "config",
    "src/common/protocol": "protocol",
    "src/common/config": "settings",
    "src/common/radio": "radio",
    "src/common/diagnostics": "diagnostics",
    "src/app": "app",
}
# SDK and board headers stay in the adapters and the composition root, so
# the protocol, settings and policy code builds and runs on any host.
PLATFORM = re.compile(r"^(Arduino|RadioLib|SPI|Wire|Preferences|bootloader_random)\.h$|^(esp_(?!timer)|driver/|freertos/)")
PLATFORM_FILES = {
    "src/main.cpp", "src/app/esp32_firmware.h", "src/app/esp32_delivery_flash.h", "src/app/firmware_runtime.cpp",
    "src/app/preferences_config_storage.h", "src/common/radio/sx1262_hardware.h",
    "src/common/radio/sx1262_hardware.cpp", "src/common/diagnostics/oled_status_display.cpp",
    "src/common/diagnostics/serial_logger.cpp",
}
# The monotonic clock seam. Pure modules take time as an argument instead.
CLOCK_FORBIDDEN = {"config", "protocol", "settings"}
PURE_FILES = {"src/app/adr_policy.h", "src/app/adr_policy.cpp"}
CRYPTO_FILES = {"src/common/protocol/secure_crypto.h", "src/common/protocol/secure_crypto.cpp",
                "src/app/secure_link.cpp"}


def module_of(path):
    relative = path.relative_to(ROOT).as_posix()
    if relative == "src/main.cpp":
        return "entry"
    for folder, module in MODULE_DIRS.items():
        if relative.startswith(folder + "/"):
            return module
    raise AssertionError(f"{relative} belongs to no firmware module")


def sources():
    for folder in ("include", "src"):
        for path in sorted((ROOT / folder).rglob("*")):
            if path.suffix in (".h", ".cpp"):
                yield path


def resolve(path, target):
    for base in (path.parent, ROOT / "src", ROOT / "include"):
        candidate = (base / target).resolve()
        if candidate.is_file():
            return candidate
    return None


def graph():
    edges = []
    for path in sources():
        for kind, target in INCLUDE.findall(path.read_text(encoding="utf-8")):
            found = resolve(path, target) if kind == '"' else None
            edges.append((path, kind, target, found))
    return edges


class ArchitectureTests(unittest.TestCase):
    def test_project_includes_resolve_and_point_down_the_layers(self):
        errors = []
        for path, kind, target, found in graph():
            source = path.relative_to(ROOT).as_posix()
            if kind == '"' and found is None:
                errors.append(f"{source}: unresolved include {target}")
            elif found is not None:
                here, there = module_of(path), module_of(found)
                if here != there and there not in ALLOWED[here]:
                    errors.append(f"{source} ({here}) includes {target} ({there})")
        self.assertEqual([], errors)

    def test_module_graph_has_no_cycle(self):
        depends = {module: set() for module in ALLOWED}
        for path, _, _, found in graph():
            if found is not None and module_of(path) != module_of(found):
                depends[module_of(path)].add(module_of(found))
        visiting, done = set(), set()

        def visit(module, trail):
            self.assertNotIn(module, visiting, " -> ".join(trail + [module]))
            if module in done:
                return
            visiting.add(module)
            for nxt in sorted(depends[module]):
                visit(nxt, trail + [module])
            visiting.discard(module)
            done.add(module)

        for module in sorted(depends):
            visit(module, [])

    def test_sdk_headers_stay_in_adapters_and_the_composition_root(self):
        errors = []
        for path, kind, target, _ in graph():
            source = path.relative_to(ROOT).as_posix()
            module = module_of(path)
            if kind != "<":
                continue
            if PLATFORM.search(target) and source not in PLATFORM_FILES:
                errors.append(f"{source}: SDK header {target} outside an adapter")
            if target == "esp_timer.h" and (module in CLOCK_FORBIDDEN or source in PURE_FILES):
                errors.append(f"{source}: clock header in a pure module")
            if target.startswith("mbedtls/") and source not in CRYPTO_FILES:
                errors.append(f"{source}: crypto library outside the security modules")
        self.assertEqual([], errors)

    def test_the_slot_selection_uses_nothing_that_takes_heap_memory(self):
        # std::stable_sort of a short table allocates with the library of the board, not with every library on a PC (ERR-238).
        for name in ("span_schedule.h", "demand_schedule.h"):
            source = re.sub(r"//[^\n]*|/\*.*?\*/", "", (ROOT / "src/common/protocol" / name).read_text(encoding="utf-8"), flags=re.S)
            self.assertEqual([], re.findall(r"\b(?:stable_sort|stable_partition|inplace_merge|get_temporary_buffer|new|malloc|vector|function|make_unique)\b", source), name)

    def test_sf_policy_includes_only_its_parameters(self):
        for path, kind, target, found in graph():
            source = path.relative_to(ROOT).as_posix()
            if source in PURE_FILES and kind == '"':
                self.assertIn(found.name, {"adr_policy.h", "radio_config.h"}, source)


if __name__ == "__main__":
    unittest.main()
