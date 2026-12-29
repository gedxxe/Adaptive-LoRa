// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include "payload_queue.h"

namespace adaptive_lora {
constexpr char kDeliveryPartition[] = "alora_fifo";
constexpr uint8_t kDeliverySubtype = 0x40;
constexpr uint32_t kDeliveryOffset = 0x680000;
constexpr uint32_t kDeliverySize = 0x40000;
constexpr uint32_t kDeliverySectorSize = 4096;
constexpr uint8_t kMaxSkippedSectors = 8;  // In a row between two snapshots.

class DeliveryFlash {
public:
    virtual ~DeliveryFlash() = default;
    virtual bool open() = 0;
    virtual bool read(uint32_t at, uint8_t* data, size_t size) = 0;
    virtual bool erase(uint32_t at) = 0;
    virtual bool write(uint32_t at, const uint8_t* data, size_t size) = 0;
};

// One snapshot per sector. The preceding committed snapshot survives every
// mutation. The board adapter owns the dedicated partition and bounds I/O.
// A sector that cannot be written is stepped over: the serial number goes on with the sector, so that
// serial and place always belong together. One call tries one sector, because an erase can take 500 ms.
class FlashRecordStore final : public RecordStore {
public:
    explicit FlashRecordStore(DeliveryFlash& flash) : flash_(flash) {}
    bool begin(uint16_t network, uint16_t node, uint16_t gateway, uint32_t generation);
    bool update(uint8_t drop, const StoredRecord* add) override;
    size_t load(StoredRecord* out, size_t capacity) override;
    bool setEnabled(bool enabled);
    bool enabled() const { return enabled_; }
    bool healthy() const { return healthy_; }
    uint8_t depth() const { return count_; }
    // Sectors that failed since the start, and the last one of them.
    uint32_t skippedSectors() const { return skipped_; }
    uint8_t lastSkippedSector() const { return lastSkipped_; }
private:
    bool commit(bool enabled, uint8_t drop, const StoredRecord* add);
    bool program(uint32_t at, uint8_t* image);
    void skip(uint8_t slot);
    bool settle();
    DeliveryFlash& flash_;
    StoredRecord records_[kPayloadQueueDepth]{};
    uint32_t serial_ = 0, generation_ = 0;
    uint16_t network_ = 0, node_ = 0, gateway_ = 0;
    uint64_t bad_ = 0;  // One bit for each sector that failed since the start.
    uint32_t skipped_ = 0;
    uint8_t count_ = 0, slot_ = 0, lastSkipped_ = 0;
    bool healthy_ = false, enabled_ = true;
    bool uncertain_ = false;  // Not healthy because the commit in sector lastSkipped_ could not be read back.
};
}
