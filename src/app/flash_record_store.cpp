// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "flash_record_store.h"
#include <algorithm>
#include <cstring>

namespace adaptive_lora {
namespace {
constexpr uint32_t kFormat = 0x31465141;  // AQF1.
constexpr uint32_t kCommitted = 0xA5C34B96;
constexpr uint8_t kSectors = kDeliverySize / kDeliverySectorSize;
constexpr size_t kHeader = 20, kRecord = 7 + multiclient::kMaxData;
constexpr size_t kChecksum = (kHeader + kPayloadQueueDepth * kRecord + 3) & ~size_t(3);
constexpr size_t kSeal = kChecksum + 4, kSnapshot = kSeal + 4;
static_assert(kSectors == 64 && kMaxSkippedSectors < kSectors / 2 && kDeliverySize % kDeliverySectorSize == 0 && kSnapshot <= kDeliverySectorSize);

uint32_t checksum(const uint8_t* data) {
    uint32_t value = 2166136261u;
    for (size_t i = 0; i < kChecksum; ++i) value = (value ^ data[i]) * 16777619u;
    return value;
}
// Whether the checksum is right once the serial number is taken as this one.
bool fits(uint8_t* image, uint32_t serial) {
    put32(image + 4, serial);
    return get32(image + kChecksum) == checksum(image);
}
bool valid(const uint8_t* image) {
    if (get32(image) != kFormat || get32(image + kChecksum) != checksum(image) ||
        !get32(image + 4) || image[18] > kPayloadQueueDepth || image[19] > 1 ||
        (!image[19] && image[18])) return false;
    for (uint8_t i = 0; i < image[18]; ++i) {
        const auto* entry = image + kHeader + i * kRecord;
        if (!get32(entry) || entry[6] > multiclient::kMaxData) return false;
    }
    return true;
}
constexpr uint8_t kReads = 3;
bool readAgain(DeliveryFlash& flash, uint32_t at, uint8_t* data, size_t size) {
    for (uint8_t i = 0; i < kReads; ++i) if (flash.read(at, data, size)) return true;
    return false;
}
// Reads the snapshot in a sector at the start. Valid contents without a clear commit word are a wrong read or a
// cut write of the word. Only a second equal answer counts as the cut write (ERR-271).
bool readSnapshot(DeliveryFlash& flash, uint8_t slot, uint8_t* image) {
    const auto at = uint32_t(slot) * kDeliverySectorSize;
    if (!readAgain(flash, at, image, kSnapshot)) return false;
    for (uint8_t i = 1; i < kReads; ++i) {
        const uint32_t word = get32(image + kSeal);
        if (word == kCommitted || !word || word == UINT32_MAX || !valid(image)) return true;
        if (!readAgain(flash, at, image, kSnapshot)) return false;
        if (get32(image + kSeal) == word) return true;
    }
    return true;
}
}

bool FlashRecordStore::begin(uint16_t network, uint16_t node, uint16_t gateway, uint32_t generation) {
    healthy_ = uncertain_ = false;
    serial_ = count_ = 0;
    bad_ = skipped_ = 0;
    enabled_ = true;
    network_ = network;
    node_ = node;
    gateway_ = gateway;
    generation_ = generation;
    if (!flash_.open()) return false;
    uint8_t image[kSnapshot];
    uint64_t damaged = 0;  // One bit for each sector with a commit word and wrong contents.
    bool unexpectedUncommitted = false;
    for (uint8_t slot = 0; slot < kSectors; ++slot) {
        if (!readSnapshot(flash_, slot, image)) return false;
        if (get32(image + kSeal) != kCommitted) {
            const bool blank = std::all_of(image, image + sizeof(image), [](uint8_t v) { return v == 0xff; });
            const auto firstWord = get32(image);
            // A factory-blank partition or a torn first snapshot can start
            // empty. Never initialize over unrelated storage data.
            if (!blank && (slot > kMaxSkippedSectors || (firstWord & kFormat) != kFormat)) unexpectedUncommitted = true;
            continue;
        }
        if (!valid(image)) {
            // A wrong read can also hit the contents. Only damage that every read repeats counts (ERR-314).
            bool repaired = false;
            for (uint8_t i = 1; i < kReads && !repaired; ++i) {
                if (!readAgain(flash_, uint32_t(slot) * kDeliverySectorSize, image, kSnapshot)) return false;
                repaired = get32(image + kSeal) == kCommitted && valid(image);
            }
            if (!repaired) {
                damaged |= uint64_t(1) << slot;
                continue;
            }
        }
        const uint32_t serial = get32(image + 4);
        if ((serial - 1) % kSectors != slot) return false;
        if (serial <= serial_) continue;
        serial_ = serial;
        slot_ = slot;
    }
    if (!serial_) return healthy_ = !unexpectedUncommitted && !damaged;
    // Never fall back past a damaged snapshot that can be the newest. It can lie only in the sectors that
    // the next commit after serial_ could reach. Any other damaged sector holds an old one (ERR-253).
    for (uint8_t step = 1; step <= kMaxSkippedSectors + 1; ++step) {
        const uint8_t slot = (slot_ + step) % kSectors;
        if (!(damaged >> slot & 1u)) continue;
        if (!readAgain(flash_, uint32_t(slot) * kDeliverySectorSize, image, sizeof(image))) return false;
        const uint32_t serial = get32(image + 4), newer = serial_ + step;
        if (newer > kSectors && fits(image, newer - kSectors)) continue;
        if ((serial != UINT32_MAX && serial >= serial_) || fits(image, newer)) return false;
    }
    if (!readAgain(flash_, uint32_t(slot_) * kDeliverySectorSize, image, sizeof(image)) ||
        !valid(image) || get32(image + kSeal) != kCommitted || get32(image + 4) != serial_) return false;
    const bool scoped = get32(image + 8) == generation_ && get16(image + 12) == network_ &&
        get16(image + 14) == node_ && get16(image + 16) == gateway_;
    if (!scoped && image[18]) return false;
    if (scoped) {
        enabled_ = image[19];
        count_ = image[18];
        for (uint8_t i = 0; i < count_; ++i) {
            const auto* entry = image + kHeader + i * kRecord;
            auto& record = records_[i];
            record.stream = get32(entry);
            record.sequence = get16(entry + 4);
            record.size = entry[6];
            std::memcpy(record.bytes, entry + 7, record.size);
        }
    }
    // Clear the commit words of the damaged old snapshots, or a later start meets them beside the newest one.
    const uint8_t retired[4]{};
    for (uint8_t slot = 0; slot < kSectors; ++slot)
        if (damaged >> slot & 1u) flash_.write(uint32_t(slot) * kDeliverySectorSize + kSeal, retired, 4);
    return healthy_ = true;
}

void FlashRecordStore::skip(uint8_t slot) {
    bad_ |= uint64_t(1) << slot;
    lastSkipped_ = slot;
    ++skipped_;
}

// The caller of the uncertain commit heard of a failure. Once the flash reads again, take the commit word back,
// so that RAM and flash agree, and go on. Without this one wrong read stops the queue until a reset (ERR-272).
bool FlashRecordStore::settle() {
    if (!uncertain_) return false;
    const auto at = uint32_t(lastSkipped_) * kDeliverySectorSize + kSeal;
    const uint8_t retired[4]{};
    uint8_t word[4];
    if (!flash_.read(at, word, 4)) return false;
    flash_.write(at, retired, 4);
    if (!flash_.read(at, word, 4) || get32(word) == kCommitted) return false;
    uncertain_ = false;
    return healthy_ = true;
}

bool FlashRecordStore::commit(bool enabled, uint8_t drop, const StoredRecord* add) {
    if ((!healthy_ && !settle()) || serial_ >= UINT32_MAX - kMaxSkippedSectors) return false;
    const auto isBad = [this](uint32_t serial) { return bad_ >> ((serial - 1) % kSectors) & 1u; };
    uint32_t serial = serial_ + 1;
    while (serial - serial_ <= kMaxSkippedSectors && isBad(serial)) ++serial;
    if (isBad(serial)) {  // So many in a row: perhaps the fault was not in the sectors. Try them again.
        bad_ = 0;
        serial = serial_ + 1;
    }
    const uint8_t next = (serial - 1) % kSectors;
    uint8_t keep[kPayloadQueueDepth], kept = 0;
    for (uint8_t i = 0; i < count_; ++i) if (!((drop >> i) & 1u)) keep[kept++] = i;
    const uint8_t count = kept + unsigned(add != nullptr);
    uint8_t image[kSnapshot]{};
    put32(image, kFormat);
    put32(image + 4, serial);
    put32(image + 8, generation_);
    put16(image + 12, network_);
    put16(image + 14, node_);
    put16(image + 16, gateway_);
    image[18] = count;
    image[19] = enabled;
    for (uint8_t i = 0; i < count; ++i) {
        const auto& record = i < kept ? records_[keep[i]] : *add;
        auto* entry = image + kHeader + i * kRecord;
        put32(entry, record.stream);
        put16(entry + 4, record.sequence);
        entry[6] = record.size;
        std::memcpy(entry + 7, record.bytes, record.size);
    }
    put32(image + kChecksum, checksum(image));
    if (!program(uint32_t(next) * kDeliverySectorSize, image)) {
        skip(next);
        return false;
    }
    for (uint8_t i = 0; i < kept; ++i) if (keep[i] != i) records_[i] = records_[keep[i]];
    if (add) records_[kept] = *add;
    count_ = count;
    slot_ = next;
    serial_ = serial;
    enabled_ = enabled;
    return true;
}

bool FlashRecordStore::program(uint32_t at, uint8_t* image) {
    uint8_t check[kSnapshot];
    // A cut erase leaves any mix of old and erased bits. Clear the old commit word
    // first, so that such a sector never counts as a damaged commit (ERR-243).
    const uint8_t retired[4]{};
    if (!flash_.read(at + kSeal, check, 4) ||
        (get32(check) != UINT32_MAX && !flash_.write(at + kSeal, retired, 4))) return false;
    if (!flash_.erase(at) || !flash_.write(at, image, kSeal) ||
        !flash_.read(at, check, sizeof(check)) || std::memcmp(image, check, kSeal) ||
        get32(check + kSeal) != UINT32_MAX) {
        // The caller hears of a failure, so this sector must not become a valid snapshot later.
        flash_.write(at + kSeal, retired, 4);
        return false;
    }
    put32(image + kSeal, kCommitted);
    // The return from a flash program can be uncertain. Read the commit
    // back before changing RAM. On unreadable or corrupt state stop I/O until settle().
    flash_.write(at + kSeal, image + kSeal, 4);
    if (!flash_.read(at, check, sizeof(check)) || std::memcmp(image, check, kSeal)) {
        healthy_ = false;
        uncertain_ = true;
        return false;
    }
    if (get32(check + kSeal) == kCommitted) return true;
    flash_.write(at + kSeal, retired, 4);
    return false;
}

bool FlashRecordStore::update(uint8_t drop, const StoredRecord* add) {
    uint8_t left = count_;
    for (uint8_t i = 0; i < kPayloadQueueDepth; ++i) if ((drop >> i) & 1u) {
        if (i >= count_) return false;
        --left;
    }
    if (!drop && !add) return false;
    if (add && (!enabled_ || left >= kPayloadQueueDepth || !add->stream || add->size > multiclient::kMaxData)) return false;
    return commit(enabled_, drop, add);
}
size_t FlashRecordStore::load(StoredRecord* out, size_t capacity) {
    if (!healthy_) return SIZE_MAX;
    std::copy_n(records_, std::min<size_t>(count_, capacity), out);
    return count_;
}
bool FlashRecordStore::setEnabled(bool enabled) {
    if (!healthy_ || enabled == enabled_) return healthy_;
    if (count_) return false;
    // The radio is off and a reboot follows, which forgets the bad sectors. Go past them now.
    for (uint8_t i = 0; i <= kMaxSkippedSectors && healthy_; ++i) if (commit(enabled, 0, nullptr)) return true;
    return false;
}
}
