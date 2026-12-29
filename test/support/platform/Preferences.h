// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#ifndef ADAPTIVE_LORA_NATIVE_TEST
#error "Native Preferences adapter must never be used in firmware"
#endif
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

// Host stand-in for the Arduino-ESP32 Preferences class with the same member
// signatures. Entries are kept per partition label, namespace and key, and
// every begin is recorded, so a test can check where the firmware adapter
// writes (ERR-023). No partition label means the default "nvs" partition.
class Preferences {
public:
    struct Open {
        std::string name;
        std::string partition;
        bool readOnly = false;
    };
    static std::vector<Open>& opened() { static std::vector<Open> calls; return calls; }
    static std::map<std::string, std::vector<uint8_t>>& entries() {
        static std::map<std::string, std::vector<uint8_t>> stored;
        return stored;
    }
    static void reset() { opened().clear(); entries().clear(); }
    static size_t entriesIn(const char* partition) {
        const std::string prefix = std::string(partition) + "/";
        size_t count = 0;
        for (const auto& entry : entries()) count += entry.first.compare(0, prefix.size(), prefix) == 0;
        return count;
    }

    bool begin(const char* name, bool readOnly = false, const char* partitionLabel = nullptr) {
        if (open_ || !name) return false;
        const std::string partition = partitionLabel ? partitionLabel : "nvs";
        opened().push_back({name, partition, readOnly});
        prefix_ = partition + "/" + name + "/";
        // nvs_open fails for a read-only namespace that holds no entries.
        if (readOnly && !holdsNamespace()) return false;
        open_ = true;
        readOnly_ = readOnly;
        return true;
    }
    void end() { open_ = false; }
    size_t getBytesLength(const char* key) {
        const auto* value = find(key);
        return value ? value->size() : 0;
    }
    bool isKey(const char* key) { return find(key) != nullptr; }
    size_t getBytes(const char* key, void* bytes, size_t capacity) {
        const auto* value = find(key);
        if (!value || !bytes || value->size() > capacity) return 0;
        std::memcpy(bytes, value->data(), value->size());
        return value->size();
    }
    size_t putBytes(const char* key, const void* bytes, size_t length) {
        if (!open_ || readOnly_ || !key || !bytes || !length) return 0;
        const auto* begin = static_cast<const uint8_t*>(bytes);
        entries()[prefix_ + key].assign(begin, begin + length);
        return length;
    }

private:
    const std::vector<uint8_t>* find(const char* key) const {
        if (!open_ || !key) return nullptr;
        const auto entry = entries().find(prefix_ + key);
        return entry == entries().end() ? nullptr : &entry->second;
    }
    bool holdsNamespace() const {
        const auto entry = entries().lower_bound(prefix_);
        return entry != entries().end() && entry->first.compare(0, prefix_.size(), prefix_) == 0;
    }
    std::string prefix_;
    bool open_ = false;
    bool readOnly_ = false;
};
