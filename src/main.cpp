// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include <Arduino.h>
#include <esp_attr.h>
#include <esp_core_dump.h>

#include "app/esp32_firmware.h"

// Skip the prebuilt SDK's core dump initialization and panic writer. The
// writer must be callable with the flash cache disabled, even before setup().
extern "C" void __wrap_esp_core_dump_init() {}
extern "C" void IRAM_ATTR __wrap_esp_core_dump_write(panic_info_t*) {}

namespace {
adaptive_lora::Esp32Firmware runtime;
}

void setup() {
    runtime.setup();
}

void loop() {
    runtime.loop();
}
