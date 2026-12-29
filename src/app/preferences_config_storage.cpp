// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "preferences_config_storage.h"

namespace adaptive_lora {
bool PreferencesConfigStorage::begin(const char* name, bool readOnly) {
    // The partition is initialized here without erase. The Arduino
    // core formats only the default nvs partition at startup (ERR-023).
    return preferences_.begin(name, readOnly, partition_);
}
size_t PreferencesConfigStorage::getBytesLength(const char* key) {
    return preferences_.getBytesLength(key);
}
bool PreferencesConfigStorage::contains(const char* key) {
    return preferences_.isKey(key);
}
size_t PreferencesConfigStorage::getBytes(const char* key, void* bytes, size_t capacity) {
    return preferences_.getBytes(key, bytes, capacity);
}
size_t PreferencesConfigStorage::putBytes(const char* key, const void* bytes, size_t length) {
    return preferences_.putBytes(key, bytes, length);
}
void PreferencesConfigStorage::end() { preferences_.end(); }
}  // namespace adaptive_lora
