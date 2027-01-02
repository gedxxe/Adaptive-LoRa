// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "multiclient_link.h"
#include "payload_queue.h"
#if ALORA_HAS_STATIC_TDMA
#include "static_tdma.h"
#endif
#include "common/radio/radio_hardware.h"
#include "common/radio/airtime_accountant.h"
#include "common/protocol/span_schedule.h"
#include <algorithm>
#include <cmath>
#include <cinttypes>
#include <cstdio>
#include <esp_timer.h>

namespace adaptive_lora {
using namespace multiclient;
namespace bf = beacon_frame;
namespace ds = demand_schedule;
namespace v10 = beacon_frame::v10;
namespace ss = span_schedule;
namespace {
constexpr uint32_t kRetuneRetryUs = 5000;
constexpr uint64_t kBootRetryUs = 1000000;
constexpr auto kLongestBeaconAirUs = airAtSf(kRadioPacketLimit, kControlSf);

regulatory::AccessRules rulesFor(const DeviceConfig& config, bool gateway, ScheduleMode mode) {
    const auto* profile = regulatory::find(config.site.profile);
    const auto rules = profile ? regulatory::accessRules(*profile, gateway) : regulatory::AccessRules{};
#if ALORA_HAS_STATIC_TDMA
    if (mode == ScheduleMode::STATIC_TDMA) return static_tdma::rules(rules, gateway);
#else
    (void)mode;
#endif
    return rules;
}

uint32_t spacing(const regulatory::AccessRules& rules, uint32_t air, uint32_t burst) {
    const auto forRule = [&](regulatory::AccessRule rule) {
        if (!rule.active()) return uint64_t{1};
        const auto window = AirtimeAccountant::refillWindow(rule, burst);
        return ds::Pacer::spacingFrames(air, window ? window : rule.windowUs, rule.limitUs,
                                       window ? burst : kTxTimeoutUs, v10::kFrameUs);
    };
    return uint32_t(std::min<uint64_t>(UINT32_MAX, std::max(forRule(rules.duty), forRule(rules.dwell))));
}

// The longest DATA is that of a rescue slot, also when the table slots have a fixed SF (ERR-255).
constexpr uint32_t clientBurst(uint8_t ceiling) {
    return bf::dataAir(ceiling, phy::maxDataSf) + kTxTimeoutUs;
}

uint64_t initialBeaconGap(const regulatory::AccessRules& rules) {
    return uint64_t(v10::kFrameUs) * std::max<uint32_t>(v10::kMinFrames,
        spacing(rules, kLongestBeaconAirUs, kLongestBeaconAirUs + kTxTimeoutUs));
}

bool completedReceive(const RadioEvent& event) {
    return event.type == RadioEventType::RX_DONE || event.type == RadioEventType::CRC_ERROR ||
        (event.type == RadioEventType::ERROR && event.code == radio_status::packetTooLong &&
         (event.length < kHeaderSize || event.length > sizeof(event.bytes)));
}

uint64_t clockAtLeast(uint64_t now) {
    return std::max(now, static_cast<uint64_t>(esp_timer_get_time()));
}

void measure(uint32_t& longest, uint64_t started) {
    const auto elapsed = clockAtLeast(started) - started;
    longest = std::max(longest, static_cast<uint32_t>(std::min<uint64_t>(elapsed, UINT32_MAX)));
}


}

MulticlientLink::MulticlientLink(const DeviceConfig& config, RadioTransport& radio, SerialLogger& log,
                               PayloadPort& payload, uint16_t registered, uint8_t payloadCeiling,
                               SecureLink& security, bool adaptDataSf, ScheduleMode mode)
    : config_(config), radio_(radio), log_(log), payload_(payload), security_(security), population_(registered),
      ceiling_(payloadCeiling), adaptDataSf_(adaptDataSf), mode_(mode), gatewayRules_(rulesFor(config, true, mode)), clientRules_(rulesFor(config, false, mode)),
      initialBeaconGapUs_(initialBeaconGap(gatewayRules_)), rest_(restFrames()) {
    valid_ = !validateConfig(config) && registered && registered == security.population() &&
        registered <= kPopulationLimit && ceiling_ && ceiling_ <= kMaxData;
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma()) valid_ = valid_ && !static_tdma::configError(config, registered, ceiling_);
#endif
    if (config.role == DeviceRole::CLIENT) boot_ = security_.clientBoot();
}

v10::Rest MulticlientLink::restFrames() const {
    v10::Rest rest;
    for (uint8_t sf = kBaseSf; sf <= phy::maxDataSf; ++sf)
        rest.frames[sf - kBaseSf] = spacing(clientRules_, bf::dataAir(ceiling_, sf), clientBurst(ceiling_));
    return rest;
}

MulticlientTelemetry MulticlientLink::telemetry() const {
    auto snapshot = telemetry_;
    snapshot.frame = dataFrame_ > identity_.frame ? dataFrame_ : identity_.frame;
    snapshot.session = identity_.session;
    snapshot.periodUs = v10::kFrameUs;
    return snapshot;
}

uint64_t MulticlientLink::beaconPaceUs() const {
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma()) return uint64_t(static_tdma::kSyncStride) * v10::kFrameUs;
#endif
    // A lost Beacon looks like a slower Gateway. The profile limits the learned spacing.
    // The next Beacon never comes before the end of the span that the last one announced.
    return std::max<uint64_t>(uint64_t(std::max(v10::kMinFrames, beacon_.frames)) * v10::kFrameUs, beaconGapUs_ ? std::min(beaconGapUs_, initialBeaconGapUs_) : initialBeaconGapUs_);
}

bool MulticlientLink::beaconsMissing(uint64_t now, unsigned periods, uint64_t minimumUs) const {
    if (!started_) return false;  // The radio has not listened yet.
    const auto since = identity_.session ? anchorAt_ : startedAt_;
    const auto limit = std::max(minimumUs, periods * beaconPaceUs());
    return now >= since && now - since > limit + lastBeaconUs(limit, periods);
}

bool MulticlientLink::searchingForBeacon(uint64_t now) const {
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma()) return config_.role == DeviceRole::CLIENT && !anchored_;
#endif
    // The Gateway sends the Beacons and never anchors, so it never searches (ERR-316).
    return config_.role == DeviceRole::CLIENT && (!anchored_ || beaconsMissing(now, 2, 0));
}

bool MulticlientLink::idleForDelivery(uint64_t now) const {
    return safeToRefreshDisplay(now, kDeliveryWriteBudgetUs);
}

bool MulticlientLink::safeToRefreshDisplay(uint64_t now, uint32_t budget) const {
    if (!valid_ || radio_.transmitting()) return false;
    const auto ready = now + budget + kRetuneLeadUs;
    if (config_.role == DeviceRole::GATEWAY) {
        if (phase_ == Phase::DATA) return ready <= slotStart_;
        return phase_ == Phase::WAIT && now >= quietStart_ && ready <= quietEnd_;
    }
    if (!anchored_) return phase_ == Phase::WAIT;
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma()) {
        const auto cadence = beaconPaceUs();
        const auto elapsed = now - lastBeaconStart_;
        const auto into = elapsed % cadence;
        return into >= static_tdma::kSyncAirUs + kBeaconToleranceUs &&
            into + budget + kBeaconToleranceUs < cadence &&
            elapsed % v10::kFrameUs + budget + kRetuneLeadUs < v10::kFrameUs &&
            (phase_ != Phase::CLIENT_SLOT || ready <= slotStart_);
    }
#endif
    if (now < lastBeaconStart_) return false;
    const auto elapsed = now - lastBeaconStart_;
    const auto frame = elapsed / v10::kFrameUs;
    const auto intoFrame = elapsed % v10::kFrameUs;
    const auto tolerance = beaconToleranceUs(frame * v10::kFrameUs);
    if (frame >= beacon_.frames && intoFrame < tolerance + kLongestBeaconAirUs) return false;
    if (intoFrame + budget + beaconToleranceUs((frame + 1) * v10::kFrameUs) > v10::kFrameUs) return false;
    if (clientOpenAt_ && ready + secure::cryptoTxBudgetUs > clientOpenAt_) return false;
    return phase_ != Phase::CLIENT_SLOT || ready <= slotStart_;
}

void MulticlientLink::radioRestarted() {
    radioSf_ = kBaseSf;
    retunePending_ = false;
    nextRetune_ = nextRx_ = 0;
    rxReady_ = false;
    if (config_.role == DeviceRole::CLIENT) {
        // The clock ran on, so the time reference stays valid, and with it the plan of this frame: a Client that hears few Beacons
        // restarts its radio often. Both go only if Beacons came that did not fit the reference.
        if (refusedBeacon_) loseAnchor();
    }
    // At the Gateway the clock ran on too. Session, calendar and what it knows of its Clients stay valid. A Beacon that was
    // on air counts as not sent, and slots that passed meanwhile say nothing about a Client (gateway(), gatewaySlot()).
}

bool MulticlientLink::unheard(uint64_t now) const {
    if (config_.role != DeviceRole::GATEWAY || !started_ || telemetry_.unreachableClients < population_) return false;
    const auto since = telemetry_.peer.seen ? telemetry_.peer.atUs : startedAt_;
    return missedAnnounced_ || (now > since && now - since >= kUnheardUs);
}

void MulticlientLink::observePeer(uint64_t at, uint16_t peer, const RadioEvent& event) {
    telemetry_.peer = {true, event.metrics, peer, at, event.rssi, event.snr};
    telemetry_.peerPeriodUs = uint32_t(beaconPaceUs());  // A Client sends DATA only after a Beacon.
}

Frame MulticlientLink::logFrame(MessageType type, BeaconIdentity identity, uint16_t source, uint32_t boot,
                                uint8_t slot) const {
    Frame frame;
    frame.type = type;
    frame.networkId = config_.networkId;
    frame.sourceId = source;
    frame.destinationId = type == MessageType::BEACON ? kGroup : config_.gatewayId;
    frame.bootId = boot;
    frame.frameId = identity.frame;
    frame.sequence = slot;
    frame.scheduleVersion = v10::kScheduleVersion;
    return frame;
}

int16_t MulticlientLink::tx(uint64_t now, uint64_t start, const Frame& frame, const char* name,
                         const uint8_t* bytes, size_t length) {
    if (!radio_.healthy() || radio_.transmitting()) return radio_status::txTimeout;
    const auto code = radio_.transmit(bytes, length, now, start + kLaunchUs);
    const char* result = code ? "tx_error" : "started";
    if (code == radio_status::txLaunchExpired) {
        result = "radio_launch_late";
        ++telemetry_.cryptoLate;
    } else if (code == radio_status::txAirtimeRefused) {
        result = "airtime_refused";
        telemetry_.airtimeWaiting = true;
        ++telemetry_.airtimeDeferrals;
    } else if (code) ++telemetry_.radioErrors;
    else telemetry_.airtimeWaiting = false;
    if (name || code)
        log_.event(name ? name : "V11_BEACON_TX", result, &frame, nullptr, code, airAtSf(length, radioSf_), radioSf_);
    return code;
}

bool MulticlientLink::prepareSf(uint8_t sf, uint64_t now) {
    if (radioSf_ == sf) return true;
    if (radio_.transmitting() || now < nextRetune_) return false;
    const auto code = radio_.setSpreadingFactor(sf);
    const bool first = radioSf_;  // One line for a row of failures. The next try comes after 5 ms (ERR-268).
    radioSf_ = code ? 0 : sf;
    retunePending_ = !code;
    retuneStarted_ = now;
    if (!code) ++telemetry_.retunes;
    else {
        nextRetune_ = now + kRetuneRetryUs;
        ++telemetry_.radioErrors;
        if (first) log_.event("V11_RADIO", "retune_error", nullptr, nullptr, code);
    }
    return false;
}

void MulticlientLink::armRx(uint64_t now) {
    if (!radioSf_ || radio_.transmitting() || radio_.receiving() || now < nextRx_) return;
    const auto code = radio_.receive();
    if (retunePending_ && !code) {
        retunePending_ = false;
        measure(telemetry_.worstPhyReadyUs, retuneStarted_);
    }
    if (!code) {
        // The next loop can run after the slot has started.
        if (phase_ == Phase::DATA && radioSf_ == slotSf() && clockAtLeast(now) <= slotStart_) rxReady_ = true;
        return;
    }
    nextRx_ = now + kRadioRecoveryUs;
    rxReady_ = false;
    ++telemetry_.radioErrors;
    log_.event("V11_RADIO", "rx_start_error", nullptr, nullptr, code);
}

void MulticlientLink::update(uint64_t now, const RadioEvent& event, bool allowTx) {
    if (!valid_ || !allowTx) return;
    if (!started_) {
        started_ = true;
        startedAt_ = now;
    }
    if (event.type == RadioEventType::RX_DONE) ++telemetry_.rxPackets;
    else if (event.type != RadioEventType::NONE && event.type != RadioEventType::TX_DONE) {
        ++telemetry_.radioErrors;
        if (!completedReceive(event)) rxReady_ = false;
        log_.event("V11_RADIO", "event_error", nullptr, &event, event.code);
    }
    if (config_.role == DeviceRole::GATEWAY) gateway(now, event);
    else client(now, event);
    if (config_.role == DeviceRole::CLIENT || phase_ == Phase::DATA) armRx(clockAtLeast(now));
}

bool MulticlientLink::fitsGatewayAir(uint32_t air) const {
    return bf::airAllowed(gatewayRules_, air);
}

void MulticlientLink::startSession(uint64_t now) {
    if (now < nextBootTry_) return;
    nextBootTry_ = now + kBootRetryUs;
    const auto fresh = security_.newBoot(boot_);
    if (!fresh) {
        log_.event("V11_SESSION", "unavailable");
        return;
    }
    boot_ = fresh;
    identity_ = {boot_, 0};
    feedback_.frame = 0;
    telemetry_.ack = {};
    for (uint16_t p = 0; p < population_; ++p) {
        demand_[p] = {};
        peers_[p] = {};
        sent_[p] = rescued_[p] = 0;
    }
    backlog_.reset();
    deadSpan_.reset();
    turn_ = cursor_ = 0;
    heardFrame_ = 0;
    missedAnnounced_ = false;
    turns_ = {};
    nextFrame_ = 1;
    dataFrame_ = 0;
    oldGrid_ = mode_ == ScheduleMode::ADAPTIVE;
    damagedGrid_ = false;
    // The first session of a Gateway follows no older one.
    nextBeacon_ = clockAtLeast(now) + std::max<uint64_t>(oldGrid_ && boot_ > 1 ? v10::rescueHoldUs(ceiling_) : bf::kRestartHoldUs, initialBeaconGapUs_);
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma() && boot_ > 1) {
        // A Client of the previous session can still launch by its last Sync.
        nextBeacon_ = std::max(nextBeacon_, now + static_tdma::kHoldUs + static_tdma::kGuardUs +
            static_tdma::kSyncAirUs + bf::dataAir(ceiling_, phy::maxDataSf) + kBeaconLaunchUs);
    }
#endif
    prepared_ = false;
    sealedLength_ = 0;
    lastBeaconStart_ = 0;
    quietStart_ = now;
    quietEnd_ = nextBeacon_ - bf::kPrepareUs - kRetuneLeadUs;
    char line[80];
    std::snprintf(line, sizeof(line), "event=V11_SESSION,result=started,session=%" PRIu32, boot_);
    log_.text(line);
}

// Clients that hear no Beacon do not know of a new session. They use the rescue slot of the old one for up to 4 h, and at a bad
// phase of the new grid each of these packets lies on a Beacon or on table slots (ERR-276, ADR-124). So before its first Beacon
// the Gateway listens at SF10, and the first such packet moves that Beacon later by less than one frame, once. The new grid then
// begins half a rescue guard before the old one: the packets of all these Clients start in or after the reserved room and end
// before the next Beacon. Often two of them collide, and many Clients may never send alone. Their damaged packet ends at a known
// time too, only its length is unknown, or it broke off after the header. The first one moves the Beacon so that a packet of any
// length fits, and a good one still corrects this.
// True while it listens.
bool MulticlientLink::followOldGrid(uint64_t now, const RadioEvent& event) {
    if (!oldGrid_) return false;
    if (radioSf_ == v10::kRescueSf) {
        DataIdentity data;
        const auto slot = v10::reservedStartUs(v10::kRescueSlot, ceiling_), guard = v10::rescueGuardUs(ceiling_);
        uint32_t lead = 0;  // From the start of a new frame to the end of the packet.
        if (event.type == RadioEventType::RX_DONE && security_.inspectOldRescue(event.bytes, event.length, data) &&
            data.size && data.size <= ceiling_) {
            lead = slot + guard + bf::dataAir(data.size, data.sf);
            oldGrid_ = false;
        } else if (event.type == RadioEventType::CRC_ERROR && !damagedGrid_) {
            lead = slot + guard / 2 + bf::dataAir(ceiling_, v10::kRescueSf);
            damagedGrid_ = true;
        }
        if (lead) {
            // After a stalled loop the packet can have ended later than nextBeacon_ + lead.
            const auto late = uint32_t(((nextBeacon_ + lead) % v10::kFrameUs + v10::kFrameUs - event.completedAt(now) % v10::kFrameUs) % v10::kFrameUs);
            auto shift = late ? v10::kFrameUs - late : 0;
            // After the first Beacon a move costs each Client one more Beacon. A packet that stays between the table and the
            // next Beacon needs none.
            if (!oldGrid_ && nextFrame_ > 1 && (late <= guard / 2 || shift <= bf::kTailUs)) shift = 0;
            nextBeacon_ += shift;
            quietEnd_ += shift;
            // After the first Beacon the new grid is an earlier one with the next frame number. An unconfirmed Client follows it
            // and begins again there. It would refuse a Beacon that is late for its number.
            if (shift && nextFrame_ > 1) ++nextFrame_;
            char line[112];
            std::snprintf(line, sizeof(line), "event=V11_SESSION,result=old_grid,session=%" PRIu32 ",old_session=%" PRIu32 ",shift_ms=%" PRIu32,
                boot_, oldGrid_ ? 0 : data.beacon.session, shift / 1000);
            log_.text(line);
        }
    }
    // Leave time to prepare the Beacon. If airtime defers it, listen again in the next gap.
    return oldGrid_ && now < nextBeacon_ && nextBeacon_ - now > uint64_t(bf::kTailUs) + bf::kPrepareUs + kRetuneLeadUs;
}

void MulticlientLink::snapshotFeedback(uint8_t maxEchoes, uint8_t* order, uint8_t& count) const {
    bool seen[kPopulationLimit]{};
    count = 0;
    const auto collect = [&](unsigned first, unsigned end) {
        for (unsigned i = first; i < end; ++i) {
            if (!feedback_.echo[i]) continue;
            const auto p = feedback_.positions[i];
            if (seen[p]) continue;
            seen[p] = true;
            order[count++] = uint8_t(i);
        }
    };
    collect(0, beacon_.m);
    collect(v10::kMaxSlots, v10::kMaxSlots + beacon_.o);
    std::sort(order, order + count, [&](uint8_t a, uint8_t b) {
        const auto x = peers_[feedback_.positions[a]].lastEcho;
        const auto y = peers_[feedback_.positions[b]].lastEcho;
        return x == y ? a < b : x < y;
    });
    count = std::min(count, maxEchoes);
}

void MulticlientLink::selectRoster(BeaconIdentity next) {
    const auto lastRescue = beacon_.rescue;
    beacon_ = v10::Beacon();
    beacon_.ceiling = ceiling_;
    beacon_.rest = rest_;
    if (mode_ == ScheduleMode::ADAPTIVE) beacon_.rescue = ss::rescueRule(lastRescue, demand_, rescued_, population_, next.frame);
    if (feedback_.frame && next.frame - feedback_.frame <= UINT8_MAX) {
        beacon_.ackBack = uint8_t(next.frame - feedback_.frame);
        beacon_.m = feedback_.count;
        beacon_.o = feedback_.openCount;
        beacon_.bitmap = feedback_.accepted;
        std::copy_n(feedback_.open, beacon_.o, beacon_.open);
    }
    uint8_t echoOrder[kFeedbackEntries], echoes;
    snapshotFeedback(ss::echoLimit(demand_, population_, uint16_t(turn_ + 1)), echoOrder, echoes);
    const auto rate = [&](uint8_t p) {
        return adaptDataSf_ ? ds::linkSf(peers_[p].link, demand_[p]) : kBaseSf;
    };
    const auto rest = [&](uint8_t sf) { return rest_.frames[sf - kBaseSf]; };
    const auto gap = [&](uint32_t air) {
        return fitsGatewayAir(air) ? spacing(gatewayRules_, air, kLongestBeaconAirUs + kTxTimeoutUs) : UINT32_MAX;
    };
    const auto backlog = [&](uint8_t p) { return backlog_[p]; };
    const auto framesLeft = uint8_t(std::min<uint64_t>(v10::kMaxFrames, uint64_t(UINT32_MAX) - next.frame + 1));

    rotated_ = mode_ == ScheduleMode::ROTATION || rotationTables_;
    if (rotationTables_) --rotationTables_;
    if (!rotated_) {
        static ss::Table table;  // Too large for the stack of the loop task.
        ss::Rules rules;
        rules.maxFrames = framesLeft;
        rules.turnStart = turns_.start;
        rules.turnRound = turns_.round;
        if (plainTables_) {
            --plainTables_;
            rules.group = 0;
        }
        ss::Builder builder(demand_, sent_, population_, ceiling_, true, rate, rest, backlog, gap, rules);
        builder.build(table, next.frame, uint16_t(turn_ + 1), {beacon_.m, beacon_.o, echoes, v10::RescueRule::kBits});
        if (!table.frames) return;
        ss::toBeacon(table, ceiling_, beacon_);
        for (unsigned i = 0, n = 0; i < table.n; ++i) if (!table.entries[i].group) spareEntries_[n++] = table.entries[i].spare;
        nextTurns_ = table.turns ? ss::Cursor{table.nextStart, table.nextRound} : turns_;
        spare_ = ss::timeIsFree(table.complete, table.frames);
    } else {
        // Without open slots for the listed Clients a longer span only delays the next turn.
        const auto longest = std::min(framesLeft, ss::kEveryLength);
        beacon_.frames = uint8_t(std::clamp<uint32_t>(gap(kLongestBeaconAirUs), v10::kMinFrames, longest));
        ss::packRotation(beacon_, population_, cursor_, echoes, rate);
        std::fill_n(spareEntries_, beacon_.n, false);
        spare_ = false;
        nextTurns_ = turns_;
    }

    const auto baseGap = gap(v10::beaconAir(beacon_.n, v10::repeats(beacon_), beacon_.frames, beacon_.m, beacon_.o, echoes, beacon_.list.bits()));
    for (unsigned i = 0; i < echoes; ++i) {
        const auto reserved = echoOrder[i];
        beacon_.echoes[beacon_.e] = {reserved, {}};
        std::copy_n(feedback_.tags[reserved], bf::kTagEchoBytes, beacon_.echoes[beacon_.e].tag);
        ++beacon_.e;
        if (!v10::validCalendar(beacon_) || gap(v10::beaconAir(beacon_)) > std::max<uint32_t>(baseGap, beacon_.frames)) {
            --beacon_.e;
            break;
        }
    }
}

void MulticlientLink::prepareBeacon(uint64_t now) {
    prepared_ = true;
    sealedLength_ = 0;
    const BeaconIdentity next{boot_, uint32_t(nextFrame_)};
    const bool plain = plainTables_ > 0;
    const auto selectionAt = clockAtLeast(now);
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma()) beacon_.ceiling = ceiling_;
    else
#endif
    selectRoster(next);
    if (mode_ == ScheduleMode::ADAPTIVE && !v10::validCalendar(beacon_)) {
        // sealSpan() would refuse it. A table without a list needs no state of the last one.
        log_.event("V11_BEACON_TX", "table_refused");
        plainTables_ = std::max<uint8_t>(plainTables_, 1);
        turns_ = {};
        selectRoster(next);
    }
    measure(telemetry_.worstSelectionUs, selectionAt);
    // The list needs about twice the time of the entries. A processor that is too slow for it must not miss every Beacon.
    // If the entries alone also take too long, the next tables are those of Rotation Mode, which need no search.
    if (!rotated_ && clockAtLeast(selectionAt) - selectionAt > kSelectionBudgetUs) {
        if (plain) rotationTables_ = kPlainTables;
        plainTables_ = kPlainTables;
    }
    const auto air = v10::beaconAir(beacon_);
    const auto start = clockAtLeast(now);
    if (start >= nextBeacon_ || nextBeacon_ - start < secure::signingBudgetUs + kRetuneLeadUs) {
        beaconUnprepared();
        return;
    }
    // The account refills until the launch, which checks it again.
    if (!fitsGatewayAir(air) || !radio_.reserveFrame(nextBeacon_, air, staticTdma() ? beaconPaceUs() : uint64_t(v10::kFrameUs) * beacon_.frames)) {
        if (!telemetry_.airtimeWaiting) log_.event("V11_BEACON_TX", "airtime_wait");
        telemetry_.airtimeWaiting = true;
        ++telemetry_.airtimeDeferrals;
        return;
    }
    if (!security_.sealSpan(next, beacon_, sealedBeacon_, sealedLength_)) log_.event("V11_BEACON_TX", "seal_failed");
    measure(telemetry_.worstCryptoTxUs, start);
    if (clockAtLeast(start) >= nextBeacon_) {
        sealedLength_ = 0;
        beaconUnprepared();
    } else unprepared_ = false;
}

// One line when the Gateway begins to miss Beacons, not one for each.
void MulticlientLink::beaconUnprepared() {
    ++telemetry_.cryptoLate;
    ++telemetry_.beaconsUnprepared;
    if (!unprepared_) log_.event("V11_BEACON_TX", "prepare_late");
    unprepared_ = true;
}

void MulticlientLink::beginData(uint64_t at) {
    const auto air = v10::beaconAir(beacon_);
    lastBeaconStart_ = at - air;
    sentRescue_ = beacon_.rescue;
    ++turn_;
    if (beacon_.ackBack) telemetry_.ack = {feedback_.frame, beacon_.bitmap.count(), beacon_.m, beacon_.e};
    if (rotated_) cursor_ = (cursor_ + beacon_.n) % population_;
    else turns_ = nextTurns_;
    for (unsigned i = 0; i < beacon_.e; ++i)
        peers_[feedback_.positions[beacon_.echoes[i].slot]].lastEcho = identity_.frame;
    feedback_ = {};
    feedback_.frame = identity_.frame;
    feedback_.count = uint8_t(v10::slotCount(beacon_));
    if (mode_ == ScheduleMode::ADAPTIVE) deadSpan_.begin(demand_, sent_, population_, identity_.frame);
    char line[kLogLineBytes];
    std::snprintf(line, sizeof(line), "event=V11_BEACON_TX,result=sent,session=%" PRIu32 ",frame_id=%" PRIu32
        ",entries=%u,slots=%u,frames=%u,ceiling=%u,ack_back=%u,ack_slots=%u,open_acks=%u,echoes=%u,rescue_every=%u,rescue_choices=%u,airtime_us=%" PRIu32,
        identity_.session, identity_.frame, unsigned(beacon_.n), unsigned(feedback_.count), unsigned(beacon_.frames), unsigned(beacon_.ceiling),
        unsigned(beacon_.ackBack), unsigned(beacon_.m), unsigned(beacon_.o), unsigned(beacon_.e),
#if ALORA_HAS_STATIC_TDMA
        staticTdma() ? 0 : beacon_.rescue.often ? 1u : unsigned(v10::kRescueEvery),
        staticTdma() ? 0 : unsigned(beacon_.rescue.choices()), air);
#else
        beacon_.rescue.often ? 1u : unsigned(v10::kRescueEvery), unsigned(beacon_.rescue.choices()), air);
#endif
    log_.text(line);
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma()) return beginStaticFrame(identity_.frame, at);
#endif
    beginFrame(0);
}

uint64_t MulticlientLink::frameStart(uint32_t frame) const {
    const auto frames = frame - identity_.frame;
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma()) {
        if (config_.role == DeviceRole::GATEWAY)
            return nextBeacon_ - (nextFrame_ - frame) * v10::kFrameUs;
        return lastBeaconStart_ + uint64_t(frames) * v10::kFrameUs;
    }
#endif
    // Inside its span a Client counts from the Beacon as before. After it the measured clock error is worth more.
    return lastBeaconStart_ + uint64_t(frames) * v10::kFrameUs + (frames >= beacon_.frames ? driftUs(frames) : 0);
}

// Runs before the reference changes. A Beacon that came late, for example over a relay, makes the measurement wrong if it was
// one of its two Beacons. So each later Beacon of the session has to start where the last one and the measured clock put it,
// also after the time reference was lost (ERR-274). An honest one is off by at most
//   kBeaconToleranceUs            launch windows of this Beacon and the last one, plus the time stamp error,
//   kBeaconLaunchUs * gap / base  launch windows of the two measured Beacons, carried from their distance to this gap,
//   kDriftChangePpm * gap         change of the clocks since the measurement.
// Outside of it one of the Beacons came late, and nothing tells which. The measurement goes and begins again here. This
// Beacon can be the late one. A long gap would hide that, because the tolerance grows with it, so until there is a new
// measurement a gap above kStaleUs begins it again. A refused Beacon always does.
void MulticlientLink::measureDrift(BeaconIdentity next, uint64_t start, bool continuous) {
    const auto apart = [&](const DriftReference& x) { return uint64_t(next.frame - x.frame) * v10::kFrameUs; };
    const DriftReference present{next.frame, start}, previous{identity_.frame, lastBeaconStart_};
    if (next.session != identity_.session) {
        driftFrames_ = 0;
        driftDoubt_ = false;
    } else if (driftFrames_) {
        const auto frames = next.frame - previous.frame;
        const auto gap = apart(previous);
        const auto error = int64_t(start - previous.start) - int64_t(gap) - driftUs(frames);
        const auto bound = kBeaconToleranceUs + uint64_t(kBeaconLaunchUs) * frames / driftFrames_ + gap / 1000000 * v10::kDriftChangePpm;
        if (uint64_t(error < 0 ? -error : error) > bound) {
            driftFrames_ = 0;
            driftDoubt_ = true;
            continuous = false;
        }
    }
    if (!continuous || refusedBeacon_ || (driftDoubt_ && apart(previous) > ss::kStaleUs)) {
        driftOld_ = driftNew_ = present;
        return;
    }
    if (apart(driftOld_) >= std::clamp(uint64_t(driftFrames_) * v10::kFrameUs, v10::kDriftLeastUs, v10::kDriftBaseUs)) {
        driftFrames_ = next.frame - driftOld_.frame;
        driftDoubt_ = false;
        drift_ = int32_t(int64_t(start - driftOld_.start) - int64_t(apart(driftOld_)));
    }
    if (apart(driftNew_) >= v10::kDriftBaseUs) {
        driftOld_ = driftNew_;
        driftNew_ = present;
    }
}

#if ALORA_HAS_STATIC_TDMA
void MulticlientLink::beginStaticFrame(uint64_t frame, uint64_t now) {
    // The next Sync owns its retune and preparation window.
    for (; frame < nextFrame_ && frame <= UINT32_MAX; ++frame) {
        const auto planned = static_tdma::slots(uint32_t(frame));
        if (planned.first == planned.last) continue;
        dataFrame_ = uint32_t(frame);
        frameReceived_[0] = frameReceived_[1] = 0;
        phase_ = Phase::DATA;
        openPart_ = pause_ = false;
        slot_ = 0;
        frameSlots_.first = 0;
        frameSlots_.count = uint8_t(planned.last - planned.first);
        for (unsigned i = 0; i < frameSlots_.count; ++i) {
            const auto p = planned.first[i].position;
            frameSlots_.slots[i] = {p, static_tdma::kClients[p].sf, v10::TableSlot::kMember};
        }
        slotStart_ = frameStart(dataFrame_) + planned.first->startUs;
        rxReady_ = answered_ = false;
        return;
    }
    phase_ = Phase::WAIT;
    quietStart_ = clockAtLeast(now);
    quietEnd_ = nextBeacon_ - bf::kTailUs - bf::kPrepareUs;
}
#endif

void MulticlientLink::beginFrame(uint8_t offset) {
    frameOffset_ = offset;
    dataFrame_ = identity_.frame + offset;
    frameSlots_ = v10::frameSlots(beacon_, offset);
    frameReceived_[0] = frameReceived_[1] = 0;
    openAuthenticated_ = openAccepted_ = openAcknowledged_ = 0;
    phase_ = Phase::DATA;
    openPart_ = pause_ = false;
    slot_ = frameSlots_.first;
    slotStart_ = frameStart(dataFrame_) + frameSlots_.firstUs;
    rxReady_ = answered_ = false;
    quietStart_ = quietEnd_ = 0;
    if (!frameSlots_.count) beginOpen();
}

void MulticlientLink::beginOpen() {
    openPart_ = true;
    openIndex_ = 0;
    slot_ = v10::openSlotId(openIndex_, frameSlots_.open);
    slotStart_ = frameStart(dataFrame_) + frameSlots_.firstOpenUs;
    rxReady_ = answered_ = false;
}

// After the table and after a Beacon that did not go out. A Client that heard no Beacon cannot know of the pause, so the
// Gateway listens in each rescue slot before the next Beacon.
void MulticlientLink::waitForBeacon(uint64_t now) {
    phase_ = Phase::WAIT;
    quietStart_ = clockAtLeast(now);
    quietEnd_ = nextBeacon_ - bf::kTailUs - bf::kPrepareUs;
    identity_.frame = feedback_.frame;
    beacon_.rescue = sentRescue_;  // A Beacon that did not go out has told its rule to nobody (ERR-275).
    if (mode_ != ScheduleMode::ADAPTIVE || !feedback_.frame || now < lastBeaconStart_) return;
    const auto at = v10::reservedStartUs(v10::kRescueSlot, ceiling_);
    auto offset = (quietStart_ - lastBeaconStart_) / v10::kFrameUs;
    if (lastBeaconStart_ + offset * v10::kFrameUs + at < quietStart_ + kRetuneLeadUs) ++offset;
    while (!hasRescue(uint32_t(feedback_.frame + offset))) ++offset;
    const auto frame = feedback_.frame + offset;
    if (frame >= std::min<uint64_t>(nextFrame_, UINT32_MAX)) return;
    phase_ = Phase::DATA;
    pause_ = openPart_ = true;
    dataFrame_ = uint32_t(frame);
    frameSlots_ = v10::FrameSlots();
    frameReceived_[0] = frameReceived_[1] = 0;
    slot_ = v10::kRescueSlot;
    slotStart_ = frameStart(dataFrame_) + at;
    rxReady_ = answered_ = false;
}

void MulticlientLink::gateway(uint64_t now, const RadioEvent& event) {
    if (phase_ == Phase::BEACON_TX) {
        if (radio_.transmitting()) return;
        phase_ = Phase::WAIT;
        const auto at = event.completedAt(now);
        const auto air = v10::beaconAir(beacon_);
        if (event.type == RadioEventType::TX_DONE && at >= air && receiveWindow(at, beaconLaunch_, air, kLaunchUs)) {
            beginData(at);
            if (oldGrid_) {
                // The table had its turn, but nobody could answer it.
                for (uint8_t f = 0; f < beacon_.frames; ++f) {
                    frameSlots_ = v10::frameSlots(beacon_, f);
                    for (unsigned i = 0; i < frameSlots_.count; ++i) demand_[frameSlots_.slots[i].position].lastTurn = turn_;
                }
                phase_ = Phase::WAIT;
                quietStart_ = clockAtLeast(now);
                quietEnd_ = nextBeacon_ - bf::kTailUs - bf::kPrepareUs - kRetuneLeadUs;
            }
        } else {
            log_.event("V11_BEACON_TX", "completion_missing_or_late");
#if ALORA_HAS_STATIC_TDMA
            if (staticTdma()) beginStaticFrame(identity_.frame, now);
            else
#endif
            waitForBeacon(now);
        }
        return;
    }
    if (phase_ == Phase::DATA) {
        gatewaySlot(now, event);
        if (phase_ == Phase::DATA) return;
        now = clockAtLeast(now);
    }
    if (!boot_ || nextFrame_ >= UINT32_MAX) {
        startSession(now);
        return;
    }
    if (followOldGrid(now, event)) {
        prepareSf(v10::kRescueSf, now);
        armRx(clockAtLeast(now));
        return;
    }
    prepareSf(kControlSf, now);
    if (now < nextBeacon_) {
        if (!prepared_ && nextBeacon_ - now <= uint64_t(bf::kTailUs) + bf::kPrepareUs) prepareBeacon(now);
        return;
    }
    const auto start = nextBeacon_;
    const auto frame = nextFrame_;
#if ALORA_HAS_STATIC_TDMA
    const auto staticLength = sealedLength_;
    if (staticTdma()) {
        const auto stride = static_tdma::kSyncStride;
        const auto elapsed = (now - start) / v10::kFrameUs;
        const auto until = (elapsed / stride + 1) * stride;
        nextBeacon_ = start + until * v10::kFrameUs;
        nextFrame_ = frame + until;
        sealedLength_ = 0;
        prepared_ = false;
        identity_ = {boot_, uint32_t(nextFrame_ - stride)};
        if (staticLength && radioSf_ == kControlSf && launchWindow(now, start)) {
            beaconLaunch_ = now;
            const auto header = logFrame(MessageType::BEACON, identity_, config_.nodeId, boot_);
            if (!tx(now, start, header, nullptr, sealedBeacon_, staticLength)) {
                phase_ = Phase::BEACON_TX;
                return;
            }
        }
        beginStaticFrame(identity_.frame, now);
        return;
    }
#endif
    const auto elapsed = (now - start) / v10::kFrameUs + 1;
    nextBeacon_ += elapsed * v10::kFrameUs;
    nextFrame_ += elapsed;
    quietEnd_ = nextBeacon_ - bf::kTailUs - bf::kPrepareUs;
    const auto length = sealedLength_;
    sealedLength_ = 0;
    prepared_ = false;
    if (!length || radioSf_ != kControlSf || !launchWindow(now, start)) return waitForBeacon(now);
    identity_ = {boot_, uint32_t(frame)};
    beaconLaunch_ = now;
    const auto header = logFrame(MessageType::BEACON, identity_, config_.nodeId, boot_);
    const auto gap = std::max<uint32_t>(beacon_.frames,
        spacing(gatewayRules_, v10::beaconAir(beacon_), kLongestBeaconAirUs + kTxTimeoutUs));
    // SET_TX can have taken effect even when the driver reports a later error.
    nextFrame_ = frame + gap;
    nextBeacon_ = start + uint64_t(gap) * v10::kFrameUs;
    beaconGapUs_ = uint64_t(gap) * v10::kFrameUs;
    quietEnd_ = nextBeacon_ - bf::kTailUs - bf::kPrepareUs;
    const auto code = tx(now, start, header, nullptr, sealedBeacon_, length);
    // No Client sends before its second Beacon of a session. So the span of the first one is free to listen on.
    if (feedback_.frame || boot_ == 1) oldGrid_ = false;
    if (!code) {
        phase_ = Phase::BEACON_TX;
        return;
    }
    if (code == radio_status::txLaunchExpired || code == radio_status::txAirtimeRefused) {
        // Nothing went on air, so the next frame can carry a new Beacon.
        nextFrame_ = frame + elapsed;
        nextBeacon_ = start + elapsed * v10::kFrameUs;
    }
    waitForBeacon(now);
}

bool MulticlientLink::rescueSlot() const {
    return openPart_ && slot_ == v10::kRescueSlot && hasRescue(dataFrame_);
}

uint8_t MulticlientLink::slotSf() const {
    return !openPart_ ? tableSlot().sf : rescueSlot() ? v10::kRescueSf : kControlSf;
}

uint32_t MulticlientLink::slotGuard() const {
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma()) return static_tdma::kGuardUs;
#endif
    if (!openPart_) return v10::tableGuardUs(frameOffset_);
    if (rescueSlot()) return v10::rescueGuardUs(beacon_.ceiling);
    return slot_ >= v10::kReservedOpenBase ? v10::kReservedGuardUs : v10::kClockGuardUs;
}

const v10::TableSlot& MulticlientLink::tableSlot() const { return frameSlots_.slots[slot_ - frameSlots_.first]; }

// A Client only counts up. Two boards with one Client image give this sign, or a Client whose flash was erased (ERR-256).
void MulticlientLink::lowerBoot(const DataIdentity& data, uint32_t last) {
    ++telemetry_.lowerBoots;
    char line[160];
    std::snprintf(line, sizeof(line), "event=V11_LOWER_BOOT,hint=possible_twin,source_id=%u,client_boot=%" PRIu32
        ",last_boot=%" PRIu32 ",lower_boots=%" PRIu32, unsigned(data.source), data.boot, last, telemetry_.lowerBoots);
    log_.text(line);
}

void MulticlientLink::receiveData(const RadioEvent& event, uint64_t now) {
    DataIdentity data;
    const auto at = event.completedAt(now);
    const auto sf = slotSf();
    if (radioSf_ != sf || !security_.inspectSpanData(event.bytes, event.length, data) ||
        data.beacon.frame != dataFrame_ || data.sf != sf || data.slot != slot_ || data.size > ceiling_ || !data.size ||
        !receiveWindow(at, slotStart_, bf::dataAir(data.size, sf), kLaunchUs + slotGuard())) return;
    const auto position = registryPosition(data.source, config_.gatewayId);
    if (position >= population_ || (!openPart_ && position != tableSlot().position)) return;
    auto& peer = peers_[position];
    const auto bit = uint64_t{1} << (position % 64);
    auto& seen = frameReceived_[position / 64];
    if (answered_ || (seen & bit)) {
        ++telemetry_.duplicates;
        return;
    }
    uint8_t bytes[64];
    const auto cryptoAt = clockAtLeast(now);
    const bool valid = security_.openSpanData(event.bytes, event.length, data, bytes);
    measure(telemetry_.worstCryptoRxUs, cryptoAt);
    if (!valid || data.boot < peer.boot) {
        ++telemetry_.authDrops;
        if (valid) lowerBoot(data, peer.boot);
        return;
    }
    seen |= bit;
    ++telemetry_.authenticated;
    ++telemetry_.data;
    answered_ = true;
    if (openPart_) ++openAuthenticated_;
    observePeer(at, data.source, event);
    heardFrame_ = dataFrame_;
    missedAnnounced_ = false;
    telemetry_.lastDataSf = data.sf;
    auto& demand = demand_[position];
    const bool sameBoot = data.boot == peer.boot;
    if (!sameBoot) peer.lastEcho = 0;
    peer.boot = data.boot;
    backlog_[position] = data.backlog;
    sent_[position] = dataFrame_;
    const bool rescue = rescueSlot();
    if (rescue) {
        rescued_[position] = dataFrame_;
        deadSpan_.rescued(position, dataFrame_);
    }
    if (!staticTdma() && adaptDataSf_ && event.metrics && std::isfinite(event.snr))
        ds::linkAnswer(peer.link, event.snr, data.sf, rescue ? uint8_t(0) : demand.duePolls, sameBoot, spare_, ss::kLink);
    const auto sinkAt = clockAtLeast(now);
    const auto stage = payload_.deliver({data.source, data.boot, boot_, dataFrame_, data.slot, bytes, data.size});
    measure(telemetry_.worstSinkUs, sinkAt);
    const auto stream = data.size >= kRecordHeaderBytes ? get32(bytes) : 0;
    const auto record = stream ? get16(bytes + 4) : uint16_t(0);
    const bool sameStream = stream && peer.stream == stream;
    const bool backfill = demand.delivered() &&
        ((sameStream && ds::olderRecord(demand, dataFrame_, record)) || (stream && stream < peer.stream));
    const auto next = sinkAcknowledges(stage) ? data.next : data.confirmed ? uint8_t(1) : ds::kNoHint;
    if (mode_ == ScheduleMode::ADAPTIVE) {
        if (!rescue) ss::slotAnswered(demand, dataFrame_, turn_, next, sinkAcknowledges(stage));
        else if (sinkAcknowledges(stage)) ss::rescueTaken(demand, dataFrame_, next);
        if (!openPart_) deadSpan_.answer();
        else if (!rescue) deadSpan_.openAnswer(position);
    } else ds::poll(demand, dataFrame_, turn_, true, false, next);
    bool fresh = false;
    if (sinkAcknowledges(stage)) {
        if (!staticTdma()) {
            unsigned ack = slot_;
            if (!openPart_) feedback_.accepted.set(slot_);
            else {
                ++openAccepted_;
                ack = kFeedbackEntries;
                // The list of open receptions has 32 frames. A later one in a long pause gets no acknowledgment.
                const auto offset = dataFrame_ - feedback_.frame;
                if (feedback_.openCount < v10::kMaxOpen && offset < v10::kMaxFrames) {
                    const auto i = feedback_.openCount++;
                    feedback_.open[i] = {uint8_t(position), uint8_t(offset)};
                    ack = v10::kMaxSlots + i;
                    ++openAcknowledged_;
                }
            }
            if (ack < kFeedbackEntries) {
                feedback_.positions[ack] = uint8_t(position);
                feedback_.echo[ack] = !data.confirmed;
                if (!data.confirmed)
                    std::memcpy(feedback_.tags[ack], event.bytes + event.length - secure::tagBytes, bf::kTagEchoBytes);
            }
        }
        const bool stored = stage == SinkResult::DUPLICATE && stream &&
            peer.refusedStream == stream && refusedRecord_[position] == record;
        if (stage == SinkResult::DISCARDED) {
            ++telemetry_.discarded;
            if (peer.refusedStream == stream && refusedRecord_[position] == record) peer.refusedStream = 0;
        } else if (stage == SinkResult::DUPLICATE && !stored) ++telemetry_.recordDuplicates;
        else {
            fresh = true;
            ++telemetry_.accepted;
            if (stored || stage == SinkResult::PERSISTED) ++telemetry_.persisted;
            if (!backfill) {
                if (mode_ == ScheduleMode::ADAPTIVE) ss::recordTaken(demand, dataFrame_, record, sameStream);
                else ds::sample(demand, dataFrame_, record, sameStream);
                if (stream) peer.stream = stream;
            }
            peer.refusedStream = 0;
        }
    } else {
        ++telemetry_.refused;
        peer.refusedStream = stream;
        refusedRecord_[position] = record;
    }
    char line[kLogLineBytes];
    std::snprintf(line, sizeof(line), "event=V11_DATA_RX,result=%s,session=%" PRIu32 ",beacon_frame=%" PRIu32
        ",frame_id=%" PRIu32 ",slot=%u,source_id=%u,client_boot=%" PRIu32 ",sf=%u,rssi_dbm=%.1f,snr_db=%.2f"
        ",confirmed=%u,next=%u,backlog=%u,fresh=%u,stream=%" PRIu32 ",record=%u",
        sinkResultName(stage), boot_, identity_.frame, dataFrame_, unsigned(slot_), unsigned(data.source), data.boot,
        unsigned(sf), event.metrics ? event.rssi : NAN, event.metrics ? event.snr : NAN, unsigned(data.confirmed),
        unsigned(data.next), unsigned(data.backlog), unsigned(fresh), stream, unsigned(record));
    log_.text(line);
}

void MulticlientLink::gatewaySlot(uint64_t now, const RadioEvent& event) {
    if (event.type == RadioEventType::RX_DONE) {
        receiveData(event, now);
        now = clockAtLeast(now);
    }
    if (completedReceive(event) && event.completedAt(now) < slotStart_) rxReady_ = false;
    // One loop may skip a frame after a stalled application. Never retune
    // or count a due miss in a slot that the radio could not actually hear.
    while (phase_ == Phase::DATA) {
        const auto sf = slotSf();
        const auto close = slotStart_ + bf::dataAir(ceiling_, sf) + kLaunchUs + slotGuard();
        if (now < close && !answered_) {
            if (now + kRetuneLeadUs >= slotStart_) prepareSf(sf, now);
            if (now <= slotStart_ && radioSf_ == sf && radio_.receiving()) rxReady_ = true;
            return;
        }
        if (!openPart_) {
            const auto p = tableSlot().position;
            const auto entry = tableSlot().entry;
            const bool spare = entry != v10::TableSlot::kMember && spareEntries_[entry];
            auto& demand = demand_[p];
            const bool completedInSlot = completedReceive(event) && radio_.healthy() &&
                event.completedAt(now) >= slotStart_ && event.completedAt(now) < close;
            const bool heard = rxReady_ && radioSf_ == sf && (radio_.receiving() || completedInSlot);
            if (!answered_ && heard && !spare) {
                if (mode_ == ScheduleMode::ADAPTIVE) {
                    if (ss::sampleDue(demand, dataFrame_)) sent_[p] = dataFrame_;
                    deadSpan_.empty(demand, dataFrame_);
                    ss::slotEmpty(demand, dataFrame_, turn_, identity_.frame, deadSpan_.openAnswered(p));
                } else ds::poll(demand, dataFrame_, turn_, false, false, 0);
            } else if (!answered_ && !spare) demand.lastTurn = turn_;
            if (!answered_) {
                char line[kLogLineBytes];
                std::snprintf(line, sizeof(line), "event=V11_SLOT,result=%s,session=%" PRIu32 ",beacon_frame=%" PRIu32
                    ",frame_id=%" PRIu32 ",slot=%u,source_id=%u,sf=%u,spare=%u", heard ? "unanswered" : "not_heard",
                    boot_, identity_.frame, dataFrame_, unsigned(slot_), unsigned(registeredId(p, config_.gatewayId)),
                    unsigned(sf), unsigned(spare));
                log_.text(line);
            }
            ++slot_;
#if ALORA_HAS_STATIC_TDMA
            if (staticTdma()) {
                if (slot_ == frameSlots_.count) beginStaticFrame(uint64_t(dataFrame_) + 1, now);
                else slotStart_ = frameStart(dataFrame_) + static_tdma::slots(dataFrame_).first[slot_].startUs;
                rxReady_ = answered_ = false;
                continue;
            }
#endif
            slotStart_ += v10::tableSlotUs({p, sf, ceiling_}, frameOffset_);
            if (slot_ == unsigned(frameSlots_.first) + frameSlots_.count) beginOpen();
        } else if (pause_) {
            waitForBeacon(now);
        } else if (++openIndex_ < openCount()) {
            slot_ = v10::openSlotId(openIndex_, frameSlots_.open);
            slotStart_ = frameStart(dataFrame_) + v10::openStartUs(frameSlots_, openIndex_, ceiling_);
        } else {
            char line[kLogLineBytes];
            std::snprintf(line, sizeof(line), "event=V11_OPEN,session=%" PRIu32 ",beacon_frame=%" PRIu32
                ",frame_id=%" PRIu32 ",slots=%u,authenticated=%u,accepted=%u,acknowledgeable=%u",
                boot_, identity_.frame, dataFrame_, unsigned(openCount()), unsigned(openAuthenticated_),
                unsigned(openAccepted_), unsigned(openAcknowledged_));
            log_.text(line);
            if (mode_ == ScheduleMode::ADAPTIVE) deadSpan_.endFrame(demand_, sent_);
            if (frameOffset_ + 1 < beacon_.frames) beginFrame(uint8_t(frameOffset_ + 1));
            else {
                reviewReachability();
                waitForBeacon(now);
            }
        }
        rxReady_ = answered_ = false;
    }
}

void MulticlientLink::reviewReachability() {
    telemetry_.unreachableClients = telemetry_.firstUnreachable = 0;
    missedAnnounced_ = false;
    for (uint16_t p = 0; p < population_; ++p) {
        const auto& demand = demand_[p];
        if (demand.unanswered < kUnreachableTurns ||
            (demand.duePolls < kUnreachableTurns && !demand.silent())) continue;
        if (!telemetry_.unreachableClients) telemetry_.firstUnreachable = registeredId(p, config_.gatewayId);
        ++telemetry_.unreachableClients;
        // A Client in the rescue slot answers no poll but still sends (ERR-280), a frame of its choice after the sample. So the
        // sample is missed only if nobody was heard until kStaleUs after it was due.
        missedAnnounced_ = missedAnnounced_ || (bf::later(demand.nextDue, heardFrame_) && demand.due(dataFrame_ - uint32_t(ss::kStaleUs / v10::kFrameUs)));
    }
}

void MulticlientLink::finishAttempts() {
    if (attempts_.count) telemetry_.result = PayloadResult::UNKNOWN;
    for (unsigned i = 0; i < attempts_.count; ++i)
        payload_.endAttempt(attempts_.entries[i].record, PayloadResult::UNKNOWN);
    attempts_.clear();
}

void MulticlientLink::loseAnchor() {
    rotateBoot_ = rotateBoot_ || (anchored_ && boot_);
    anchored_ = confirmed_ = clientContinuous_ = false;
    finishAttempts();
    phase_ = Phase::WAIT;
    clientPlannedFrame_ = clientSentFrame_ = 0;
    openToken_ = 0;
    openEligibleFrame_ = clientOpenAt_ = 0;
}

void MulticlientLink::acceptFeedback(BeaconIdentity next, const v10::Beacon& feedback) {
    const auto position = uint8_t(registryPosition(config_.nodeId, config_.gatewayId));
    bool openAccepted = false, openUnanswered = false;
    for (unsigned i = 0; i < attempts_.count; ++i) {
        const auto& attempt = attempts_.entries[i];
        const auto index = attempts_.ackIndex(i, next, feedback, position);
        const bool accepted = attempts_.boot == boot_ && attempts_.acknowledged(i, next, feedback, position);
        if (accepted) {
            if (!confirmed_) security_.confirmSession(next.session);
            confirmed_ = true;
            backoff_[0] = backoff_[1] = {};
            ++telemetry_.accepted;
            telemetry_.confirmedDataSf = attempt.sf;
            telemetry_.result = PayloadResult::ACCEPTED;
        } else {
            const bool missing = index >= 0 && index < v10::kMaxSlots && !feedback.bitmap.has(unsigned(index));
            telemetry_.result = missing ? PayloadResult::MISSING : PayloadResult::UNKNOWN;
        }
        if (v10::openSlot(attempt.slot)) {
            openAccepted = openAccepted || accepted;
            openUnanswered = openUnanswered || !accepted;
        }
        payload_.endAttempt(attempt.record, telemetry_.result);
        const auto header = logFrame(MessageType::DATA, {attempts_.session, attempt.frame}, config_.nodeId, boot_, attempt.slot);
        log_.event("V11_ACK", accepted ? "accepted" : telemetry_.result == PayloadResult::MISSING ? "missing" : "unknown",
                   &header, nullptr, 0, 0, attempt.sf);
    }
    if (openAccepted) openTries_ = 0;
    else if (openUnanswered && openTries_ < 3) ++openTries_;
    openToken_ = 0;
    openEligibleFrame_ = 0;
    attempts_.clear();
}

void MulticlientLink::receiveBeacon(const RadioEvent& event, uint64_t now) {
    if (radioSf_ != kControlSf || event.length <= 3 || event.bytes[3] != uint8_t(MessageType::BEACON)) return;
    auto& incoming = incoming_;
    BeaconIdentity next;
    // The rest between two DATA follows from the ceiling, so the turns need the same one on both sides.
    if (!security_.inspectSpan(event.bytes, event.length, next, incoming, rest_) || incoming.ceiling > ceiling_ ||
        (incoming.list.form == v10::List::TURNS && incoming.ceiling != ceiling_)) {
        ++telemetry_.authDrops;
        return;
    }
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma() && (!static_tdma::syncFrame(next.frame) || incoming.ceiling != ceiling_ ||
        incoming.frames != v10::kMinFrames || incoming.n || incoming.ackBack ||
        incoming.list.form != v10::List::NONE || incoming.rescue.often || incoming.rescue.shift)) {
        ++telemetry_.authDrops;
        return;
    }
#endif
    const auto at = event.completedAt(now);
    const auto air = v10::beaconAir(incoming);
    if (at < air) return;
    const auto start = at - air;
    const auto previous = identity_;
    const bool sameSession = previous.session == next.session;
    bool continuous = anchored_ && sameSession;
    bool stale = next.session < security_.sessionFloor() || next.session < previous.session ||
        (sameSession && next.frame <= previous.frame);
    uint64_t reference = start;
    if (continuous && !stale) {
        const auto frames = next.frame - previous.frame;
        const auto gap = uint64_t(frames) * v10::kFrameUs;
        const auto expected = anchorStart_ + gap;
        const auto tolerance = beaconToleranceUs(gap);
        reference = std::min(start, expected + tolerance - kBeaconToleranceUs);
#if ALORA_HAS_STATIC_TDMA
        const auto minimum = staticTdma() ? 1 : beacon_.frames;
        if (frames < unsigned(minimum) || start > expected + tolerance) stale = true;
#else
        if (frames < beacon_.frames || start > expected + tolerance) stale = true;
#endif
        else if (start + tolerance < expected) {
            if (confirmed_) stale = true;
            else continuous = false;
        }
    } else if (anchored_ && confirmed_ && start < lastBeaconStart_ + uint64_t(beacon_.frames) * v10::kFrameUs) stale = true;
    if (stale) {
        // An old one says nothing about the time reference, and neither does one that anybody could have sent.
        if (!refusedBeacon_ && sameSession && next.frame > previous.frame) {
            uint8_t epoch[secure::epochBytes];
            refusedBeacon_ = security_.verifySpan(event.bytes, event.length, epoch) && security_.sameEpoch(epoch);
        }
        ++telemetry_.staleBeacons;
        return;
    }
    uint8_t epoch[secure::epochBytes];
    const auto cryptoAt = clockAtLeast(now);
    const bool verified = security_.verifySpan(event.bytes, event.length, epoch);
    measure(telemetry_.worstCryptoRxUs, cryptoAt);
    if (!verified || (sameSession && !security_.sameEpoch(epoch))) {
        ++telemetry_.authDrops;
        return;
    }
    ++telemetry_.authenticated;
    if (!continuous && anchored_) loseAnchor();
    if (!sameSession) {
        telemetry_.ack = {};
        telemetry_.confirmedDataSf = 0;
        telemetry_.result = PayloadResult::NONE;
    }
    if (incoming.ackBack) telemetry_.ack = {next.frame - incoming.ackBack, incoming.bitmap.count(), incoming.m, incoming.e};
#if ALORA_HAS_STATIC_TDMA
    if (!staticTdma())
#endif
    if (continuous) acceptFeedback(next, incoming);
    security_.acceptEpoch(epoch);
    anchored_ = true;
    clientContinuous_ = continuous;
#if ALORA_HAS_STATIC_TDMA
    if (!staticTdma())
#endif
    measureDrift(next, start, continuous);
    identity_ = next;
    anchorStart_ = continuous ? reference : start;
    anchorAt_ = at;
    refusedBeacon_ = false;
    beaconGapUs_ = continuous && start > lastBeaconStart_ ? start - lastBeaconStart_ : 0;
    lastBeaconStart_ = start;
    beacon_ = incoming;
    spanSlots_ = uint8_t(v10::slotCount(beacon_));
    lastOwnFrame_ = v10::lastSlotFrame(beacon_, registryPosition(config_.nodeId, config_.gatewayId));
    clientOpenAt_ = 0;
    clientPlannedFrame_ = 0;
    phase_ = Phase::WAIT;
    observePeer(at, config_.gatewayId, event);
    const auto header = logFrame(MessageType::BEACON, next, config_.gatewayId, next.session);
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma()) {
        log_.event("V11_BEACON_RX", "accepted", &header, &event, 0, air, kControlSf);
        return;
    }
#endif
    log_.event("V11_BEACON_RX", continuous ? "accepted" : "anchor_only", &header, &event, 0, air, kControlSf);
    // Nothing is planned here. dataFrame_ goes along for the status, which else shows a frame of the old session (ERR-284).
    if (!continuous) clientPlannedFrame_ = dataFrame_ = next.frame;
}

void MulticlientLink::planOpen(uint32_t frame, uint8_t offset, uint64_t now) {
    const bool stale = offset >= beacon_.frames, rescue = stale && hasRescue(frame);
    if (stale ? (!rescue && (!confirmed_ || beacon_.frames <= v10::kMinFrames)) :
        hasOwnTableSlot(mode_ == ScheduleMode::ROTATION ? 0 : offset)) return;
    const auto rest = spacing(clientRules_, bf::dataAir(beacon_.ceiling, rescue ? v10::kRescueSf : kControlSf), clientBurst(ceiling_));
    if (clientSentFrame_ && frame - clientSentFrame_ < rest) return;
    const auto candidate = payload_.candidate(rescue, beacon_.ceiling);
    if (!candidate) return;
    // The random wait begins after the backoff of an unconfirmed Client. Inside it the wait would be over at its end, and
    // Clients with the same history would send together again.
    const auto opens = frameStart(frame) + (rescue ? v10::reservedStartUs(v10::kRescueSlot, beacon_.ceiling) + v10::rescueGuardUs(beacon_.ceiling) / 2 :
        stale ? v10::reservedStartUs(v10::kReservedOpenBase, beacon_.ceiling) : frameSlots_.firstOpenUs);
    if (!confirmed_ && opens < backoff_[true].until) {
        telemetry_.clientIssue = ClientScheduleIssue::SESSION_HOLD;
        return;
    }
    // In a rescue frame the reserved slots are gone. A Client with the present Beacon uses the others. Without any the random
    // wait begins later, or waits of 0 and of 1 frame would both end in the next frame.
    const uint8_t slots = rescue ? 1 : stale ? v10::kReservedOpen : uint8_t(frameSlots_.open - (hasRescue(frame) ? v10::kReservedOpen : 0));
    if (!slots) return;
    if (!stale && (!openEligibleFrame_ || candidate.token != openToken_)) {
        uint8_t wait;
        if (!security_.randomBelow(uint8_t(1u << openTries_), wait)) return;
        openToken_ = candidate.token;
        openEligibleFrame_ = uint64_t(frame) + wait;
    }
    if (!stale && frame < openEligibleFrame_) return;
    uint8_t index;
    // The last Beacon told with which chance to send, so that several Clients without a Beacon share the slots.
    if (rescue && (!security_.randomBelow(beacon_.rescue.choices(), index) || index)) return;
    if (!security_.randomBelow(slots, index)) return;
    slot_ = stale ? uint8_t(v10::kReservedOpenBase + index) : v10::openSlotId(index, frameSlots_.open);
    const auto start = stale ? v10::reservedStartUs(slot_, beacon_.ceiling) :
        v10::openStartUs(frameSlots_, index, beacon_.ceiling);
    openPart_ = true;
    staleSlot_ = stale;
    slotStart_ = frameStart(frame) + start + slotGuard() / 2;
    if (stale && !rescue && slotStart_ + kLaunchUs - lastBeaconStart_ > ss::kStaleUs) return;
    if (now < slotStart_ + kLaunchUs) phase_ = Phase::CLIENT_SLOT;
}

void MulticlientLink::planClientFrame(uint32_t frame, uint64_t now) {
    clientPlannedFrame_ = frame;
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma()) {
        phase_ = Phase::WAIT;
        dataFrame_ = frame;
        const auto p = registryPosition(config_.nodeId, config_.gatewayId);
        const auto planned = static_tdma::slots(frame);
        for (auto s = planned.first; s != planned.last; ++s) {
            if (s->position != p) continue;
            slot_ = uint8_t(s - planned.first);
            frameSlots_.slots[0] = {uint8_t(p), static_tdma::kClients[p].sf, v10::TableSlot::kMember};
            frameSlots_.first = slot_;
            openPart_ = staleSlot_ = false;
            slotStart_ = frameStart(frame) + s->startUs + static_tdma::kGuardUs / 2;
            if (now < slotStart_ + kLaunchUs) phase_ = Phase::CLIENT_SLOT;
            return;
        }
        return;
    }
#endif
    const auto gap = frame - identity_.frame;
    const auto first = frameStart(frame) + v10::reservedStartUs(v10::kReservedOpenBase, beacon_.ceiling);
    // For the rescue slot one Beacon is enough, also before the Gateway confirmed the boot (THREAT_MODEL.md, TH8 and RR4).
    const auto rescueAt = first + v10::rescueGuardUs(beacon_.ceiling) / 2;
    const bool rescue = gap >= beacon_.frames && hasRescue(frame) && rescueAt > anchorAt_ + v10::kRescueFromUs &&
        rescueAt <= anchorAt_ + rescueUntilUs();
    if (!clientContinuous_ && !rescue) return;
    dataFrame_ = frame;
    phase_ = Phase::WAIT;
    clientOpenAt_ = 0;
    if (gap >= beacon_.frames) {
        if (rescue) clientOpenAt_ = first;
        else if (!hasRescue(frame) && confirmed_ && beacon_.frames > v10::kMinFrames &&
            first - lastBeaconStart_ < ss::kStaleUs) clientOpenAt_ = first;
        return;
    }
    const auto offset = frameOffset_ = uint8_t(gap);
    frameSlots_ = v10::frameSlots(beacon_, offset);
    const auto position = registryPosition(config_.nodeId, config_.gatewayId);
    auto start = frameStart(frame) + frameSlots_.firstUs;
    for (unsigned i = 0; i < frameSlots_.count; ++i) {
        const auto& slot = frameSlots_.slots[i];
        if (slot.position == position) {
            slot_ = uint8_t(frameSlots_.first + i);
            openPart_ = staleSlot_ = false;
            slotStart_ = start + slotGuard() / 2;
            if (now < slotStart_ + kLaunchUs) phase_ = Phase::CLIENT_SLOT;
            else if (payload_.pending()) telemetry_.clientIssue = ClientScheduleIssue::NO_DATA_TX;
            return;
        }
        start += v10::tableSlotUs({slot.position, slot.sf, beacon_.ceiling}, offset);
    }
    if (!hasOwnTableSlot(mode_ == ScheduleMode::ROTATION ? 0 : offset))
        clientOpenAt_ = frameStart(frame) + frameSlots_.firstOpenUs;
}

#if ALORA_HAS_STATIC_TDMA
bool MulticlientLink::staticSendAllowed(uint64_t now, const static_tdma::FrameSlots& planned) const {
    const auto p = registryPosition(config_.nodeId, config_.gatewayId);
    return anchored_ && now >= anchorAt_ && now - anchorAt_ < static_tdma::kHoldUs &&
        dataFrame_ > clientSentFrame_ && planned.count(uint8_t(p)) == 1;
}

void MulticlientLink::finishStaticAttempt(uint32_t token) {
    payload_.startAttempt(token, false, ceiling_);
    payload_.endAttempt(token, PayloadResult::UNKNOWN);
    if (token == payload_.ownToken() && payload_.pending_) {
        if (staticHeldToken_ != token) {
            staticHeldToken_ = token;
            staticHeldAttempts_ = 0;
        }
        if (++staticHeldAttempts_ >= static_tdma::kAttemptLimit) payload_.pending_ = false;
    }
    telemetry_.result = PayloadResult::UNKNOWN;
}
#endif

void MulticlientLink::launchData(uint64_t now) {
    phase_ = Phase::WAIT;
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma() && !staticSendAllowed(now, static_tdma::slots(dataFrame_))) return;
#endif
    const bool rescue = rescueSlot();
    const auto candidate = payload_.candidate(rescue, beacon_.ceiling);
    if (!candidate) return;
    const auto sf = slotSf();
    if (!launchWindow(now, slotStart_) || radioSf_ != sf || !boot_ || rotateBoot_) {
        telemetry_.clientIssue = ClientScheduleIssue::NO_DATA_TX;
        return;
    }
    auto& backoff = backoff_[openPart_];
#if ALORA_HAS_STATIC_TDMA
    if (!staticTdma())
#endif
    if (!confirmed_ && now < backoff.until) {
        telemetry_.clientIssue = ClientScheduleIssue::SESSION_HOLD;
        return;
    }
    if (!candidate.size || candidate.size > beacon_.ceiling) {
        payload_.endAttempt(candidate.token, PayloadResult::NOT_ADMITTED, beacon_.ceiling);
        telemetry_.result = PayloadResult::NOT_ADMITTED;
        return;
    }
    const auto air = bf::dataAir(candidate.size, sf);
    const BeaconIdentity current{identity_.session, dataFrame_};
    const auto header = logFrame(MessageType::DATA, current, config_.nodeId, boot_, slot_);
    if (!radio_.reserveFrame(now, air, v10::spanSlotUs({0, sf, beacon_.ceiling}))) {
        ++telemetry_.airtimeDeferrals;
        telemetry_.airtimeWaiting = true;
        telemetry_.clientIssue = ClientScheduleIssue::AIRTIME_WAIT;
        log_.event("V11_DATA_TX", "airtime_wait", &header, nullptr, 0, air, sf, identity_.session);
        return;
    }
    const auto cryptoAt = clockAtLeast(now);
    const auto hint = mode_ == ScheduleMode::ADAPTIVE ? payload_.spanHint(frameStart(dataFrame_)) : ds::kNoHint;
    const DataIdentity data{current, boot_, config_.nodeId, slot_, sf, candidate.size, hint, confirmed_, candidate.backlog};
    uint8_t bytes[bf::kDataOverhead + 64];
    size_t length;
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma()) clientSentFrame_ = dataFrame_;
#endif
    if (!security_.sealSpanData(data, candidate.bytes, bytes, length)) {
        log_.event("V11_DATA_TX", "seal_failed", &header);
        return;
    }
    measure(telemetry_.worstCryptoTxUs, cryptoAt);
    now = clockAtLeast(now);
    if (!launchWindow(now, slotStart_)) {
        ++telemetry_.cryptoLate;
        log_.event("V11_DATA_TX", "security_launch_late", &header);
        return;
    }
    clientSentFrame_ = dataFrame_;  // A failed start can still have reached SET_TX.
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma()) {
        // End the launch window before the hold expires, including a driver delay.
        if (slotStart_ + kLaunchUs >= anchorAt_ + static_tdma::kHoldUs) return;
        const auto code = tx(now, slotStart_, header, "V11_DATA_TX", bytes, length);
        if (code != radio_status::txLaunchExpired && code != radio_status::txAirtimeRefused)
            finishStaticAttempt(candidate.token);
        telemetry_.clientIssue = code ? ClientScheduleIssue::NO_DATA_TX : ClientScheduleIssue::NONE;
        if (!code) {
            telemetry_.lastDataSf = sf;
            ++telemetry_.data;
        }
        return;
    }
#endif
    if (tx(now, slotStart_, header, "V11_DATA_TX", bytes, length)) {
        telemetry_.clientIssue = ClientScheduleIssue::NO_DATA_TX;
        return;
    }
    uint8_t tag[bf::kTagEchoBytes];
    std::memcpy(tag, bytes + length - secure::tagBytes, sizeof(tag));
    if (attempts_.count >= SpanAttempts::kCapacity) {
        payload_.endAttempt(attempts_.entries[0].record, PayloadResult::UNKNOWN);
        attempts_.dropOldest();
    }
    if (attempts_.append(data, candidate.token, staleSlot_ ? 0 : identity_.frame, spanSlots_, tag))
        payload_.startAttempt(candidate.token, rescue, beacon_.ceiling);
    telemetry_.lastDataSf = sf;
    telemetry_.clientIssue = ClientScheduleIssue::NONE;
    ++telemetry_.data;
    if (!confirmed_) {
        const auto shift = std::min(backoff.probes, kCandidateBackoffShift);
        backoff.until = now + (uint64_t(v10::kFrameUs) << shift) - v10::kFrameUs / 2;
        if (backoff.probes != UINT8_MAX) ++backoff.probes;
    }
}

void MulticlientLink::client(uint64_t now, const RadioEvent& event) {
    // With a measured clock the time reference lives as long as the rescue slot needs it.
#if ALORA_HAS_STATIC_TDMA
    if (staticTdma()) {
        if (anchored_ && now - anchorAt_ >= static_tdma::kHoldUs) loseAnchor();
    } else
#endif
    if (anchored_ && now - anchorAt_ >= std::max(rescueUntilUs() + v10::kFrameUs, kBeaconAnchorLifetimeUs)) loseAnchor();
    if ((!boot_ || rotateBoot_) && now >= nextBootTry_) {
        nextBootTry_ = now + kBootRetryUs;
        const auto fresh = security_.newBoot(boot_);
        if (fresh) {
            boot_ = fresh;
            rotateBoot_ = false;
        } else log_.event("V11_SESSION", "boot_unavailable");
        now = clockAtLeast(now);
    }
    if (event.type == RadioEventType::RX_DONE) {
        receiveBeacon(event, now);
        now = clockAtLeast(now);
    }
    const auto periods = (now - (identity_.session ? anchorAt_ : startedAt_)) / v10::kFrameUs;
    telemetry_.beaconMissedPeriods = uint32_t(std::min<uint64_t>(periods, UINT32_MAX));
    if (anchored_ && now >= lastBeaconStart_) {
        const auto elapsed = now - lastBeaconStart_, frames = elapsed / v10::kFrameUs;
        const auto error = frames >= beacon_.frames ? driftUs(frames) : 0;
        const auto current = uint64_t(identity_.frame) + uint64_t(int64_t(elapsed) - error) / v10::kFrameUs;
#if ALORA_HAS_STATIC_TDMA
        if (staticTdma()) {
            const auto upcoming = uint64_t(identity_.frame) + (elapsed + kRetuneLeadUs) / v10::kFrameUs;
            if (upcoming <= UINT32_MAX && upcoming > clientPlannedFrame_ &&
                (phase_ != Phase::CLIENT_SLOT || now >= slotStart_ + kLaunchUs) && !radio_.transmitting())
                planClientFrame(uint32_t(upcoming), now);
        } else
#endif
        if (current <= UINT32_MAX && current != clientPlannedFrame_ && !radio_.transmitting()) {
            planClientFrame(uint32_t(current), now);
        }
    }
    if (clientOpenAt_ && now + kRetuneLeadUs + secure::cryptoTxBudgetUs >= clientOpenAt_) {
        clientOpenAt_ = 0;
        planOpen(dataFrame_, uint8_t(std::min<uint32_t>(dataFrame_ - identity_.frame, beacon_.frames)), now);
    }
    if (phase_ == Phase::CLIENT_SLOT) {
        if (now + kRetuneLeadUs >= slotStart_ && now < slotStart_ + kLaunchUs) prepareSf(slotSf(), now);
        if (now >= slotStart_ && (radioSf_ == slotSf() || now >= slotStart_ + kLaunchUs))
            launchData(clockAtLeast(now));
    } else prepareSf(kControlSf, now);
}
}
