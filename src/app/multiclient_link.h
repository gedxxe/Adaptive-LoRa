// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "payload_port.h"
#include <cmath>
#include "common/diagnostics/serial_logger.h"
#include "common/diagnostics/display_snapshot.h"
#include "secure_link.h"
#include "common/protocol/demand_schedule.h"

namespace adaptive_lora {
#ifndef ADAPTIVE_LORA_ROTATION
#define ADAPTIVE_LORA_ROTATION 0
#endif
static_assert(ADAPTIVE_LORA_ROTATION == 0 || ADAPTIVE_LORA_ROTATION == 1);
enum class ScheduleMode : uint8_t { ADAPTIVE, ROTATION };
constexpr auto kScheduleMode = ADAPTIVE_LORA_ROTATION ? ScheduleMode::ROTATION : ScheduleMode::ADAPTIVE;
constexpr const char* scheduleModeName(ScheduleMode mode) {
    return mode == ScheduleMode::ADAPTIVE ? "adaptive" : "rotation";
}

class MulticlientLink {
public:
    MulticlientLink(const DeviceConfig& config, RadioTransport& radio, SerialLogger& log,
                    PayloadPort& payload, uint16_t registered, uint8_t payloadCeiling,
                    SecureLink& security, bool adaptDataSf = true, ScheduleMode mode = kScheduleMode);
    void update(uint64_t now, const RadioEvent& event, bool allowTx = true);
    MulticlientTelemetry telemetry() const;
    bool safeToRefreshDisplay(uint64_t now, uint32_t stepBudgetUs) const;
    bool idleForDelivery(uint64_t now) const;
    // One sector erase (400 ms at most by data sheet) and one record. NOT MEASURED.
    static constexpr uint32_t kDeliveryWriteBudgetUs = 500000;
    bool searchingForBeacon(uint64_t now) const;
    bool beaconsMissing(uint64_t now, unsigned periods, uint64_t minimumUs) const;
    void radioRestarted();
    static constexpr uint8_t kUnreachableTurns = 8;

private:
    friend struct MulticlientLinkTestAccess;
    enum class Phase : uint8_t { WAIT, BEACON_TX, DATA, CLIENT_SLOT };
    struct Peer {
        demand_schedule::Link link;
        uint32_t boot = 0;
        uint32_t stream = 0;
        uint32_t lastEcho = 0;
        uint32_t refusedStream = 0;  // The last refused record. Stream 0 means none.
        uint16_t refusedRecord = 0;
    };
    struct Feedback {
        uint32_t frame = 0;
        uint32_t accepted = 0;
        uint32_t needsEcho = 0;
        uint8_t count = 0;
        uint8_t positions[beacon_frame::kMaxSlots]{};
        uint8_t tags[beacon_frame::kMaxSlots][beacon_frame::kTagEchoBytes]{};
    };

    void gateway(uint64_t now, const RadioEvent& event);
    void startSession(uint64_t now);
    void prepareBeacon(uint64_t now);
    void selectRoster(BeaconIdentity identity);
    void snapshotFeedback(BeaconIdentity identity);
    void beginData(uint64_t at);
    void gatewaySlot(uint64_t now, const RadioEvent& event);
    void receiveData(const RadioEvent& event, uint64_t now);
    void logSlot(const char* outcome);
    void reviewReachability();

    uint64_t beaconPaceUs() const;
    void client(uint64_t now, const RadioEvent& event);
    void receiveBeacon(const RadioEvent& event, uint64_t now);
    void launchData(uint64_t now);
    void loseAnchor();
    void acceptFeedback(BeaconIdentity beacon, const beacon_frame::Beacon& feedback, const uint8_t* epoch);
    bool fitsGatewayAir(uint32_t air) const;
    bool tx(uint64_t now, uint64_t start, const Frame& frame, const char* name, const uint8_t* bytes, size_t length);
    bool prepareSf(uint8_t sf, uint64_t now);
    void armRx(uint64_t now);
    void observePeer(uint64_t at, uint16_t peer, const RadioEvent& event);
    Frame logFrame(MessageType type, BeaconIdentity identity, uint16_t source, uint32_t boot, uint8_t slot = 0) const;

    const DeviceConfig config_;
    RadioTransport& radio_;
    SerialLogger& log_;
    PayloadPort& payload_;
    SecureLink& security_;
    const uint16_t population_;
    const uint8_t ceiling_;
    const bool adaptDataSf_;
    const ScheduleMode mode_;
    const regulatory::AccessRules gatewayRules_;
    const uint64_t initialBeaconGapUs_;
    bool valid_ = false;
    bool started_ = false;
    uint64_t startedAt_ = 0;
    Phase phase_ = Phase::WAIT;
    uint32_t boot_ = 0;
    uint64_t nextBootTry_ = 0;
    BeaconIdentity identity_;
    uint8_t radioSf_ = multiclient::kBaseSf;
    uint64_t nextRx_ = 0;
    uint64_t nextRetune_ = 0;
    uint64_t retuneStarted_ = 0;
    bool retunePending_ = false;
    uint64_t quietStart_ = 0;
    uint64_t quietEnd_ = 0;
    MulticlientTelemetry telemetry_;

    beacon_frame::Beacon beacon_;
    uint8_t slot_ = 0;
    uint64_t slotStart_ = 0;
    // Gateway calendar and final ACK snapshot.
    uint64_t nextBeacon_ = 0;
    uint64_t nextFrame_ = 1;
    uint64_t beaconLaunch_ = 0;
    size_t sealedLength_ = 0;
    uint8_t sealedBeacon_[kRadioPacketLimit]{};
    bool prepared_ = false;
    bool rxReady_ = false;
    bool answered_ = false;
    uint16_t turn_ = 0;
    uint16_t cursor_ = 0;
    uint16_t sweep_ = 0;
    // Inputs of the schedule from the present slot, for its log line.
    struct {
        float snr = NAN;
        uint32_t stream = 0;
        uint16_t record = 0;
        uint8_t next = 0;
        bool confirmed = false;
        bool fresh = false;
    } slotLog_;
    bool spare_ = true;  // Every Client with a likely sample got a slot in this frame.
    Feedback feedback_;
    demand_schedule::Client demand_[multiclient::kPopulationLimit]{};
    Peer peers_[multiclient::kPopulationLimit]{};
    demand_schedule::Pacer dutyPace_;
    demand_schedule::Pacer dwellPace_;

    // Client state. A transport boot and confirmation survive only while
    // this anchor is continuous. The pause survives anchor changes.
    bool anchored_ = false;
    bool confirmed_ = false;
    bool rotateBoot_ = false;
    uint64_t anchorStart_ = 0;
    uint64_t anchorAt_ = 0;
    uint64_t lastBeaconStart_ = 0;
    uint64_t beaconGapUs_ = 0;
    uint64_t holdUntil_ = 0;
    uint8_t probes_ = 0;
    DataAttempt attempt_;
};
}
