// SPDX-License-Identifier: GPL-3.0-only
#include "multiclient_link.h"
#include "payload_queue.h"
#include "common/radio/radio_hardware.h"
#include <algorithm>
#include <cmath>
#include <cinttypes>
#include <cstdio>
#include <esp_timer.h>

namespace adaptive_lora {
using namespace multiclient;
namespace bf = beacon_frame;
namespace ds = demand_schedule;
namespace {
constexpr uint32_t kRetuneRetryUs = 5000;
constexpr uint64_t kBootRetryUs = 1000000;
constexpr auto kLongestBeaconAirUs = bf::beaconAir(bf::kMaxSlots, bf::kMaxSlots, bf::kMaxEchoes);

regulatory::AccessRules gatewayRules(const DeviceConfig& config) {
    const auto* profile = regulatory::find(config.site.profile);
    return profile ? regulatory::accessRules(*profile, true) : regulatory::AccessRules{};
}

uint64_t initialBeaconGap(const regulatory::AccessRules& rules) {
    const auto spacing = [](const regulatory::AccessRule& rule) {
        return ds::Pacer::spacingFrames(kLongestBeaconAirUs, rule.windowUs, rule.limitUs, kTxTimeoutUs);
    };
    return kAdaptivePeriodUs * std::max(spacing(rules.duty), spacing(rules.dwell));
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
      ceiling_(payloadCeiling), adaptDataSf_(adaptDataSf), mode_(mode), gatewayRules_(gatewayRules(config)),
      initialBeaconGapUs_(initialBeaconGap(gatewayRules_)) {
    valid_ = !validateConfig(config) && registered && registered == security.population() &&
        registered <= kPopulationLimit && ceiling_ && ceiling_ <= kMaxData;
    if (config.role == DeviceRole::CLIENT) boot_ = security_.clientBoot();
}

MulticlientTelemetry MulticlientLink::telemetry() const {
    auto snapshot = telemetry_;
    snapshot.frame = identity_.frame;
    snapshot.session = identity_.session;
    snapshot.periodUs = kAdaptivePeriodUs;
    return snapshot;
}

uint64_t MulticlientLink::beaconPaceUs() const {
    // A lost Beacon looks like a slower Gateway. The profile limits the learned spacing.
    return std::max<uint64_t>(kAdaptivePeriodUs, beaconGapUs_ ? std::min(beaconGapUs_, initialBeaconGapUs_) : initialBeaconGapUs_);
}

bool MulticlientLink::beaconsMissing(uint64_t now, unsigned periods, uint64_t minimumUs) const {
    if (!started_) return false;  // The radio has not listened yet.
    const auto since = identity_.session ? anchorAt_ : startedAt_;
    return now >= since && now - since > std::max(minimumUs, periods * beaconPaceUs());
}

bool MulticlientLink::searchingForBeacon(uint64_t now) const {
    return !anchored_ || beaconsMissing(now, 2, 0);
}

bool MulticlientLink::idleForDelivery(uint64_t now) const {
    if (radio_.transmitting()) return false;
    // The record is read at the slot, so the queue may change until then.
    return phase_ == Phase::WAIT ||
        (phase_ == Phase::CLIENT_SLOT && now + kDeliveryWriteBudgetUs + kRetuneLeadUs <= slotStart_);
}

bool MulticlientLink::safeToRefreshDisplay(uint64_t now, uint32_t budget) const {
    if (!valid_ || radio_.transmitting()) return false;
    if (config_.role == DeviceRole::GATEWAY)
        return now >= quietStart_ && now < quietEnd_ && budget <= quietEnd_ - now;
    if (!anchored_) return phase_ == Phase::WAIT;
    if (now < quietStart_) return false;

    // A shorter Beacon may allow an earlier grid point than the observed pace.
    // Protect every possible receive window while the Client has an anchor.
    const auto elapsed = now - anchorStart_;
    const auto sinceGrid = elapsed % kAdaptivePeriodUs;
    const auto gridGap = elapsed - sinceGrid;
    if (gridGap && sinceGrid < beaconToleranceUs(gridGap) + kLongestBeaconAirUs) return false;
    return sinceGrid + budget + beaconToleranceUs(gridGap + kAdaptivePeriodUs) <= kAdaptivePeriodUs;
}

void MulticlientLink::radioRestarted() {
    radioSf_ = kBaseSf;
    retunePending_ = false;
    nextRetune_ = nextRx_ = 0;
    rxReady_ = false;
    if (config_.role == DeviceRole::CLIENT) loseAnchor();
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
    frame.scheduleVersion = bf::kScheduleVersion;
    return frame;
}

bool MulticlientLink::tx(uint64_t now, uint64_t start, const Frame& frame, const char* name,
                         const uint8_t* bytes, size_t length) {
    if (!radio_.healthy() || radio_.transmitting()) return false;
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
    log_.event(name, result, &frame, nullptr, code, airAtSf(length, radioSf_), radioSf_);
    return code == 0;
}

bool MulticlientLink::prepareSf(uint8_t sf, uint64_t now) {
    if (radioSf_ == sf) return true;
    if (radio_.transmitting() || now < nextRetune_) return false;
    const auto code = radio_.setSpreadingFactor(sf);
    radioSf_ = code ? 0 : sf;
    retunePending_ = !code;
    retuneStarted_ = now;
    if (!code) ++telemetry_.retunes;
    else {
        nextRetune_ = now + kRetuneRetryUs;
        ++telemetry_.radioErrors;
        log_.event("V8_RADIO", "retune_error", nullptr, nullptr, code);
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
        if (phase_ == Phase::DATA && radioSf_ == beacon_.entries[slot_].sf && clockAtLeast(now) <= slotStart_) rxReady_ = true;
        return;
    }
    nextRx_ = now + kRadioRecoveryUs;
    rxReady_ = false;
    ++telemetry_.radioErrors;
    log_.event("V8_RADIO", "rx_start_error", nullptr, nullptr, code);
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
        log_.event("V8_RADIO", "event_error", nullptr, &event, event.code);
    }
    if (config_.role == DeviceRole::GATEWAY) gateway(now, event);
    else client(now, event);
    armRx(clockAtLeast(now));
}

bool MulticlientLink::fitsGatewayAir(uint32_t air) const {
    return bf::airAllowed(gatewayRules_, air);
}

void MulticlientLink::startSession(uint64_t now) {
    if (now < nextBootTry_) return;
    nextBootTry_ = now + kBootRetryUs;
    const auto fresh = security_.newBoot(boot_);
    if (!fresh) {
        log_.event("V8_SESSION", "unavailable");
        return;
    }
    boot_ = fresh;
    identity_ = {boot_, 0};
    feedback_.count = 0;
    for (uint16_t p = 0; p < population_; ++p) {
        demand_[p] = {};
        peers_[p] = {};
    }
    turn_ = cursor_ = 0;
    nextFrame_ = 1;
    nextBeacon_ = clockAtLeast(now) + bf::kRestartHoldUs;
    quietStart_ = now;
    quietEnd_ = nextBeacon_ - bf::kPrepareUs - kRetuneLeadUs;
    char line[80];
    std::snprintf(line, sizeof(line), "event=V8_SESSION,result=started,session=%" PRIu32, boot_);
    log_.text(line);
}

void MulticlientLink::selectRoster(BeaconIdentity next) {
    beacon_.n = beacon_.e = 0;
    beacon_.periodUs = kAdaptivePeriodUs;
    const auto gap = next.frame - feedback_.frame;
    beacon_.m = gap && gap <= UINT8_MAX ? feedback_.count : 0;
    const uint8_t echoReserve = beacon_.m && feedback_.needsEcho ? 1 : 0;
    const auto largest = bf::slotUs({0, phy::maxDataSf, ceiling_});
    uint16_t worst = 0;
    // One echo can take its share of any frame, so the bound of the sweep counts it too.
    while (worst < bf::kMaxSlots && fitsGatewayAir(bf::beaconAir(worst + 1, bf::kMaxSlots, 1)) &&
           bf::calendarUs(bf::beaconAir(worst + 1, bf::kMaxSlots, 1), largest * (worst + 1)) <= kAdaptivePeriodUs) ++worst;
    worst = std::max<uint16_t>(1, worst);
    const auto sweep = sweep_ = uint16_t((population_ + worst - 1) / worst);

    uint8_t order[kPopulationLimit];
    if (mode_ == ScheduleMode::ADAPTIVE)
        ds::order(demand_, population_, next.frame, uint16_t(turn_ + 1), sweep, true, order);
    else
        for (uint16_t i = 0; i < population_; ++i) order[i] = uint8_t((i + cursor_) % population_);
    const auto hasPriority = [&](uint8_t p) {
        return ds::priority(demand_[p], next.frame, uint16_t(turn_ + 1), sweep, true).tier != 0;
    };
    uint32_t slots = 0;
    spare_ = true;
    for (uint16_t i = 0; i < population_; ++i) {
        const auto p = order[i];
        const bf::Entry entry{p, adaptDataSf_ ? ds::linkSf(peers_[p].link, demand_[p]) : kBaseSf, ceiling_};
        const auto air = bf::beaconAir(beacon_.n + 1, beacon_.m, echoReserve);
        const auto duration = bf::slotUs(entry);
        if (beacon_.n == bf::kMaxSlots || !fitsGatewayAir(air) ||
            bf::calendarUs(air, slots + duration) > kAdaptivePeriodUs) {
            if (mode_ == ScheduleMode::ROTATION) {
                spare_ = std::none_of(order + i, order + population_, hasPriority);
                break;
            }
            if (spare_ && hasPriority(p)) spare_ = false;
            continue;
        }
        beacon_.entries[beacon_.n++] = entry;
        slots += duration;
    }
}

void MulticlientLink::snapshotFeedback(BeaconIdentity next) {
    beacon_.ackBack = beacon_.m ? uint8_t(next.frame - feedback_.frame) : 0;
    beacon_.bitmap = beacon_.m ? feedback_.accepted : 0;
    uint8_t order[bf::kMaxSlots];
    uint8_t count = 0;
    for (uint8_t i = 0; i < beacon_.m; ++i)
        if (feedback_.needsEcho & bf::slotBit(i)) order[count++] = i;
    std::sort(order, order + count, [&](uint8_t a, uint8_t b) {
        const auto x = peers_[feedback_.positions[a]].lastEcho;
        const auto y = peers_[feedback_.positions[b]].lastEcho;
        return x == y ? a < b : x < y;
    });
    const auto slots = bf::slotsUs(beacon_);
    for (uint8_t i = 0; i < count; ++i) {
        const auto nextCount = beacon_.e + 1;
        const auto air = bf::beaconAir(beacon_.n, beacon_.m, nextCount);
        if (!bf::fits(beacon_.n, beacon_.m, nextCount) || !fitsGatewayAir(air) ||
            bf::calendarUs(air, slots) > kAdaptivePeriodUs) break;
        auto& echo = beacon_.echoes[beacon_.e++];
        echo.slot = order[i];
        std::memcpy(echo.tag, feedback_.tags[echo.slot], sizeof(echo.tag));
    }
}

void MulticlientLink::prepareBeacon(uint64_t now) {
    prepared_ = true;
    sealedLength_ = 0;
    if (!dutyPace_.ready(nextBeacon_ / kAdaptivePeriodUs) || !dwellPace_.ready(nextBeacon_ / kAdaptivePeriodUs)) {
        telemetry_.airtimeWaiting = true;
        ++telemetry_.airtimeDeferrals;
        return;
    }

    const BeaconIdentity next{boot_, uint32_t(nextFrame_)};
    const auto selectionAt = clockAtLeast(now);
    selectRoster(next);
    snapshotFeedback(next);
    measure(telemetry_.worstSelectionUs, selectionAt);
    if (!beacon_.n) return;
    const auto air = bf::beaconAir(beacon_.n, beacon_.m, beacon_.e);
    const auto start = clockAtLeast(now);
    if (start >= nextBeacon_ || nextBeacon_ - start < secure::signingBudgetUs + kRetuneLeadUs) {
        ++telemetry_.cryptoLate;
        return;
    }
    if (!radio_.reserveFrame(start, air, kAdaptivePeriodUs)) {
        if (!telemetry_.airtimeWaiting) log_.event("V8_BEACON_TX", "airtime_wait");
        telemetry_.airtimeWaiting = true;
        ++telemetry_.airtimeDeferrals;
        return;
    }
    if (!security_.sealBeacon(next, beacon_, sealedBeacon_, sealedLength_)) log_.event("V8_BEACON_TX", "seal_failed");
    measure(telemetry_.worstCryptoTxUs, start);
    if (clockAtLeast(start) >= nextBeacon_) {
        sealedLength_ = 0;
        ++telemetry_.cryptoLate;
    }
}

void MulticlientLink::beginData(uint64_t at) {
    ++turn_;
    if (beacon_.m) telemetry_.ack = {feedback_.frame, beacon_.bitmap, beacon_.m, beacon_.e};
    if (mode_ == ScheduleMode::ROTATION) cursor_ = (cursor_ + beacon_.n) % population_;
    for (uint8_t i = 0; i < beacon_.e; ++i)
        peers_[feedback_.positions[beacon_.echoes[i].slot]].lastEcho = identity_.frame;
    feedback_ = {};
    feedback_.frame = identity_.frame;
    feedback_.count = beacon_.n;
    for (uint8_t i = 0; i < beacon_.n; ++i) feedback_.positions[i] = beacon_.entries[i].position;
    phase_ = Phase::DATA;
    slot_ = 0;
    slotStart_ = at + bf::kVerifyGapUs;
    rxReady_ = answered_ = false;
    quietStart_ = slotStart_ + bf::slotsUs(beacon_);
}

void MulticlientLink::gateway(uint64_t now, const RadioEvent& event) {
    if (phase_ == Phase::BEACON_TX) {
        if (radio_.transmitting()) return;
        phase_ = Phase::WAIT;
        const auto at = event.completedAt(now);
        const auto air = bf::beaconAir(beacon_.n, beacon_.m, beacon_.e);
        if (event.type == RadioEventType::TX_DONE && receiveWindow(at, beaconLaunch_, air, kLaunchUs))
            beginData(at);
        else log_.event("V8_BEACON_TX", "completion_missing_or_late");
        return;
    }
    if (phase_ == Phase::DATA) {
        gatewaySlot(now, event);
        if (phase_ == Phase::DATA) return;
        now = clockAtLeast(now);
    }
    if (!boot_ || nextFrame_ > UINT32_MAX) {
        startSession(now);
        return;
    }
    prepareSf(kControlSf, now);
    if (now < nextBeacon_) {
        if (!prepared_ && nextBeacon_ - now <= bf::kPrepareUs + kRetuneLeadUs) prepareBeacon(now);
        return;
    }
    const auto start = nextBeacon_;
    const auto frame = nextFrame_;
    const auto elapsed = (now - start) / kAdaptivePeriodUs + 1;
    nextBeacon_ += elapsed * kAdaptivePeriodUs;
    nextFrame_ += elapsed;
    quietEnd_ = nextBeacon_ - bf::kPrepareUs - kRetuneLeadUs;
    const auto length = sealedLength_;
    sealedLength_ = 0;
    prepared_ = false;
    if (!length || radioSf_ != kControlSf || !launchWindow(now, start)) return;
    identity_ = {boot_, uint32_t(frame)};
    beaconLaunch_ = now;
    const auto header = logFrame(MessageType::BEACON, identity_, config_.nodeId, boot_);
    const bool waiting = telemetry_.airtimeWaiting;
    if (!tx(now, start, header, "V8_BEACON_TX", sealedBeacon_, length)) return;
    if (waiting) log_.event("V8_BEACON_TX", "airtime_resumed", &header);
    phase_ = Phase::BEACON_TX;
    beaconGapUs_ = lastBeaconStart_ ? start - lastBeaconStart_ : 0;
    lastBeaconStart_ = start;
    quietStart_ = start + bf::calendarUs(bf::beaconAir(beacon_.n, beacon_.m, beacon_.e), bf::slotsUs(beacon_)) -
        bf::kTailUs - bf::kPrepareUs;
    const auto charge = [&](ds::Pacer& pace, const regulatory::AccessRule& rule) {
        if (rule.active()) pace.sent(start / kAdaptivePeriodUs, bf::beaconAir(beacon_.n, beacon_.m, beacon_.e),
                                    rule.windowUs, rule.limitUs, kTxTimeoutUs);
    };
    charge(dutyPace_, gatewayRules_.duty);
    charge(dwellPace_, gatewayRules_.dwell);
}

void MulticlientLink::receiveData(const RadioEvent& event, uint64_t now) {
    const auto& entry = beacon_.entries[slot_];
    auto& peer = peers_[entry.position];
    DataIdentity data;
    const auto at = event.completedAt(now);
    if (radioSf_ != entry.sf || !security_.inspectData(event.bytes, event.length, data) ||
        data.beacon.frame != identity_.frame || data.source != registeredId(entry.position, config_.gatewayId) ||
        data.sf != entry.sf || data.slot != slot_ || data.size > entry.ceiling || !data.size ||
        !receiveWindow(at, slotStart_, bf::dataAir(data.size, data.sf))) {
        return;
    }
    if (answered_) {
        ++telemetry_.duplicates;
        return;
    }
    if (data.boot < peer.boot) {
        ++telemetry_.authDrops;
        return;
    }
    uint8_t bytes[64];
    const auto cryptoAt = clockAtLeast(now);
    const bool valid = security_.openData(event.bytes, event.length, data, bytes);
    measure(telemetry_.worstCryptoRxUs, cryptoAt);
    if (!valid) {
        ++telemetry_.authDrops;
        return;
    }
    ++telemetry_.authenticated;
    ++telemetry_.data;
    answered_ = true;
    observePeer(at, data.source, event);
    telemetry_.lastDataSf = data.sf;
    auto& demand = demand_[entry.position];
    const bool sameBoot = data.boot == peer.boot;
    if (!sameBoot) peer.lastEcho = 0;
    peer.boot = data.boot;
    if (adaptDataSf_ && event.metrics && std::isfinite(event.snr))
        ds::linkAnswer(peer.link, event.snr, data.sf, demand.duePolls, sameBoot, spare_);
    const auto sinkAt = clockAtLeast(now);
    const auto stage = payload_.deliver({data.source, data.boot, boot_, identity_.frame, data.slot, bytes, data.size});
    measure(telemetry_.worstSinkUs, sinkAt);
    // The Client keeps a refused record, so its next sample is ready now. An unconfirmed
    // Client waits longer after each try without an ACK. The time of its next DATA is unknown.
    const auto next = sinkAcknowledges(stage) ? data.next : data.confirmed ? uint8_t(1) : ds::kNoHint;
    ds::poll(demand, identity_.frame, turn_, true, true, next);
    slotLog_ = {event.metrics ? event.snr : NAN, 0, 0, next, data.confirmed, false};
    const auto stream = data.size >= kRecordHeaderBytes ? get32(bytes) : 0;
    const auto record = stream ? get16(bytes + 4) : uint16_t(0);
    if (sinkAcknowledges(stage)) {
        const auto bit = bf::slotBit(slot_);
        feedback_.accepted |= bit;
        if (!data.confirmed) {
            feedback_.needsEcho |= bit;
            std::memcpy(feedback_.tags[slot_], event.bytes + event.length - secure::tagBytes, bf::kTagEchoBytes);
        }
        // An application that stores a refused record later answers its repeat with DUPLICATE.
        // Every other DUPLICATE repeats a record that was counted before.
        const bool stored = stage == SinkResult::DUPLICATE && stream &&
            peer.refusedStream == stream && peer.refusedRecord == record;
        if (stage == SinkResult::DUPLICATE && !stored) ++telemetry_.recordDuplicates;
        else {
            slotLog_.fresh = true;
            slotLog_.stream = stream;
            slotLog_.record = record;
            ++telemetry_.accepted;
            if (stored || stage == SinkResult::PERSISTED) ++telemetry_.persisted;
            ds::sample(demand, identity_.frame, record, stream && peer.stream == stream);
            if (stream) peer.stream = stream;
            peer.refusedStream = 0;
        }
    } else {
        ++telemetry_.refused;
        peer.refusedStream = stream;
        peer.refusedRecord = record;
    }
    const auto header = logFrame(MessageType::DATA, identity_, data.source, data.boot, slot_);
    log_.event("V8_DATA_RX", sinkResultName(stage), &header, &event, 0, bf::dataAir(data.size, data.sf), data.sf);
}

// One line for each slot, also for a slot without DATA. "silent" means that the
// receiver was open on time. "not_heard" is a fault of this side and no sample.
// The line holds every input of the schedule, so a log can be replayed.
void MulticlientLink::logSlot(const char* outcome) {
    const auto& entry = beacon_.entries[slot_];
    char line[384];
    std::snprintf(line, sizeof(line), "event=V8_SLOT,session=%" PRIu32 ",frame_id=%" PRIu32 ",slot=%u,slots=%u,"
                  "source_id=%u,client_boot=%" PRIu32 ",sf=%u,outcome=%s,next=%u,spare=%u,sweep=%u,"
                  "snr=%.2f,confirmed=%u,fresh=%u,stream=%" PRIu32 ",record=%u",
                  identity_.session, identity_.frame, unsigned(slot_), unsigned(beacon_.n),
                  unsigned(registeredId(entry.position, config_.gatewayId)), peers_[entry.position].boot,
                  unsigned(entry.sf), outcome, unsigned(slotLog_.next), unsigned(spare_), unsigned(sweep_), slotLog_.snr,
                  unsigned(slotLog_.confirmed), unsigned(slotLog_.fresh), slotLog_.stream, unsigned(slotLog_.record));
    log_.text(line);
    slotLog_ = {};
}

void MulticlientLink::gatewaySlot(uint64_t now, const RadioEvent& event) {
    if (event.type == RadioEventType::RX_DONE) {
        receiveData(event, now);
        now = clockAtLeast(now);
    }
    // A receive that ended before the slot closed the receiver. It must be armed again on time.
    if (completedReceive(event) && event.completedAt(now) < slotStart_) rxReady_ = false;
    while (slot_ < beacon_.n) {
        const auto& entry = beacon_.entries[slot_];
        const auto advance = bf::slotUs(entry);
        const auto close = slotStart_ + bf::dataAir(entry.ceiling, entry.sf) + kLaunchUs;
        if (now < close && !answered_) {
            if (now + kRetuneLeadUs >= slotStart_) prepareSf(entry.sf, now);
            if (now <= slotStart_ && radioSf_ == entry.sf && radio_.receiving()) rxReady_ = true;
            return;
        }
        auto& demand = demand_[entry.position];
        // A completed receive stops RX before the loop sees it.
        const bool completedInSlot = completedReceive(event) && radio_.healthy() &&
            event.completedAt(now) >= slotStart_;
        const bool silent = !answered_ && rxReady_ && radioSf_ == entry.sf && (radio_.receiving() || completedInSlot);
        if (silent) ds::poll(demand, identity_.frame, turn_, false, true, 0);
        else demand.lastTurn = turn_;
        logSlot(answered_ ? "received" : silent ? "silent" : "not_heard");
        ++slot_;
        slotStart_ += advance;
        rxReady_ = answered_ = false;
    }
    phase_ = Phase::WAIT;
    reviewReachability();
}

void MulticlientLink::reviewReachability() {
    telemetry_.unreachableClients = telemetry_.firstUnreachable = 0;
    for (uint16_t p = 0; p < population_; ++p) {
        const auto& demand = demand_[p];
        if (demand.unanswered < kUnreachableTurns ||
            (demand.duePolls < kUnreachableTurns && !demand.silent())) continue;
        if (!telemetry_.unreachableClients) telemetry_.firstUnreachable = registeredId(p, config_.gatewayId);
        ++telemetry_.unreachableClients;
    }
}

void MulticlientLink::loseAnchor() {
    rotateBoot_ = rotateBoot_ || (anchored_ && boot_);
    anchored_ = confirmed_ = false;
    attempt_ = {};
    if (payload_.committed_) payload_.attemptEnded(PayloadResult::UNKNOWN);
    phase_ = Phase::WAIT;
}

void MulticlientLink::acceptFeedback(BeaconIdentity next, const bf::Beacon& feedback, const uint8_t* epoch) {
    if (!attempt_.slots || !payload_.pending_) return;
    const auto report = [&](const char* result) {
        const auto header = logFrame(MessageType::DATA, attempt_.data.beacon, config_.nodeId, boot_, attempt_.data.slot);
        log_.event("V8_ACK", result, &header, nullptr, 0, 0, attempt_.data.sf);
    };
    if (attempt_.acknowledged(next, feedback, boot_, payload_.revision_, epoch)) {
        if (!confirmed_) security_.confirmSession(next.session);
        confirmed_ = true;
        probes_ = 0;
        holdUntil_ = 0;
        ++telemetry_.accepted;
        telemetry_.confirmedDataSf = attempt_.data.sf;
        telemetry_.result = PayloadResult::ACCEPTED;
        payload_.finish(PayloadResult::ACCEPTED);
        report("accepted");
        attempt_ = {};
    } else if (next.frame > attempt_.data.beacon.frame && payload_.committed_) {
        const bool reportsMissing = feedback.ackBack && feedback.m == attempt_.slots &&
            next.frame - feedback.ackBack == attempt_.data.beacon.frame &&
            !(feedback.bitmap & bf::slotBit(attempt_.data.slot));
        telemetry_.result = reportsMissing ? PayloadResult::MISSING : PayloadResult::UNKNOWN;
        payload_.attemptEnded(telemetry_.result);
        report(reportsMissing ? "missing" : "unknown");
    }
}

void MulticlientLink::receiveBeacon(const RadioEvent& event, uint64_t now) {
    if (radioSf_ != kControlSf || event.length <= 3 || event.bytes[3] != uint8_t(MessageType::BEACON)) return;
    bf::Beacon incoming;
    BeaconIdentity next;
    if (!security_.inspectBeacon(event.bytes, event.length, next, incoming)) {
        ++telemetry_.authDrops;
        return;
    }
    for (uint8_t i = 0; i < incoming.n; ++i)
        if (incoming.entries[i].position >= population_ || incoming.entries[i].ceiling > ceiling_) return;
    const auto at = event.completedAt(now);
    const auto air = bf::beaconAir(incoming.n, incoming.m, incoming.e);
    if (at < air) return;
    const auto start = at - air;
    const auto previous = identity_;
    const bool sameSession = previous.session == next.session;
    bool continuous = anchored_ && sameSession;
    bool stale = next.session < security_.sessionFloor() || next.session < previous.session ||
        (sameSession && next.frame <= previous.frame);
    uint64_t reference = start;
    if (continuous) {
        if (!stale) {
            const auto gap = uint64_t(next.frame - previous.frame) * kAdaptivePeriodUs;
            const auto expected = anchorStart_ + gap;
            const auto tolerance = beaconToleranceUs(gap);
            // Launch jitter is allowed in this frame but cannot move the grid forward.
            reference = std::min(start, expected + tolerance - kBeaconToleranceUs);
            if (start > expected + tolerance) stale = true;
            else if (start + tolerance < expected) {
                // An unconfirmed anchor may have been a delayed copy. Use the
                // earlier live Beacon as a new reference before any DATA.
                if (confirmed_) stale = true;
                else continuous = false;
            }
        }
    } else if (anchored_ && confirmed_ && start < lastBeaconStart_ + kAdaptivePeriodUs) stale = true;
    if (stale) {
        ++telemetry_.staleBeacons;
        return;
    }
    uint8_t epoch[secure::epochBytes];
    const auto cryptoAt = clockAtLeast(now);
    const bool verified = security_.verifyBeacon(event.bytes, event.length, epoch);
    measure(telemetry_.worstCryptoRxUs, cryptoAt);
    if (!verified || (sameSession && !security_.sameEpoch(epoch))) {
        ++telemetry_.authDrops;
        return;
    }
    ++telemetry_.authenticated;
    if (incoming.m) telemetry_.ack = {next.frame - incoming.ackBack, incoming.bitmap, incoming.m, incoming.e};
    if (continuous) acceptFeedback(next, incoming, epoch);
    else if (anchored_) loseAnchor();
    security_.acceptEpoch(epoch);
    anchored_ = true;
    identity_ = next;
    anchorStart_ = continuous ? reference : start;
    anchorAt_ = at;
    beaconGapUs_ = continuous && start > lastBeaconStart_ ? start - lastBeaconStart_ : 0;
    lastBeaconStart_ = start;
    observePeer(at, config_.gatewayId, event);
    quietStart_ = at + bf::kVerifyGapUs + bf::slotsUs(incoming);
    phase_ = Phase::WAIT;
    const auto header = logFrame(MessageType::BEACON, next, config_.gatewayId, next.session);
    log_.event("V8_BEACON_RX", continuous ? "accepted" : "anchor_only", &header, &event, 0, air, kControlSf);
    if (!continuous) return;
    auto slotAt = at + bf::kVerifyGapUs;
    const auto position = registryPosition(config_.nodeId, config_.gatewayId);
    for (uint8_t i = 0; i < incoming.n; ++i) {
        if (incoming.entries[i].position == position) {
            beacon_ = incoming;
            slot_ = i;
            slotStart_ = slotAt;
            phase_ = Phase::CLIENT_SLOT;
            return;
        }
        slotAt += bf::slotUs(incoming.entries[i]);
    }
    telemetry_.clientIssue = payload_.pending_ ? ClientScheduleIssue::GROUP_WAIT : ClientScheduleIssue::NONE;
}

void MulticlientLink::launchData(uint64_t now) {
    phase_ = Phase::WAIT;
    if (!payload_.pending_) return;
    const auto& entry = beacon_.entries[slot_];
    if (!launchWindow(now, slotStart_) || radioSf_ != entry.sf || !boot_ || rotateBoot_) {
        telemetry_.clientIssue = ClientScheduleIssue::NO_DATA_TX;
        return;
    }
    if (!confirmed_ && now < holdUntil_) {
        telemetry_.clientIssue = ClientScheduleIssue::SESSION_HOLD;
        return;
    }
    if (!payload_.size_ || payload_.size_ > entry.ceiling) {
        payload_.finish(PayloadResult::NOT_ADMITTED);
        telemetry_.result = PayloadResult::NOT_ADMITTED;
        return;
    }
    const auto air = bf::dataAir(payload_.size_, entry.sf);
    const auto header = logFrame(MessageType::DATA, identity_, config_.nodeId, boot_, slot_);
    if (!radio_.reserveFrame(now, air, bf::slotUs(entry))) {
        ++telemetry_.airtimeDeferrals;
        telemetry_.airtimeWaiting = true;
        telemetry_.clientIssue = ClientScheduleIssue::AIRTIME_WAIT;
        log_.event("V8_DATA_TX", "airtime_wait", &header, nullptr, 0, air, entry.sf, identity_.session);
        return;
    }
    const auto cryptoAt = clockAtLeast(now);
    const DataIdentity data{identity_, boot_, config_.nodeId, slot_, entry.sf, payload_.size_,
                            payload_.hint(lastBeaconStart_), confirmed_};
    uint8_t bytes[bf::kDataOverhead + 64];
    size_t length;
    if (!security_.sealData(data, payload_.bytes_, bytes, length)) {
        log_.event("V8_DATA_TX", "seal_failed", &header);
        return;
    }
    measure(telemetry_.worstCryptoTxUs, cryptoAt);
    now = clockAtLeast(now);
    if (!launchWindow(now, slotStart_)) {
        ++telemetry_.cryptoLate;
        log_.event("V8_DATA_TX", "security_launch_late", &header);
        return;
    }
    if (!tx(now, slotStart_, header, "V8_DATA_TX", bytes, length)) {
        telemetry_.clientIssue = ClientScheduleIssue::NO_DATA_TX;
        return;
    }
    if (attempt_.slots && attempt_.record == payload_.revision_) ++telemetry_.retries;
    attempt_ = {data, payload_.revision_, beacon_.n, {}, {}};
    std::memcpy(attempt_.epoch, security_.epoch(), sizeof(attempt_.epoch));
    std::memcpy(attempt_.tag, bytes + length - secure::tagBytes, sizeof(attempt_.tag));
    payload_.committed_ = true;
    telemetry_.lastDataSf = entry.sf;
    telemetry_.clientIssue = ClientScheduleIssue::NONE;
    ++telemetry_.data;
    if (!confirmed_) {
        const auto shift = std::min(probes_, kCandidateBackoffShift);
        holdUntil_ = now + (uint64_t(kAdaptivePeriodUs) << shift) - kAdaptivePeriodUs / 2;
        if (probes_ != UINT8_MAX) ++probes_;
    }
}

void MulticlientLink::client(uint64_t now, const RadioEvent& event) {
    if (anchored_ && now - anchorAt_ >= kBeaconAnchorLifetimeUs) loseAnchor();
    if ((!boot_ || rotateBoot_) && now >= nextBootTry_) {
        nextBootTry_ = now + kBootRetryUs;
        const auto fresh = security_.newBoot(boot_);
        if (fresh) {
            boot_ = fresh;
            rotateBoot_ = false;
        } else log_.event("V8_SESSION", "boot_unavailable");
        now = clockAtLeast(now);
    }
    if (event.type == RadioEventType::RX_DONE) {
        receiveBeacon(event, now);
        return;
    }
    const auto periods = (now - (identity_.session ? anchorAt_ : startedAt_)) / kAdaptivePeriodUs;
    telemetry_.beaconMissedPeriods = uint32_t(std::min<uint64_t>(periods, UINT32_MAX));
    if (phase_ == Phase::CLIENT_SLOT) {
        if (!payload_.pending_ && now >= slotStart_) {
            phase_ = Phase::WAIT;
            return;
        }
        if (payload_.pending_ && now + kRetuneLeadUs >= slotStart_ && now < slotStart_ + kLaunchUs)
            prepareSf(beacon_.entries[slot_].sf, now);
        if (now >= slotStart_ && (radioSf_ == beacon_.entries[slot_].sf || now >= slotStart_ + kLaunchUs))
            launchData(clockAtLeast(now));
    } else prepareSf(kControlSf, now);
}
}
