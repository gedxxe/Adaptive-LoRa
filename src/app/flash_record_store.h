// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "payload_queue.h"

namespace adaptive_lora {
constexpr char kDeliveryPartition[] = "alora_fifo";
constexpr uint8_t kDeliverySubtype = 0x40;
constexpr uint32_t kDeliveryOffset = 0x680000;
constexpr uint32_t kDeliverySize = 0x40000;
constexpr uint32_t kDeliverySectorSize = 4096;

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
class FlashRecordStore final : public RecordStore {
public:
    explicit FlashRecordStore(DeliveryFlash& flash) : flash_(flash) {}
    bool begin(uint16_t network, uint16_t node, uint16_t gateway, uint32_t generation);
    bool append(const StoredRecord& record) override;
    bool popFront() override;
    size_t load(StoredRecord* out, size_t capacity) override;
    bool setEnabled(bool enabled);
    bool enabled() const { return enabled_; }
    bool healthy() const { return healthy_; }
    uint8_t depth() const { return count_; }
private:
    bool commit(bool enabled, bool drop, const StoredRecord* add);
    DeliveryFlash& flash_;
    StoredRecord records_[kPayloadQueueDepth]{};
    uint32_t serial_ = 0, generation_ = 0;
    uint16_t network_ = 0, node_ = 0, gateway_ = 0;
    uint8_t count_ = 0, slot_ = 0;
    bool healthy_ = false, enabled_ = true;
};
}
