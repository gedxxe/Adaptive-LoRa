// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include "flash_record_store.h"
#include <esp_partition.h>

namespace adaptive_lora {
class Esp32DeliveryFlash final : public DeliveryFlash {
public:
    bool open() override {
        auto* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
            static_cast<esp_partition_subtype_t>(kDeliverySubtype), kDeliveryPartition);
        partition_ = part && part->address == kDeliveryOffset && part->size == kDeliverySize &&
            !part->encrypted ? part : nullptr;
        return partition_ != nullptr;
    }
    bool read(uint32_t at, uint8_t* data, size_t size) override {
        return partition_ && esp_partition_read(partition_, at, data, size) == ESP_OK;
    }
    bool erase(uint32_t at) override {
        return partition_ && esp_partition_erase_range(partition_, at, kDeliverySectorSize) == ESP_OK;
    }
    bool write(uint32_t at, const uint8_t* data, size_t size) override {
        return partition_ && esp_partition_write(partition_, at, data, size) == ESP_OK;
    }
private:
    const esp_partition_t* partition_ = nullptr;
};
}
