// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#ifndef ADAPTIVE_LORA_NATIVE_TEST
#error "Fault-injecting storage must never be used in firmware"
#endif
// Deterministic storage faults for the reliability tests: a key-value store
// behind ConfigStorage whose next write can be cut short, corrupted or
// lost, and a RecordStore whose contents survive a simulated power loss.
// They model the failure, not the flash: no timing or wear is implied.
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>
#include "app/config_storage.h"
#include "app/payload_queue.h"

namespace adaptive_lora::test {
enum class WriteFault : uint8_t {
    NONE,
    TORN,          // Power lost mid-write: only the first bytes changed, call reports failure.
    CORRUPT,       // The write reports success but one byte is flipped in flash.
    LOST,          // The write reports failure and nothing changed.
    FAIL_OPEN,     // begin() for writing fails.
};

class FaultStorage final : public ConfigStorage {
public:
    std::map<std::string, std::vector<uint8_t>> entries;  // "namespace/key"
    WriteFault nextFault = WriteFault::NONE;
    size_t tornBytes = 7;
    unsigned writes = 0, failedWrites = 0, begins = 0;
    bool unreadable = false;  // Every begin fails, as with a missing partition.

    bool begin(const char* name, bool readOnly) override {
        ++begins;
        if (open_ || unreadable) return false;
        if (!readOnly && nextFault == WriteFault::FAIL_OPEN) { nextFault = WriteFault::NONE; return false; }
        prefix_ = std::string(name) + "/";
        if (readOnly) {
            bool any = false;
            for (const auto& e : entries) any = any || e.first.compare(0, prefix_.size(), prefix_) == 0;
            if (!any) return false;  // As nvs_open on an empty read-only namespace.
        }
        open_ = true;
        readOnly_ = readOnly;
        return true;
    }
    size_t getBytesLength(const char* key) override {
        const auto it = entries.find(prefix_ + key);
        return open_ && it != entries.end() ? it->second.size() : 0;
    }
    size_t getBytes(const char* key, void* bytes, size_t capacity) override {
        const auto it = entries.find(prefix_ + key);
        if (!open_ || it == entries.end() || it->second.size() > capacity) return 0;
        std::memcpy(bytes, it->second.data(), it->second.size());
        return it->second.size();
    }
    size_t putBytes(const char* key, const void* bytes, size_t length) override {
        if (!open_ || readOnly_) return 0;
        const auto* source = static_cast<const uint8_t*>(bytes);
        auto& stored = entries[prefix_ + key];
        const WriteFault fault = nextFault;
        nextFault = WriteFault::NONE;
        switch (fault) {
            case WriteFault::TORN: {
                if (stored.size() != length) stored.assign(length, 0xFF);
                std::memcpy(stored.data(), source, tornBytes < length ? tornBytes : length);
                ++failedWrites;
                return 0;
            }
            case WriteFault::LOST: ++failedWrites; return 0;
            case WriteFault::CORRUPT:
                stored.assign(source, source + length);
                stored[length / 2] ^= 0x5A;
                ++writes;
                return length;
            default:
                stored.assign(source, source + length);
                ++writes;
                return length;
        }
    }
    void end() override { open_ = false; }

private:
    std::string prefix_;
    bool open_ = false;
    bool readOnly_ = false;
};

// Durable FIFO in host memory. It survives a PayloadQueue reset because the
// test keeps it, and it can be told to fail its next append or pop.
class MemoryRecordStore final : public RecordStore {
public:
    std::deque<StoredRecord> records;
    size_t limit = kPayloadQueueDepth;
    bool failNextAppend = false, failNextPop = false;
    unsigned appends = 0, pops = 0;

    bool append(const StoredRecord& record) override {
        if (failNextAppend) { failNextAppend = false; return false; }
        if (records.size() >= limit) return false;
        records.push_back(record);
        ++appends;
        return true;
    }
    bool popFront() override {
        if (failNextPop) { failNextPop = false; return false; }
        if (records.empty()) return false;
        records.pop_front();
        ++pops;
        return true;
    }
    size_t load(StoredRecord* out, size_t capacity) override {
        size_t n = 0;
        for (const auto& r : records) {
            if (n == capacity) break;
            out[n++] = r;
        }
        return records.size();
    }
};
}  // namespace adaptive_lora::test
