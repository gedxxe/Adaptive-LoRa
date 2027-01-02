// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include "payload_port.h"
#include <bitset>
#include <cmath>
#include "common/diagnostics/serial_logger.h"
#include "common/diagnostics/display_snapshot.h"
#include "secure_link.h"
#include "common/protocol/span_schedule.h"

namespace adaptive_lora {
#ifndef ADAPTIVE_LORA_ROTATION
#define ADAPTIVE_LORA_ROTATION 0
#endif
static_assert(ADAPTIVE_LORA_ROTATION == 0 || ADAPTIVE_LORA_ROTATION == 1);
#ifndef ADAPTIVE_LORA_STATIC_TDMA
#define ADAPTIVE_LORA_STATIC_TDMA 0
#endif
static_assert(ADAPTIVE_LORA_STATIC_TDMA == 0 || ADAPTIVE_LORA_STATIC_TDMA == 1);
static_assert(!(ADAPTIVE_LORA_STATIC_TDMA && ADAPTIVE_LORA_ROTATION));
#if ADAPTIVE_LORA_STATIC_TDMA || defined(ADAPTIVE_LORA_NATIVE_TEST)
#define ALORA_HAS_STATIC_TDMA 1
#else
#define ALORA_HAS_STATIC_TDMA 0
#endif
enum class ScheduleMode : uint8_t { ADAPTIVE, ROTATION, STATIC_TDMA };
constexpr auto kScheduleMode = ADAPTIVE_LORA_STATIC_TDMA ? ScheduleMode::STATIC_TDMA :
    ADAPTIVE_LORA_ROTATION ? ScheduleMode::ROTATION : ScheduleMode::ADAPTIVE;
constexpr const char* scheduleModeName(ScheduleMode mode) {
    if constexpr (ALORA_HAS_STATIC_TDMA)
        if (mode == ScheduleMode::STATIC_TDMA) return "static_tdma";
    return mode == ScheduleMode::ADAPTIVE ? "adaptive" : "rotation";
}

#if ALORA_HAS_STATIC_TDMA
namespace static_tdma { struct FrameSlots; }
#endif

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
    // Beacons come on the frame grid, so such a time ends where one can be on air. It must have come to its end before the
    // Client restarts its radio: launch windows, clock error and the longest Beacon (ERR-270).
    static constexpr uint64_t lastBeaconUs(uint64_t limitUs, unsigned periods) {
        return multiclient::beaconToleranceUs(limitUs) + uint64_t(periods) * multiclient::kBeaconLaunchUs +
            multiclient::airAtSf(kRadioPacketLimit, multiclient::kControlSf);
    }
    // Gateway: hears no Client although a receiver that works would. Either a sample that was announced after the last
    // DATA stayed away from every Client, or no DATA came for the longest report interval and 600 s more.
    bool unheard(uint64_t now) const;
    static constexpr uint64_t kUnheardUs = uint64_t(kMaxHelloIntervalMs) * 1000 + 600000000;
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
        uint32_t refusedStream = 0;  // The last refused record, with refusedRecord_. Stream 0 means none.
    };
    static_assert(sizeof(Peer) == 28, "Gateway state per Client");
    static constexpr unsigned kFeedbackEntries = beacon_frame::v10::kMaxSlots + beacon_frame::v10::kMaxOpen;
    struct Feedback {
        uint32_t frame = 0;
        beacon_frame::v10::SlotMap accepted;
        uint8_t count = 0, openCount = 0;
        beacon_frame::v10::OpenAck open[beacon_frame::v10::kMaxOpen]{};
        uint8_t positions[kFeedbackEntries]{};
        std::bitset<kFeedbackEntries> echo;
        uint8_t tags[kFeedbackEntries][beacon_frame::kTagEchoBytes]{};
    };

    void gateway(uint64_t now, const RadioEvent& event);
    void startSession(uint64_t now);
    void prepareBeacon(uint64_t now);
    void beaconUnprepared();
    void selectRoster(BeaconIdentity identity);
    void snapshotFeedback(uint8_t maxEchoes, uint8_t* order, uint8_t& count) const;
    void beginData(uint64_t at);
    void beginFrame(uint8_t offset);
#if ALORA_HAS_STATIC_TDMA
    void beginStaticFrame(uint64_t frame, uint64_t now);
    bool staticSendAllowed(uint64_t now, const static_tdma::FrameSlots& planned) const;
    void finishStaticAttempt(uint32_t token);
#endif
    bool staticTdma() const { return ALORA_HAS_STATIC_TDMA && mode_ == ScheduleMode::STATIC_TDMA; }
    void beginOpen();
    void waitForBeacon(uint64_t now);
    void gatewaySlot(uint64_t now, const RadioEvent& event);
    void lowerBoot(const DataIdentity& data, uint32_t last);
    void receiveData(const RadioEvent& event, uint64_t now);
    void reviewReachability();
    uint8_t slotSf() const;
    uint32_t slotGuard() const;
    bool rescueSlot() const;
    bool hasRescue(uint32_t frame) const { return mode_ == ScheduleMode::ADAPTIVE && beacon_frame::v10::rescueFrame(frame, beacon_.rescue); }
    uint8_t openCount() const { return uint8_t(frameSlots_.open - (hasRescue(dataFrame_) && frameSlots_.open)); }
    beacon_frame::v10::Rest restFrames() const;
    const beacon_frame::v10::TableSlot& tableSlot() const;
    bool hasOwnTableSlot(uint8_t offset) const { return lastOwnFrame_ >= int(offset); }

    uint64_t beaconPaceUs() const;
    void client(uint64_t now, const RadioEvent& event);
    void receiveBeacon(const RadioEvent& event, uint64_t now);
    void launchData(uint64_t now);
    void loseAnchor();
    void acceptFeedback(BeaconIdentity beacon, const beacon_frame::v10::Beacon& feedback);
    void finishAttempts();
    void planClientFrame(uint32_t frame, uint64_t now);
    void planOpen(uint32_t frame, uint8_t offset, uint64_t now);
    uint64_t frameStart(uint32_t frame) const;
    int64_t driftUs(uint64_t frames) const { return driftFrames_ ? int64_t(frames) * drift_ / int64_t(driftFrames_) : 0; }
    uint64_t rescueUntilUs() const { return beacon_frame::v10::rescueUntilUs(uint64_t(driftFrames_) * beacon_frame::v10::kFrameUs); }
    void measureDrift(BeaconIdentity next, uint64_t start, bool continuous);
    bool fitsGatewayAir(uint32_t air) const;
    int16_t tx(uint64_t now, uint64_t start, const Frame& frame, const char* name, const uint8_t* bytes, size_t length);
    bool prepareSf(uint8_t sf, uint64_t now);
    bool followOldGrid(uint64_t now, const RadioEvent& event);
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
    const regulatory::AccessRules clientRules_;
    const uint64_t initialBeaconGapUs_;
    const beacon_frame::v10::Rest rest_;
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

    beacon_frame::v10::Beacon beacon_, incoming_;
    beacon_frame::v10::FrameSlots frameSlots_;
    uint8_t slot_ = 0, spanSlots_ = 0, frameOffset_ = 0, openIndex_ = 0;
    uint32_t dataFrame_ = 0;
    uint64_t slotStart_ = 0;
    bool openPart_ = false;
    bool pause_ = false;  // The Gateway has no table and listens only in the rescue slot.
    beacon_frame::v10::RescueRule sentRescue_;  // Of the last Beacon that the Gateway sent.
    uint8_t openAuthenticated_ = 0, openAccepted_ = 0, openAcknowledged_ = 0;
    uint64_t frameReceived_[2]{};
    bool spareEntries_[beacon_frame::v10::kMaxEntries]{};
    uint32_t sent_[multiclient::kPopulationLimit]{};
    uint32_t rescued_[multiclient::kPopulationLimit]{};  // Frame of the last DATA in a rescue slot in this session, or 0.
    // Gateway calendar and final ACK snapshot.
    uint64_t nextBeacon_ = 0;
    uint64_t nextFrame_ = 1;
    uint64_t beaconLaunch_ = 0;
    size_t sealedLength_ = 0;
    uint8_t sealedBeacon_[kRadioPacketLimit]{};
    uint32_t heardFrame_ = 0;     // Frame of the last DATA of any Client.
    bool missedAnnounced_ = false;
    bool prepared_ = false;
    bool oldGrid_ = false;  // Before the first Beacon of a session: listens for Clients of an older one.
    bool damagedGrid_ = false;  // A damaged packet of theirs has moved the first Beacon.
    bool rxReady_ = false;
    bool answered_ = false;
    uint16_t turn_ = 0;
    static constexpr uint32_t kSelectionBudgetUs = beacon_frame::kTailUs + beacon_frame::kPrepareUs - secure::signingBudgetUs - multiclient::kRetuneLeadUs;
    static constexpr uint8_t kPlainTables = 32;
    uint8_t plainTables_ = 0;  // So many next tables have no list.
    uint8_t rotationTables_ = 0;  // So many next tables are those of Rotation Mode.
    bool rotated_ = false;     // The prepared table is one of these.
    bool unprepared_ = false;  // The last preparation came too late.
    uint16_t cursor_ = 0;
    span_schedule::Cursor turns_{}, nextTurns_{};  // Where the turns of the next list begin, now and after the prepared Beacon.
    bool spare_ = false;
    Feedback feedback_;
    demand_schedule::Client demand_[multiclient::kPopulationLimit]{};
    Peer peers_[multiclient::kPopulationLimit]{};
    // Apart from Peer, which would grow by 4 bytes of padding for them.
    uint16_t refusedRecord_[multiclient::kPopulationLimit]{};
    std::bitset<multiclient::kPopulationLimit> backlog_;
    span_schedule::DeadSpan deadSpan_;

    // Client state. A transport boot and confirmation survive only while
    // this anchor is continuous. The pause survives anchor changes.
    bool anchored_ = false;
    bool confirmed_ = false;
    bool clientContinuous_ = false;
    bool refusedBeacon_ = false;  // A signed Beacon of this session did not fit the time reference.
    bool driftDoubt_ = false;  // A Beacon did not fit the measured clock, and there is no new measurement yet.
    bool rotateBoot_ = false;
    uint64_t anchorStart_ = 0;
    uint64_t anchorAt_ = 0;
    uint64_t lastBeaconStart_ = 0;
    uint64_t beaconGapUs_ = 0;
    // The clock of the Client against the Beacons of one session: drift_ microseconds in driftFrames_ frames, 0 frames before
    // it is known. A later comparison replaces it if it is as long, or at least kDriftBaseUs long. A Beacon that does not fit
    // it ends it.
    struct DriftReference {
        uint32_t frame = 0;
        uint64_t start = 0;
    } driftOld_, driftNew_;
    int32_t drift_ = 0;
    uint32_t driftFrames_ = 0;
    // Backoff before the session is confirmed, for table slots and for open slots. Collisions in the open
    // slots must not cost the Client its own table slot.
    struct Backoff {
        uint64_t until = 0;
        uint8_t probes = 0;
    } backoff_[2];
    SpanAttempts attempts_;
    uint32_t clientPlannedFrame_ = 0, clientSentFrame_ = 0;
    uint32_t openToken_ = 0;
    uint64_t openEligibleFrame_ = 0;
    uint64_t clientOpenAt_ = 0;
    uint8_t openTries_ = 0;
#if ALORA_HAS_STATIC_TDMA
    uint32_t staticHeldToken_ = 0;
    uint8_t staticHeldAttempts_ = 0;
#endif
    bool staleSlot_ = false;
    int lastOwnFrame_ = -1;  // Of the present span.
};
}
