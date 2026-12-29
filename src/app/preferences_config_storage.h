// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include <Preferences.h>
#include "config_storage.h"
#include "project_config.h"

namespace adaptive_lora {
// The only Preferences adapter. No config policy here. Esp32Firmware owns
// one instance on alora_nvs for the role and credentials and one on the
// default "nvs" partition for the reset history (RestartGuard), which the
// Arduino core may format without harm to the node's identity.
class PreferencesConfigStorage final : public ConfigStorage {
public:
    // nullptr selects the default "nvs" partition that the core initializes.
    explicit PreferencesConfigStorage(const char* partition = kNvsPartition) : partition_(partition) {}
    bool begin(const char* name, bool readOnly) override;
    size_t getBytesLength(const char* key) override;
    bool contains(const char* key) override;
    size_t getBytes(const char* key, void* bytes, size_t capacity) override;
    size_t putBytes(const char* key, const void* bytes, size_t length) override;
    void end() override;
private:
    const char* partition_;
    Preferences preferences_;
};
}  // namespace adaptive_lora
