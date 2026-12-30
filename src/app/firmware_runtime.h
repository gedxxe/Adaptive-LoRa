// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#if __has_include(<optional>)
#include <optional>
#else
#include <experimental/optional>
#endif
#include "nvs_config_store.h"
#include "provisioning_console.h"
#include "common/radio/radio_driver.h"
#include "common/diagnostics/oled_status_display.h"
#include "multiclient_link.h"
#include "health_report.h"
#include "record_filter.h"
#include "flash_record_store.h"

namespace adaptive_lora {
#if __has_include(<optional>)
namespace runtime_optional = std;
#else
// Legacy native libstdc++ has the same used operations in experimental/optional.
namespace runtime_optional = std::experimental;
#endif
// Loads the role and credentials, starts the radio and runs the wire-v10
// Gateway or Client. Without a valid role and credentials it stays in
// provisioning with application TX disabled.
class FirmwareRuntime {
public:
    // The role record selects the role, RF settings, payload ceiling and
    // workload. Without a receiver, accepted payloads are only logged.
    // history, if given, keeps the reset history for the restart backoff
    // (RestartGuard). Without it the backoff counts only this boot.
    FirmwareRuntime(ConfigStorage& storage, RadioHardware& hardware,
                    PayloadPort::Receiver receiver = nullptr, void* context = nullptr,
                    OledStatusDisplay* display = nullptr, secure::Entropy entropy = nullptr,
                    ConfigStorage* history = nullptr, FlashRecordStore* delivery = nullptr)
        : storage_(storage), entropy_(entropy), store_(storage), radio_(hardware),
          payload_(receivePayload, this), receiver_(receiver), receiverContext_(context),
          display_(display), restart_(history), delivery_(delivery) {}
    SubmitResult submitPayload(const uint8_t* bytes, size_t length);
    // Call once for each sample that the application gives up after a refusal.
    void skipSample();
    // The same for a sample that may still use a slot: PayloadQueue::holdSample(). False if it was only counted.
    bool holdSample(const uint8_t* bytes, size_t length);
    void setNextSampleAt(uint64_t atUs) { payload_.setNextSampleAt(atUs); }
    PayloadResult payloadResult() const { return payload_.result(); }
    bool safeToRefreshDisplay(uint64_t now) const;
    void setup();
    void loop();
    // Route Client submissions through a bounded queue. Attach an initialized
    // queue before setup and keep it alive while the runtime uses it.
    void attachQueue(PayloadQueue* queue) { queue_ = queue; }
    // Install an application record sink before setup on a Gateway.
    // The caller owns the sink and keeps it alive for the runtime.
    void attachRecordSink(RecordSink& sink) { recordSink_ = &sink; }
    uint8_t payloadCeiling() const { return loaded_.payloadCeiling; }
    const RadioSupervisor& radioSupervisor() const { return supervisor_; }
    NodeState nodeState() const;
private:
    friend struct FirmwareRuntimeTestAccess;  // Host tests only.

    // Reliability hooks (docs/en/OPERATIONS.md).
    HealthInputs healthInputs(uint64_t now) const;
    void startRadio();
    void superviseRadio(uint64_t now);
    bool retryFloor(uint64_t now, bool writeWindow);
    void reportHealth(uint64_t now, bool full);
    void command(ConsoleAction action);
    void printHelp();
    void showConfig(const DeviceConfig& config, const char* scope, const char* validity, uint16_t storedSchema = 0);
    void status();
    void queueSample(uint64_t now);
    void offerSample(uint64_t now);
    void loseSample();
    SubmitResult submitAt(const uint8_t* bytes, size_t length, uint64_t sampledAt);
    void beginDelivery();
    void reportSkippedSectors();
    void deliveryMode(bool enabled);
    bool safeToWriteDelivery() const;
    size_t syntheticBytes() const;
    bool syntheticWorkload() const { return loaded_.role == DeviceRole::CLIENT && loaded_.workload == Workload::SYNTHETIC; }
    void serviceDisplay(uint64_t now);
    static SinkResult receivePayload(void* context, const PayloadDelivery& packet);
    static SinkResult acceptRecord(void* context, const PayloadDelivery& packet);
    bool logPayload(const PayloadDelivery& packet);

    void showRfProfile(const DeviceConfig& config);
    void showAirtime();
    DeviceConfig loaded_{};
    const char* loadError_ = "not_loaded";
    ConfigStorage& storage_;
    secure::Entropy entropy_;
    SecureLink security_;
    NvsConfigStore store_;
    ProvisioningConsole console_;
    RadioDriver radio_;
    SerialLogger log_;
    PayloadPort payload_;
    PayloadPort::Receiver receiver_;
    void* receiverContext_;
    RecordSink* recordSink_ = nullptr;
    runtime_optional::optional<MulticlientLink> link_;
    uint64_t nextReport_ = 0;
    uint32_t recordStream_ = 0;
    RecordNumbers records_;  // Header-only payloads use the direct port.
    uint16_t sampleSequence_ = 1;
    // One sample of the built-in sampler that waits until it can be stored. sampledAt_ is when it was made.
    char sample_[kSyntheticSampleBytes]{};
    bool sampleWaits_ = false;
    uint8_t storeFailures_ = 0;  // Failed writes of samples in a row, up to kMaxSkippedSectors.
    uint64_t sampledAt_ = 0, sampleRetryAt_ = 0;
    uint64_t floorRetryAt_ = 0;  // Next try to save a session floor whose write failed, 0 if it is saved.
    uint32_t samplesLost_ = 0;
    uint32_t skippedSectors_ = 0;  // As last logged.
    uint8_t helpLine_ = 0;  // Next line of the help list, 0 when it is complete.
    bool rebootPending_ = false;
    bool rebootStopped_ = false;
    uint32_t rebootAt_ = 0;
    OledStatusDisplay* display_;
    bool displayReadyLogged_ = false;
    bool displayErrorLogged_ = false;
    uint32_t worstDisplayStepUs_ = 0;
    uint64_t clientDisplayUntil_ = 0;
    RestartGuard restart_;
    RadioSupervisor supervisor_;
    PayloadQueue* queue_ = nullptr;
    FlashRecordStore* delivery_;
    runtime_optional::optional<PayloadQueue> managedQueue_;
    bool durableQueue_ = false;
    runtime_optional::optional<RecordSink> defaultSink_;
    runtime_optional::optional<bool> nextDeliveryMode_;
    bool radioDeferred_ = false;  // RESTART_HOLD: the radio starts when the hold ends.
};
}  // namespace adaptive_lora
