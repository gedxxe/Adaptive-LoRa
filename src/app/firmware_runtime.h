// SPDX-License-Identifier: GPL-3.0-only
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

namespace adaptive_lora {
#if __has_include(<optional>)
namespace runtime_optional = std;
#else
// Legacy native libstdc++ has the same used operations in experimental/optional.
namespace runtime_optional = std::experimental;
#endif
// Loads the role and credentials, starts the radio and runs the wire-v7
// Gateway or Client. Without a valid role and credentials it stays in
// provisioning with application TX disabled.
class FirmwareRuntime {
public:
    // The role record selects the role, RF settings, payload ceiling and
    // workload. Without a receiver, accepted payloads are only logged.
    FirmwareRuntime(ConfigStorage& storage, RadioHardware& hardware,
                    PayloadPort::Receiver receiver = nullptr, void* context = nullptr,
                    OledStatusDisplay* display = nullptr, secure::Entropy entropy = nullptr)
        : storage_(storage), entropy_(entropy), store_(storage), radio_(hardware),
          payload_(receiver ? receiver : receivePayload, receiver ? context : this),
          display_(display) {}
    SubmitResult submitPayload(const uint8_t* bytes, size_t length);
    PayloadResult payloadResult() const { return payload_.result(); }
    bool safeToRefreshDisplay(uint64_t now) const;
    void setup();
    void loop();
private:
    void command(ConsoleAction action);
    void showConfig(const DeviceConfig& config, const char* scope, const char* validity, uint16_t storedSchema = 0);
    void status();
    void queueSample(uint64_t now);
    bool syntheticWorkload() const { return loaded_.role == DeviceRole::CLIENT && loaded_.workload == Workload::SYNTHETIC; }
    void serviceDisplay(uint64_t now);
    static bool receivePayload(void* context, const PayloadDelivery& packet);

    void showRfProfile(const DeviceConfig& config);
    void showAirtime();
    DeviceConfig loaded_{};
    multiclient::Feasibility feasibility_{};
    const char* loadError_ = "not_loaded";
    ConfigStorage& storage_;
    secure::Entropy entropy_;
    SecureLink security_;
    NvsConfigStore store_;
    ProvisioningConsole console_;
    RadioDriver radio_;
    SerialLogger log_;
    PayloadPort payload_;
    runtime_optional::optional<MulticlientLink> link_;
    uint64_t nextReport_ = 0;
    uint16_t sampleSequence_ = 1;
    bool rebootPending_ = false;
    bool rebootStopped_ = false;
    uint32_t rebootAt_ = 0;
    OledStatusDisplay* display_;
    bool displayReadyLogged_ = false;
    bool displayErrorLogged_ = false;
    uint32_t worstDisplayStepUs_ = 0;
    uint64_t clientDisplayUntil_ = 0;
};
}  // namespace adaptive_lora
