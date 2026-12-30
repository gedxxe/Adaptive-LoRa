// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include "firmware_runtime.h"
#include "preferences_config_storage.h"
#include "esp32_delivery_flash.h"
#include "common/radio/sx1262_hardware.h"
#include <bootloader_random.h>
#include <esp_random.h>

namespace adaptive_lora {
// Hardware owners precede and outlive the sole production coordinator. Native
// tests construct that same coordinator with low-level fakes instead.
class Esp32Firmware {
public:
    void setup() { runtime_.setup(); }
    void loop() { runtime_.loop(); }
    SubmitResult submitPayload(const uint8_t* bytes, size_t length) { return runtime_.submitPayload(bytes, length); }
    void skipSample() { runtime_.skipSample(); }
    bool holdSample(const uint8_t* bytes, size_t length) { return runtime_.holdSample(bytes, length); }
    void setNextSampleAt(uint64_t atUs) { runtime_.setNextSampleAt(atUs); }
    PayloadResult payloadResult() const { return runtime_.payloadResult(); }
    // The stock Client owns its managed queue. Custom queues belong on a
    // FirmwareRuntime constructed without the managed delivery backend.
    void attachQueue(PayloadQueue* queue) { runtime_.attachQueue(queue); }
    void attachRecordSink(RecordSink& sink) { runtime_.attachRecordSink(sink); }
private:
    PreferencesConfigStorage configStorage_;
    // The reset history lives in the default nvs partition (RestartGuard).
    PreferencesConfigStorage historyStorage_{nullptr};
    Sx1262Hardware radioHardware_;
    OledStatusDisplay display_;
    Esp32DeliveryFlash deliveryFlash_;
    FlashRecordStore delivery_{deliveryFlash_};
    static int startupEntropy(void*, unsigned char* bytes, size_t size) {
        bootloader_random_enable();
        esp_fill_random(bytes, size);
        bootloader_random_disable();
        // Reject a stuck output. This is a startup sanity check, not an
        // entropy estimate or a replacement for the SDK entropy source.
        for (size_t i = 1; i < size; ++i)
            if (bytes[i] != bytes[0]) return 0;
        return -1;
    }
    FirmwareRuntime runtime_{configStorage_, radioHardware_, nullptr, nullptr, &display_, startupEntropy,
                             &historyStorage_, &delivery_};
};
}  // namespace adaptive_lora
