// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "common/config/device_config.h"
#include "config_storage.h"
namespace adaptive_lora {
class NvsConfigStore {
public:
    explicit NvsConfigStore(ConfigStorage& storage) : storage_(storage) {}
    const char* load(DeviceConfig& config);
    // Writes a schema 2 record and verifies it by reading it back.
    const char* save(const DeviceConfig& config);
    // Schema of the record that the last successful load read, or 0.
    uint16_t storedSchema() const { return storedSchema_; }
private:
    ConfigStorage& storage_;
    uint16_t storedSchema_ = 0;
};
}
