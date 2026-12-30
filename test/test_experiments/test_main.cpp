// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// HOST_SM: production Gateway, Client, security and queue over the LinkPair radio.
#include <Arduino.h>
#include <unity.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <set>
#include "common/radio/airtime_accountant.h"
#include "common/protocol/span_schedule.h"
#include "app/record_filter.h"
#include "../support/link_pair.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;
using namespace adaptive_lora::test;

namespace {
constexpr uint16_t kClients = 10;
constexpr uint64_t kSecondUs = 1000000;
constexpr uint32_t kTickUs = 8000;
constexpr size_t kSampleBytes = 8;  // As in the mixed-reporting scheduler test.
constexpr uint32_t kSmokeFrames = 32;

enum class Fault { NONE, CONTROL_LOSS, DATA_LOSS, GATEWAY_RESET, CLIENT_RESET, TIMING, BLOCKAGE, LIMITED_AIRTIME };
struct Scenario {
    const char* name;
    Fault fault = Fault::NONE;
    uint32_t level = 0;  // Loss per mille or timing delay in microseconds.
};
constexpr Scenario kMixed{"mixed_reporting"};

struct Source {
    PayloadQueue queue;
    uint64_t periodUs = 0, firstGenerationUs = 0, nextUs = 0;
    std::set<uint32_t> accepted;  // Application observations, never used to suppress a delivery.
    uint64_t firstDeliveryUs = 0, resetUs = 0, recoveredUs = 0;
    uint64_t freshestUs = 0, ageSinceUs = 0, overUs = 0;
    double ageArea = 0;

    void advanceAge(uint64_t fromUs, uint64_t toUs) {
        const auto start = std::max(ageSinceUs, fromUs);
        if (toUs > start) {
            const double ageAtStart = double(start - freshestUs);
            ageArea += (ageAtStart + double(toUs - start) / 2) * double(toUs - start);
            const auto limit = std::max(start, freshestUs + 2 * periodUs);
            if (toUs > limit) overUs += toUs - limit;
        }
        ageSinceUs = toUs;
    }
};

struct TxAudit {
    AirtimeAccountant accountant;
    uint64_t frameTxUs = 0, measuredTxUs = 0;
    uint32_t frame = 0, boot = 0, dataAttempt = 0, retries = 0;
    unsigned reservation = 0;
};

struct Times {
    unsigned count = 0;
    double sum = 0, max = 0;

    void add(uint64_t us) {
        const double seconds = double(us) / kSecondUs;
        sum += seconds;
        max = std::max(max, seconds);
        ++count;
    }
    void print(const char* metric) const {
        if (count) std::printf(",%s_mean_s=%.6f,%s_max_s=%.6f", metric, sum / count, metric, max);
        else std::printf(",%s_mean_s=,%s_max_s=", metric, metric);
    }
};

// The loss draw names the lattice frame, receiving link and packet purpose.
// Neither another packet's loss nor the order a rule polls Clients consumes it.
uint32_t draw(uint32_t seed, uint32_t frame, size_t client, uint8_t purpose, uint32_t range) {
    soak::Rng rng((uint64_t(seed) << 32) | (uint64_t(frame) << 16) | (uint64_t(client) << 8) | purpose);
    return rng.below(range);
}

class Experiment {
public:
    Experiment(Scenario scenario, ScheduleMode rule, uint32_t seed, uint32_t frames, uint16_t clients = kClients)
        : scenario_(scenario), rule_(rule), seed_(seed), clients_(clients), endUs_(uint64_t(frames) * kAdaptivePeriodUs),
          warmupUs_(endUs_ / 4), net_(clients, receive, this, 0, nullptr, rule) {
        net_.tickUs = kTickUs;
        // Every link here is lossless at every SF, so it reports an SNR above
        // every floor, as an SX1262 reports it with each packet (ERR-121).
        net_.snrDb = 5.0f;
        soak::Rng phases(seed);
        for (uint16_t i = 0; i < clients_; ++i) {
            auto& s = sources_[i];
            s.periodUs = (i < 2 ? 30 : 300) * kSecondUs;
            s.firstGenerationUs = 20 * kSecondUs + phases.below(uint32_t(s.periodUs / 1000)) * 1000ull;
            s.nextUs = s.firstGenerationUs;
            startQueue(i);
        }
        for (size_t i = 0; i < net_.size(); ++i) configureBudget(i);
        net_.drop = [&](MessageType type, size_t from, size_t to, uint64_t at) { return drop(type, from, to, at); };
        if (scenario_.fault == Fault::TIMING) {
            const auto phase = draw(seed_, 0, 0, 0, 8);
            nextStallUs_ = kSlotGuardUs + (4 + phase) * uint64_t(kAdaptivePeriodUs);
            net_.delay = [this, phase](MessageType type, size_t to) -> uint64_t {
                if (type != MessageType::DATA || to != 0) return 0;
                const auto frame = get32(net_.history.back().bytes + 16);
                // Delay DATA on a different lattice point from the Beacon stall.
                return frame % 8 == (5 + phase) % 8 ? scenario_.level : 0;
            };
        }
    }

    void run(bool smoke) {
        while (net_.now < endUs_) {
            const uint64_t now = net_.now;
            if (now == endUs_ / 2) restart();
            if (now == nextStallUs_) {
                net_.gateway().pausedUntil = now + scenario_.level;
                nextStallUs_ += 8 * uint64_t(kAdaptivePeriodUs);
            }
            if (scenario_.fault == Fault::LIMITED_AIRTIME)
                for (size_t i = 0; i < net_.size(); ++i)
                    net_.node(i).radio.admitFrames = tx_[i].accountant.availableUs(now) >= reservationCeiling(i);
            for (uint16_t i = 0; i < clients_; ++i) generate(i, now);
            net_.tick();
            if (beaconDoneUs_ && now >= beaconDoneUs_) completeBeacon();
            while (packets_ != net_.history.size()) observeTx(now);  // Two Clients can choose one open slot.
        }
        for (size_t i = 0; i < net_.size(); ++i)
            TEST_ASSERT_EQUAL_UINT(0, net_.node(i).radio.contractViolations);
        if (smoke) {
            TEST_ASSERT_EQUAL_UINT_MESSAGE(0, duplicates_, "An application sample was delivered twice");
            for (uint16_t i = 0; i < clients_; ++i)
                TEST_ASSERT_FALSE_MESSAGE(sources_[i].accepted.empty(), "A Client never delivered");
            for (uint16_t i = 0; i < clients_; ++i)
                TEST_ASSERT_TRUE_MESSAGE(!sources_[i].resetUs || sources_[i].recoveredUs, "A Client did not return after a restart");
        } else {
            report();
        }
        if (scenario_.fault == Fault::LIMITED_AIRTIME)
            TEST_ASSERT_TRUE_MESSAGE(net_.gateway().link->telemetry().airtimeDeferrals > 0,
                                     "The bounded airtime smoke did not exercise admission refusal");
    }

private:
    void startQueue(uint16_t i) {
        QueueSettings settings;
        settings.policy = QueuePolicy::LATEST_VALUE;
        settings.capacity = 1;
        sources_[i].queue = PayloadQueue{};  // A board starts with a new queue. One in use refuses begin().
        // Each start names a new stream, as FirmwareRuntime does. With the old one new samples would count as repeats.
        TEST_ASSERT_TRUE(sources_[i].queue.begin(settings, kDefaultPayloadCeiling, ++stream_));
        net_.client(i).queue = &sources_[i].queue;
    }

    void generate(uint16_t i, uint64_t now) {
        auto& s = sources_[i];
        if (now < s.nextUs) return;
        uint8_t bytes[kSampleBytes]{};
        put16(bytes, registeredId(i, 1));
        put32(bytes + 2, uint32_t(s.nextUs / 1000));
        TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(s.queue.submit(bytes, sizeof(bytes), now)));
        generated_ += s.nextUs >= warmupUs_;
        s.nextUs += s.periodUs;
        net_.client(i).port->setNextSampleAt(s.nextUs);
    }

    static SinkResult receive(void* context, const PayloadDelivery& d) {
        auto& run = *static_cast<Experiment*>(context);
        TEST_ASSERT_EQUAL_UINT(kSampleBytes + kRecordHeaderBytes, d.size);
        // As RecordSink: a repeat of a record is acknowledged and does not reach the application again.
        const auto position = registryPosition(d.source, 1);
        run.lastTurn_[position] = run.turn_;  // A record in an open slot also ends the wait.
        const auto stream = get32(d.bytes);
        const auto number = get16(d.bytes + 4);
        if (run.filter_.check(position, stream, number) == RecordFilter::Verdict::DUPLICATE) {
            run.repeats_ += run.net_.now >= run.warmupUs_;
            return SinkResult::DUPLICATE;
        }
        run.filter_.accept(position, stream, number);
        const auto* sample = d.bytes + kRecordHeaderBytes;
        TEST_ASSERT_EQUAL_UINT16(d.source, get16(sample));
        TEST_ASSERT_TRUE(registeredClient(d.source, 1, run.clients_));
        auto& s = run.sources_[registryPosition(d.source, 1)];
        const uint64_t now = run.net_.now;
        const auto gen = get32(sample + 2);
        const uint64_t genUs = uint64_t(gen) * 1000;
        TEST_ASSERT_TRUE(genUs < s.nextUs && genUs >= s.firstGenerationUs && genUs <= now);
        TEST_ASSERT_EQUAL_UINT64(0, (genUs - s.firstGenerationUs) % s.periodUs);
        if (s.accepted.insert(gen).second) {
            if (!s.firstDeliveryUs) s.firstDeliveryUs = now;
            if (s.resetUs && !s.recoveredUs) s.recoveredUs = now;
            run.delivered_ += genUs >= run.warmupUs_;
            if (genUs > s.freshestUs) {
                s.advanceAge(run.warmupUs_, now);
                s.freshestUs = genUs;
            }
        } else {
            ++run.duplicates_;
            run.measuredDuplicates_ += now >= run.warmupUs_;
        }
        return SinkResult::ACCEPTED;
    }

    bool drop(MessageType type, size_t from, size_t to, uint64_t at) {
        const auto fault = scenario_.fault;
        if (fault == Fault::BLOCKAGE) {
            const auto start = endUs_ / 2;
            const bool blockedLink = from == 1 || to == 1 || from == 3 || to == 3;
            return blockedLink && at >= start && at < start + 10 * uint64_t(kAdaptivePeriodUs);
        }
        const bool control = type == MessageType::BEACON;
        if (!(fault == Fault::CONTROL_LOSS && control) && !(fault == Fault::DATA_LOSS && type == MessageType::DATA))
            return false;
        const auto* packet = net_.node(from).radio.lastTx.bytes;
        const auto frame = get32(packet + 16);
        const auto ordinal = type == MessageType::DATA ? tx_[from].dataAttempt : get16(packet + 20);
        const auto purpose = uint8_t(uint8_t(type) * 8u + ordinal);  // One group of draws per kind of event.
        return draw(seed_, frame, from ? from : to, purpose, 1000) < scenario_.level;
    }

    void restart() {
        if (scenario_.fault == Fault::GATEWAY_RESET) {
            resetNode(0);
            filter_.clear();
            beaconDoneUs_ = 0;
            for (uint16_t i = 0; i < clients_; ++i) sources_[i].resetUs = net_.now;
        }
        if (scenario_.fault == Fault::CLIENT_RESET) {
            // One fast and one slow Client. Each seed resets the same pair under both rules.
            const uint16_t fast = uint16_t(draw(seed_, 0, 0, 1, 2));
            const uint16_t slow = uint16_t(2 + draw(seed_, 0, 0, 2, clients_ - 2));
            for (auto i : {fast, slow}) {
                resetNode(i + 1);
                startQueue(i);  // Volatile sample and queue state are lost. Generation phases continue.
                sources_[i].resetUs = net_.now;
            }
        }
    }

    void resetNode(size_t i) {
        TEST_ASSERT_EQUAL_UINT(0, net_.node(i).radio.contractViolations);
        net_.restart(i);
        configureBudget(i);
        tx_[i].reservation = tx_[i].retries = 0;
    }

    uint64_t reservationCeiling(size_t sender) const {
        return sender == 0 ? airAtSf(kRadioPacketLimit, kControlSf) : clientFrameTxUs(kDefaultPayloadCeiling);
    }

    void configureBudget(size_t i) {
        auto rules = regulatory::accessRules(*regulatory::find(attenuatedSite().profile), i == 0);
        // Test-only cap for the smoke that exercises airtime deferrals at both roles.
        // One worst-case reservation per 60 s, including a full charge at boot.
        if (scenario_.fault == Fault::LIMITED_AIRTIME) rules.duty = {60 * kSecondUs, reservationCeiling(i)};
        tx_[i].accountant.configure(rules, net_.now);
    }

    void observeTx(uint64_t now) {
        const auto& packet = net_.history[packets_++];
        const auto sender = size_t(get16(packet.bytes + 8) - 1);
        TEST_ASSERT_TRUE(sender < net_.size());
        auto& tx = tx_[sender];
        const auto& radio = net_.node(sender).radio;
        const auto airUs = airAtSf(packet.length, radio.sf);
        TEST_ASSERT_TRUE(airUs > 0);
        const auto boot = get32(packet.bytes + 12), frame = get32(packet.bytes + 16);
        if (tx.frame != frame || tx.boot != boot || tx.reservation != radio.frameReservations) {
            TEST_ASSERT_TRUE_MESSAGE(tx.reservation < radio.frameReservations, "A TX had no frame reservation");
            tx.frame = frame;
            tx.boot = boot;
            tx.reservation = radio.frameReservations;
            tx.frameTxUs = tx.dataAttempt = 0;
        }
        tx.frameTxUs += airUs;
        TEST_ASSERT_TRUE_MESSAGE(tx.frameTxUs <= radio.lastReservedTxUs, "TX airtime exceeded the frame reservation");
        TEST_ASSERT_TRUE_MESSAGE(tx.accountant.admit(now, airUs), "An on-air packet exceeded the airtime budget");
        const auto done = now + airUs;
        for (unsigned rule = 0; rule < 2; ++rule)
            TEST_ASSERT_TRUE(tx.accountant.usedUs(rule, done) <= tx.accountant.limitUs(rule));

        if (now >= warmupUs_) tx.measuredTxUs += airUs;
        const auto type = MessageType(packet.bytes[3]);
        if (type == MessageType::DATA) {
            ++tx.dataAttempt;
            const auto retries = net_.node(sender).link->telemetry().retries;
            if (now >= warmupUs_) {
                ++dataTx_;
                retries_ += retries - tx.retries;
            }
            tx.retries = retries;
        }
        if (type == MessageType::BEACON) {
            TEST_ASSERT_TRUE(beacon_frame::v10::decode(packet.bytes + kHeaderSize, packet.bytes[26], beacon_));
            beaconBoot_ = boot;
            beaconDoneUs_ = done;
        }
    }

    void completeBeacon() {
        beaconDoneUs_ = 0;
        if (turnBoot_ != beaconBoot_) {
            turnBoot_ = beaconBoot_;
            turn_ = 0;
            lastTurn_.fill(0);
        }
        ++turn_;
        // Up to eight Clients: all that waited more than 16 Beacons fit in the next table.
        const auto bound = rule_ == ScheduleMode::ADAPTIVE ? span_schedule::kWaitBeacons + 2u : clients_;
        for (uint8_t i = 0; i < beacon_.n; ++i) {
            const auto pos = beacon_.entries[i].position;
            TEST_ASSERT_TRUE(pos < clients_);
            TEST_ASSERT_TRUE_MESSAGE(turn_ - lastTurn_[pos] <= bound, "A completed Beacon exceeded the revisit bound");
            lastTurn_[pos] = turn_;
        }
        for (uint16_t i = 0; i < clients_; ++i)
            TEST_ASSERT_TRUE_MESSAGE(turn_ - lastTurn_[i] < bound, "A position missed its bounded revisit");
    }

    void report() {
        Times first, recovery;
        double age = 0, over = 0;
        uint64_t clientTxUs = 0;
        const auto span = endUs_ - warmupUs_;
        for (uint16_t i = 0; i < clients_; ++i) {
            auto& s = sources_[i];
            s.advanceAge(warmupUs_, endUs_);
            age += s.ageArea / double(s.periodUs);
            over += double(s.overUs);
            if (s.firstDeliveryUs) first.add(s.firstDeliveryUs);
            if (s.recoveredUs) recovery.add(s.recoveredUs - s.resetUs);
            clientTxUs += tx_[i + 1].measuredTxUs;
        }
        std::printf("HOSTEXP,evidence=HOST_SM,scenario=%s,rule=%s,adr=%s,seed=%u,"
                    "app_delivery_ratio=%.6f,aoi_norm_mean=%.6f,time_over_2T=%.6f",
                    scenario_.name, scheduleModeName(rule_), "DATA_SNR", unsigned(seed_),
                    double(delivered_) / generated_, age / span / clients_, over / span / clients_);
        first.print("first_delivery");
        recovery.print("restart_recovery");
        std::printf(",data_tx=%u,retries=%u,gateway_tx_s=%.6f,client_tx_s_mean=%.6f,duplicates_at_app=%u,repeats=%u\n",
                    dataTx_, retries_, double(tx_[0].measuredTxUs) / kSecondUs,
                    double(clientTxUs) / kSecondUs / clients_, measuredDuplicates_, repeats_);
        std::fflush(stdout);
    }

    const Scenario scenario_;
    const ScheduleMode rule_;
    const uint32_t seed_;
    const uint16_t clients_;
    const uint64_t endUs_, warmupUs_;
    LinkPair net_;
    std::array<Source, kClients> sources_{};
    std::array<TxAudit, kClients + 1> tx_{};
    std::array<uint32_t, kClients> lastTurn_{};
    beacon_frame::v10::Beacon beacon_;
    uint64_t beaconDoneUs_ = 0, nextStallUs_ = UINT64_MAX;
    uint32_t beaconBoot_ = 0, turnBoot_ = 0, turn_ = 0;
    size_t packets_ = 0;
    RecordFilter filter_;
    uint32_t stream_ = 100;
    unsigned generated_ = 0, delivered_ = 0, duplicates_ = 0, measuredDuplicates_ = 0, repeats_ = 0, dataTx_ = 0, retries_ = 0;
};

constexpr ScheduleMode kRules[] = {ScheduleMode::ROTATION, ScheduleMode::ADAPTIVE};

#if !defined(ADAPTIVE_LORA_HOST_EXPERIMENTS) || !ADAPTIVE_LORA_HOST_EXPERIMENTS
void mixed_reporting_invariants() {
    for (auto rule : kRules) Experiment(kMixed, rule, 2000, kSmokeFrames).run(true);
}

void data_loss_invariants() {
    for (auto rule : kRules) Experiment({"data_loss_30", Fault::DATA_LOSS, 300}, rule, 2000, 2 * kSmokeFrames).run(true);
}

// Two boards restart at half time, and each delivers a new sample after it (ERR-303).
void client_restart_invariants() {
    for (auto rule : kRules) Experiment({"client_restarts", Fault::CLIENT_RESET}, rule, 2000, 2 * kSmokeFrames).run(true);
}

void bounded_airtime_invariants() {
    Experiment({"bounded_airtime", Fault::LIMITED_AIRTIME}, ScheduleMode::ADAPTIVE, 2000, kSmokeFrames, 2).run(true);
}
#else
constexpr uint32_t kFirstEvaluationSeed = 1000;
constexpr uint32_t kLastEvaluationSeed = 1009;
constexpr uint32_t kSeedOption = ADAPTIVE_LORA_HOST_EXPERIMENTS;
static_assert(kSeedOption == 1 || (kSeedOption >= kFirstEvaluationSeed && kSeedOption <= kLastEvaluationSeed),
              "ADAPTIVE_LORA_HOST_EXPERIMENTS must be 1 or a seed from 1000 to 1009");

void runPaired(Scenario scenario) {
    const uint32_t first = kSeedOption == 1 ? kFirstEvaluationSeed : kSeedOption;
    const uint32_t last = kSeedOption == 1 ? kLastEvaluationSeed : kSeedOption;
    for (uint32_t seed = first; seed <= last; ++seed)
        for (auto rule : kRules) Experiment(scenario, rule, seed, 160).run(false);
}

void mixed_reporting() { runPaired(kMixed); }
void control_loss() {
    runPaired({"control_loss_10", Fault::CONTROL_LOSS, 100});
    runPaired({"control_loss_30", Fault::CONTROL_LOSS, 300});
}
void data_loss() {
    runPaired({"data_loss_10", Fault::DATA_LOSS, 100});
    runPaired({"data_loss_30", Fault::DATA_LOSS, 300});
}
void restart_recovery() {
    runPaired({"gateway_restart", Fault::GATEWAY_RESET});
    runPaired({"client_restarts", Fault::CLIENT_RESET});
}
void timing_uncertainty() {
    runPaired({"timing_8ms", Fault::TIMING, 8000});
    runPaired({"timing_24ms", Fault::TIMING, 24000});
    runPaired({"timing_40ms", Fault::TIMING, 40000});
    runPaired({"timing_120ms", Fault::TIMING, 120000});
}
void temporary_blockage() { runPaired({"blockage_10_frames", Fault::BLOCKAGE}); }
#endif
}  // namespace

void setUp() { Serial.reset(); host_clock::set(0); }
void tearDown() {}

int main() {
    UNITY_BEGIN();
#if defined(ADAPTIVE_LORA_HOST_EXPERIMENTS) && ADAPTIVE_LORA_HOST_EXPERIMENTS
    RUN_TEST(mixed_reporting);
    RUN_TEST(control_loss);
    RUN_TEST(data_loss);
    RUN_TEST(restart_recovery);
    RUN_TEST(timing_uncertainty);
    RUN_TEST(temporary_blockage);
#else
    RUN_TEST(mixed_reporting_invariants);
    RUN_TEST(data_loss_invariants);
    RUN_TEST(client_restart_invariants);
    RUN_TEST(bounded_airtime_invariants);
#endif
    return UNITY_END();
}
