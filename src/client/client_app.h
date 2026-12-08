// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "common/diagnostics/serial_logger.h"
#include "common/diagnostics/display_snapshot.h"
#include "common/protocol/sequence_tracker.h"

namespace adaptive_lora {
class ClientApp {
public:
    ClientApp(const DeviceConfig& config, RadioTransport& radio, SerialLogger& log, BootIdGenerator generate);
    void begin(uint32_t now);
    void update(uint32_t now, const RadioEvent& event, bool allowNew = true);
    ClientTelemetry telemetry() const {
        return {lastAck_, attempts_, successes_, timeouts_, txFailures_, sessionFailed_};
    }
    bool awaitingAck() const { return state_ == State::WAIT_ACK; }
private:
    bool renewSession(uint32_t now);
    bool sessionFailed_ = false;
    uint32_t sessionRetryAt_ = 0;
    enum class State { IDLE, TRANSMITTING, WAIT_ACK };
    void finish(const char* result, const RadioEvent* event = nullptr, bool txFailure = false);
    DeviceConfig config_;
    RadioTransport& radio_;
    SerialLogger& log_;
    BootIdGenerator generate_;
    SequenceCounter sequence_;
    Frame outstanding_{};
    State state_ = State::IDLE;
    uint64_t nextHelloUs_ = 0;
    uint32_t ackWindowOpenedAt_ = 0;
    uint32_t recoverAt_ = 0;
    bool rxRetryPending_ = false;
    uint32_t attempts_ = 0;
    uint32_t successes_ = 0;
    uint32_t timeouts_ = 0;
    uint32_t txFailures_ = 0;
    uint64_t sentAtUs_ = 0;
    LastReception lastAck_;
};
}
