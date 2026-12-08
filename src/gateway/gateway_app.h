// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "common/diagnostics/serial_logger.h"
#include "common/diagnostics/display_snapshot.h"
#include "common/protocol/sequence_tracker.h"

namespace adaptive_lora {
class GatewayApp {
public:
    GatewayApp(const DeviceConfig& config, RadioTransport& radio, SerialLogger& log, BootIdGenerator generate);
    void begin(uint32_t now);
    void update(uint32_t now, const RadioEvent& event, bool allowNew = true);
    GatewayTelemetry telemetry() const { return telemetry_; }
private:
    bool renewSession(uint32_t now);
    bool sessionFailed_ = false;
    uint32_t sessionRetryAt_ = 0;
    void listen(uint32_t now);
    DeviceConfig config_;
    RadioTransport& radio_;
    SerialLogger& log_;
    BootIdGenerator generate_;
    SequenceCounter sequence_;
    SequenceTracker tracker_;
    Frame ack_{};
    uint32_t recoverAt_ = 0;
    bool rxRetryPending_ = false;
    GatewayTelemetry telemetry_;
    bool ackInFlight_ = false;
};
}
