// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// The complete FirmwareRuntime of one Gateway and several Clients over a modeled channel. Each board has its
// own clock, flash and radio. The tests check what the protocol promises between boards: each record arrives
// once, scheduled packets never overlap, no board exceeds its airtime limit and no nonce repeats. The channel
// is a model, never RF evidence.
#include <Arduino.h>
#include <esp_system.h>
#include <unity.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <vector>
#include "app/firmware_runtime.h"
#include "app/static_tdma.h"
#include "app/record_filter.h"
#include "../support/fault_storage.h"
#include "../support/soak_network.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;
using namespace adaptive_lora::test;
namespace v10 = adaptive_lora::beacon_frame::v10;

namespace adaptive_lora {
struct PayloadPortTestAccess {
    static bool waits(const PayloadPort& port) { return port.pending_ && !port.committed_; }
    static bool sent(const PayloadPort& port) { return port.pending_ && port.committed_; }
    static unsigned stored(const PayloadPort& port) { return port.queue_->depth(); }
#if ADAPTIVE_LORA_STATIC_TDMA
    static PayloadQueue& queue(PayloadPort& port) { return *port.queue_; }
    static auto candidate(PayloadPort& port) { return port.candidate(); }
    static void start(PayloadPort& port, uint32_t token) { port.startAttempt(token); }
#endif
};
struct MulticlientLinkTestAccess {
    static const beacon_frame::v10::Rest& rest(const MulticlientLink& link) { return link.rest_; }
#if ADAPTIVE_LORA_STATIC_TDMA
    static void finish(MulticlientLink& link, uint32_t token) { link.finishStaticAttempt(token); }
#endif
    static void checkStaticLaunch(MulticlientLink& link, uint64_t now, uint32_t frame, uint8_t position) {
        TEST_ASSERT_TRUE(link.anchored_);
        TEST_ASSERT_TRUE(now - link.anchorAt_ < static_tdma::kHoldUs);
        const static_tdma::Slot duplicated[]{{position, 0}, {position, 500000}};
        const auto once = static_tdma::slots(frame);
        TEST_ASSERT_FALSE(link.staticSendAllowed(now, once));  // The actual launch consumed this frame.
        const auto previous = link.clientSentFrame_;
        link.clientSentFrame_ = frame - 1;
        TEST_ASSERT_TRUE(link.staticSendAllowed(now, once));
        TEST_ASSERT_FALSE(link.staticSendAllowed(now, {duplicated, duplicated + 2}));
        link.clientSentFrame_ = previous;
    }
};
struct FirmwareRuntimeTestAccess {
    static auto& link(FirmwareRuntime& runtime) { return runtime.link_; }
    static const auto& link(const FirmwareRuntime& runtime) { return runtime.link_; }
    static const PayloadPort& port(const FirmwareRuntime& runtime) { return runtime.payload_; }
#if ADAPTIVE_LORA_STATIC_TDMA
    static PayloadPort& port(FirmwareRuntime& runtime) { return runtime.payload_; }
#endif
    static uint32_t generation(const FirmwareRuntime& runtime) { return runtime.security_.generationTag(); }
};
}  // namespace adaptive_lora

namespace {
constexpr uint64_t kSecond = 1000000;
constexpr uint32_t kTick = 4000;
constexpr bool repeatedStaticSlotPassesValidation() {
    static_tdma::Slot changed[std::size(static_tdma::kSlots)]{};
    for (unsigned n = 0; n < std::size(changed); ++n) changed[n] = static_tdma::kSlots[n];
    for (unsigned f = 0; f < static_tdma::kCycleFrames; ++f) {
        const auto start = static_tdma::kFrameStarts[f], end = static_tdma::kFrameStarts[f + 1];
        for (unsigned n = start + 1; n < end; ++n) {
            auto& second = changed[n];
            const auto first = changed[n - 1].position;
            if (static_tdma::kClients[first].sf > static_tdma::kClients[second.position].sf) continue;
            second.position = first;  // The length can only shrink, and every Client has other slots.
            return static_tdma::validSlots(changed, static_tdma::kFrameStarts, static_tdma::kCycleFrames);
        }
    }
    return true;  // The example fixture must exercise the refusal.
}
static_assert(!repeatedStaticSlotPassesValidation());

struct Settings {
    uint16_t registered = 2, live = 2;  // Clients in the registry and Clients that exist.
    uint32_t seconds = 3600, warmup = 600;
    std::vector<uint32_t> periods{60};  // Report period in seconds, repeated over the Clients.
    double beaconLoss = 0, dataLoss = 0;
    double driftPpm = 0;                // The Clients alternate between + and - this value.
    float snr = 6;
    uint64_t seed = 1;
    std::vector<std::pair<uint32_t, uint16_t>> resets;  // Second and board, 0 is the Gateway.
    std::vector<uint32_t> randomPeriods;    // Mean of random intervals for the last Clients, which announce nothing.
    std::function<void(DeviceConfig&, size_t)> configure;
    std::vector<std::array<uint32_t, 3>> deaf;  // Board, first and last second in which it hears no Beacon.
    int silentTx = -1;                  // From silentAt on no TX of this board completes, until its radio starts again.
    uint32_t silentAt = 0;
    bool deadTx = false;                // No restart of the radio brings that transmitter back.
    int stalled = -1;                   // The receiver of this board stops at stallAt until the radio starts again.
    uint32_t stallAt = 0;
    unsigned idleTicks = 1;             // A Client whose radio reports nothing runs its loop once in so many ticks.
    bool duty = true;                   // 1 % for each board, else no limit.
    uint32_t floorFailsUntil = 0;       // Client 1 cannot write its session floor to NVS before this second.
    uint32_t flashDeadFrom = 0, flashDeadUntil = 0;  // Seconds in which no write or erase of the queue store of Client 1 works.
    bool synthetic = false;             // The sampler of the firmware makes the samples.
    uint32_t startMs = 0;               // The Clients start in the first 3 s after this.
    bool hold = true;  // A refused sample may still use a slot: holdSample() and not skipSample().
    bool oldSessions = false;           // Packets of two sessions may meet after a restart of the Gateway.
    bool durable = false;               // The factory default keeps every record in flash. Else the newest ones in RAM.
    unsigned sampleLimit = 0;
    std::vector<double> first;          // Second of the first sample of each Client.
    // Takes the place of both losses: sender, receiver, start and end of the packet, its SF and its length. It gives the SNR,
    // and returns whether the packet is lost.
    std::function<bool(size_t, size_t, uint64_t, uint64_t, uint8_t, size_t, float&)> channel;
};

struct Radio final : RadioHardware {
    uint8_t sf = phy::dataSf;
    bool rx = false, tx = false, fresh = false;
    uint64_t rxSince = 0, txStart = 0, txEnd = 0, irqAt = 0;
    uint32_t flags = 0;
    uint8_t in[kRadioPacketLimit]{}, out[kRadioPacketLimit]{};
    size_t inLength = 0, outLength = 0;
    float snr = 0;
    bool stalled = false, silentTx = false, deadTx = false;

    static uint64_t now() { return uint64_t(esp_timer_get_time()); }
    int16_t begin(const phy::RfSettings&) override {
        const bool dead = deadTx;
        *this = Radio{};
        silentTx = deadTx = dead;
        return 0;
    }
    int16_t explicitHeader() override { return 0; }
    int16_t setCRC(uint8_t) override { return 0; }
    void enableDio1() override {}
    void clearIrqSignal() override { irqAt = 0; }
    bool irqSignalled() override { return flags; }
    bool takeIrqTimestampUs(uint64_t& at) override {
        if (!irqAt) return false;
        at = irqAt;
        irqAt = 0;
        return true;
    }
    int16_t standby() override { rx = tx = false; return 0; }
    int16_t startReceive() override { rx = true; flags = 0; rxSince = now(); return 0; }
    int16_t startTransmit(const uint8_t* bytes, size_t length, uint64_t) override {
        std::memcpy(out, bytes, length);
        outLength = length;
        tx = true;
        fresh = !silentTx;
        rx = false;
        flags = 0;
        txStart = now();
        txEnd = txStart + airAtSf(length, sf);
        return 0;
    }
    int16_t finishTransmit() override { flags = 0; tx = false; return 0; }
    int16_t finishReceive() override { flags = 0; return 0; }
    uint32_t getIrqFlags() override { return flags; }
    size_t getPacketLength() override { return inLength; }
    int16_t readData(uint8_t* bytes, size_t length) override { std::memcpy(bytes, in, length); return 0; }
    float getRSSI() override { return -90; }
    float getSNR() override { return snr; }
    uint32_t getTimeOnAir(size_t length) override { return airAtSf(length, sf); }
    int16_t setSpreadingFactor(uint8_t value) override { sf = value; return 0; }
};

// NVS of one board. It survives a reset.
struct Nvs final : ConfigStorage {
    uint8_t record[kConfigBlobSize]{};
    std::unique_ptr<soak::Credentials> credentials;
    bool secret = false;
    bool floorFails = false;
    std::vector<uint64_t> floorTries;  // Board clock.

    void provision(const DeviceConfig& config, uint16_t registered) {
        TEST_ASSERT_TRUE(encodeConfig(config, record, sizeof(record)));
        uint8_t profile[kNetworkProfileDigestBytes];
        TEST_ASSERT_TRUE(networkProfileDigest(config, profile));
        credentials.reset(new soak::Credentials(config, registered, profile));
    }
    bool begin(const char* name, bool readOnly) override {
        secret = !std::strcmp(name, "alora_sec") || !std::strcmp(name, "alora_ses");
        return secret ? credentials->begin(name, readOnly) : !std::strcmp(name, "alora_v7cfg");
    }
    size_t getBytesLength(const char* key) override {
        return secret ? credentials->getBytesLength(key) : sizeof(record);
    }
    size_t getBytes(const char* key, void* out, size_t capacity) override {
        if (secret) return credentials->getBytes(key, out, capacity);
        if (capacity < sizeof(record)) return 0;
        std::memcpy(out, record, sizeof(record));
        return sizeof(record);
    }
    size_t putBytes(const char* key, const void* bytes, size_t length) override {
        if (secret && !std::strcmp(key, "floor")) {
            floorTries.push_back(uint64_t(esp_timer_get_time()));
            if (floorFails) return 0;
        }
        return secret ? credentials->putBytes(key, bytes, length) : 0;
    }
    void end() override {
        if (secret) credentials->end();
        secret = false;
    }
};

struct Board {
    Nvs nvs;
    MemoryDeliveryFlash flash;
    std::unique_ptr<FlashRecordStore> store;
    Radio radio;
    std::unique_ptr<FirmwareRuntime> runtime;
    uint64_t bootAt = 0;
    double rate = 1;  // Seconds of this clock in one real second.
    bool heldWaits = false, heldLast = false;  // Before the next DATA, and in the last DATA.
    unsigned heldWaited = 0;                   // DATA in a row that passed over a waiting held sample.

    uint64_t local(uint64_t t) const { return uint64_t(double(t - bootAt) * rate); }
    uint64_t real(uint64_t at) const { return bootAt + uint64_t(double(at) / rate); }
};

struct Source {
    uint64_t period = 0, next = 0, newest = 0, since = 0;
    double area = 0;
    unsigned generated = 0;
    bool random = false;
    std::set<uint32_t> delivered, accepted;  // Accepted: stored in the queue.
};

// What happened to one Client from the end of the warm-up on. Slots are those of the table.
struct Census {
    unsigned heard = 0, usable = 0, slots = 0, slotsHeard = 0;  // Beacons at the radio, and those that the link took.
    unsigned table = 0, open = 0, rescue = 0, collided = 0, lost = 0, received = 0, acks = 0, restarts = 0;
};

class Bench {
public:
    explicit Bench(const Settings& settings) : s_(settings), rng_(settings.seed), sink_(1, store, this) {
        soak::Rng phase(settings.seed + 77);
        for (uint16_t i = 0; i <= s_.live; ++i) {
            boards_.emplace_back(new Board);
            auto& board = *boards_.back();
            DeviceConfig config;
            config.role = i ? DeviceRole::CLIENT : DeviceRole::GATEWAY;
            config.nodeId = uint16_t(i + 1);
            config.rf.frequencyKhz = 921500;
            config.rf.txPowerDbm = -9;
            config.payloadCeiling = 32;
            config.workload = i && s_.synthetic ? Workload::SYNTHETIC : Workload::APPLICATION;
            if (s_.synthetic) config.helloIntervalMs = s_.periods[0] * 1000;
            config.site = attenuatedSite();
            if (s_.duty) {
                config.site = {regulatory::ProfileId::ID_920_923, 1, 30, 0, false};
                config.site.revision = regulatory::find(config.site.profile)->revision;
            } else config.rf.frequencyKhz = 915000;
            if constexpr (kScheduleMode == ScheduleMode::STATIC_TDMA)
                if (i) config.helloIntervalMs = s_.periods[(i - 1u) % s_.periods.size()] * 1000;
            if (s_.configure) s_.configure(config, i);
            board.nvs.provision(config, s_.registered);
            if (i) board.rate = 1 + (i % 2 ? 1 : -1) * s_.driftPpm * 1e-6;
            boot(i, i ? 1000ull * (s_.startMs + (s_.synthetic ? 0 : phase.below(3000))) : 0);
            if (!i) continue;
            auto& source = sources_[i];
            source.period = s_.periods[(i - 1u) % s_.periods.size()] * kSecond;
            if (i + s_.randomPeriods.size() > s_.live) {
                source.random = true;
                source.period = s_.randomPeriods[i + s_.randomPeriods.size() - s_.live - 1] * kSecond;
            }
            source.next = 20 * kSecond + 1000ull * phase.below(uint32_t(source.period / 1000));
            if (!s_.first.empty()) source.next = uint64_t(s_.first[i - 1u] * 1000) * 1000;
        }
    }

    void run() {
        const uint64_t end = s_.seconds * kSecond;
        size_t reset = 0;
        for (uint64_t t = kTick; t < end; t += kTick) {
            now_ = t;
            if (reset < s_.resets.size() && t >= s_.resets[reset].first * kSecond) boot(s_.resets[reset++].second, t);
            if (s_.silentTx >= 0 && t == s_.silentAt * kSecond) {
                auto& radio = boards_[size_t(s_.silentTx)]->radio;
                radio.silentTx = true;
                radio.deadTx = s_.deadTx;
            }
            boards_[1]->flash.dead = t >= s_.flashDeadFrom * kSecond && t < s_.flashDeadUntil * kSecond ? ~uint64_t{0} : 0;
            boards_[1]->nvs.floorFails = t < s_.floorFailsUntil * kSecond;
            if (s_.stalled >= 0 && t == s_.stallAt * kSecond) boards_[size_t(s_.stalled)]->radio.stalled = true;
            for (uint16_t i = 1; i <= s_.live && !s_.synthetic; ++i) generate(i, t);
            for (size_t i = 0; i < boards_.size(); ++i) {
                auto& board = *boards_[i];
                if (t < board.bootAt) continue;
                if (i && !board.radio.flags && (t / kTick + i) % s_.idleTicks) continue;
                enter(board, t);
                board.runtime->loop();
                if (i) countClient(uint16_t(i));
                if (s_.deadTx && int(i) == s_.silentTx && board.runtime->nodeState() != NodeState::RADIO_DEGRADED) notDegradedAt = t;
                scanLog(Serial.output, i);
            }
            for (size_t i = 0; i < boards_.size(); ++i) {
                auto& radio = boards_[i]->radio;
                if (radio.fresh) launch(i);
                if (i) boards_[i]->heldWaits = PayloadPortTestAccess::waits(FirmwareRuntimeTestAccess::port(*boards_[i]->runtime));
            }
            finishAir(t);
        }
        for (auto& entry : sources_) advanceAge(entry.second, end);
    }

    // What the board answers to the console command "status".
    std::string status(size_t board) {
        std::string answer;
        for (unsigned i = 0; i < 40; ++i) {
            now_ += kTick;
            enter(*boards_[board], now_);
            if (!i) TEST_ASSERT_TRUE(Serial.inject("status\n", 7));
            boards_[board]->runtime->loop();
            answer += Serial.output;
        }
        return answer;
    }
    // Every record that a Client accepted is at the application or in its flash. Gives the number in flash alone.
    unsigned checkRecords() {
        unsigned waiting = 0;
        for (uint16_t i = 1; i <= s_.live; ++i) {
            FlashRecordStore store(boards_[i]->flash);
            const auto& config = FirmwareRuntimeTestAccess::generation(*boards_[i]->runtime);
            TEST_ASSERT_TRUE(store.begin(1, uint16_t(i + 1), 1, config));
            StoredRecord records[kPayloadQueueDepth];
            const auto count = store.load(records, kPayloadQueueDepth);
            std::set<uint32_t> stored;
            for (size_t k = 0; k < count; ++k) stored.insert(get32(records[k].bytes + kRecordHeaderBytes + 2));
            for (const auto made : sources_[i].accepted) {
                if (seen_[i].count(made)) continue;
                char text[96];
                std::snprintf(text, sizeof(text), "Record lost: Client %u, sample of %u ms, seed %u", unsigned(i), unsigned(made), unsigned(s_.seed));
                TEST_ASSERT_TRUE_MESSAGE(stored.count(made), text);
                ++waiting;
            }
        }
        return waiting;
    }
    const Census& census(size_t client) const { return census_.at(client); }
    double age(uint16_t client) const {
        const auto& source = sources_.at(client);
        return source.area / double(source.period) / double((s_.seconds - s_.warmup) * kSecond);
    }
    // Times at which records of this Client came to the application, and at which it heard an ACK.
    const std::vector<uint64_t>& arrivals(uint16_t client) { return arrivals_[client]; }
    const std::vector<uint64_t>& acks(uint16_t client) { return acks_[client]; }
    const Nvs& nvs(size_t board) const { return boards_[board]->nvs; }
    uint32_t recordDuplicates() const { return sink_.counters().duplicates; }
    bool linked(size_t board) const { return FirmwareRuntimeTestAccess::link(*boards_[board]->runtime).has_value(); }
    const auto& packets(size_t board) const { return airtime_.at(board); }
    unsigned stored(size_t board) const { return PayloadPortTestAccess::stored(FirmwareRuntimeTestAccess::port(*boards_[board]->runtime)); }
#if ADAPTIVE_LORA_STATIC_TDMA
    FirmwareRuntime& runtime(size_t board) { return *boards_[board]->runtime; }
#endif

    double age() const {  // Mean over the Clients of the age in report periods.
        double sum = 0;
        for (const auto& entry : sources_)
            sum += entry.second.area / double(entry.second.period) / double((s_.seconds - s_.warmup) * kSecond);
        return sum / sources_.size();
    }
    double delivery() const {
        double sum = 0;
        for (const auto& entry : sources_) sum += double(entry.second.delivered.size()) / entry.second.generated;
        return sum / sources_.size();
    }
    double busiestHour(size_t board) const {
        std::deque<std::pair<uint64_t, uint32_t>> hour;
        uint64_t sum = 0, most = 0;
        for (const auto& packet : airtime_.at(board)) {
            hour.push_back(packet);
            sum += packet.second;
            while (packet.first - hour.front().first >= 3600 * kSecond) {
                sum -= hour.front().second;
                hour.pop_front();
            }
            most = std::max(most, sum);
        }
        return double(most) / kSecond;
    }
    void report(const char* name) const {
        std::printf("VIRTUAL_BENCH,evidence=HOST_SM,name=%s,registered=%u,live=%u,seconds=%lu,seed=%llu,age=%.4f,delivery=%.4f,"
                    "refused=%u,beacons=%u,first_lists=%u,turn_lists=%u,rescues=%u,rescues_heard=%u,data=%u,open=%u,open_collisions=%u,duplicates=%u,gateway_busiest_hour_s=%.2f\n",
                    name, unsigned(s_.registered), unsigned(s_.live), static_cast<unsigned long>(s_.seconds),
                    static_cast<unsigned long long>(s_.seed), age(), delivery(), refused, beacons, listed[1], listed[2], rescues, rescuesHeard, data, open, collisions,
                    unsigned(sink_.counters().duplicates), airtime_.count(0) ? busiestHour(0) : 0.0);
    }

    unsigned distinct = 0, repeats = 0;  // Records at the application, and those that the filter gave it once more.
    unsigned gridOverlaps = 0;  // Packets of two sessions, one of them outside the open slots.
    unsigned fromStore = 0;  // Deliveries of samples that the queue accepted.
    unsigned heldData = 0, heldTwice = 0, longestWait = 0;  // DATA of held samples, two in a row, DATA before one that waited.
    unsigned beacons = 0, data = 0, open = 0, collisions = 0, lateOrDropped = 0, refused = 0, restarts = 0, gatewayRestarts = 0, sessions = 0;
    std::map<uint16_t, std::set<unsigned>> synthetic;  // Delivered samples of the built-in sampler.
    unsigned listed[3]{}, rescues = 0, rescuesHeard = 0, rescuesCollided = 0;  // Beacons by the form of their list.
    std::vector<uint64_t> gatewayRestartTimes;
    uint64_t notDegradedAt = 0;  // The last time at which the board with the dead transmitter showed another state.
    struct Listed { uint32_t at; uint8_t form; unsigned members; };
    std::vector<Listed> lists;  // Of each Beacon.
    double delivery(uint16_t client) const {
        const auto& source = sources_.at(client);
        return double(source.delivered.size()) / source.generated;
    }

private:

    struct Packet {
        size_t sender;
        uint64_t start, end;
        uint8_t sf;
        bool open, collided = false;
        std::vector<uint8_t> slots;  // Of a Beacon: table slots of each Client.
        uint32_t session;
    };
    bool measured() const { return now_ >= s_.warmup * kSecond; }

    void enter(Board& board, uint64_t t) {
        host_clock::set(board.local(t));
        Serial.reset();
        Serial.capacity = 4096;
    }
    void boot(size_t i, uint64_t t) {
        auto& board = *boards_[i];
        board.runtime.reset();
        partial_.erase(i);
        air_.erase(std::remove_if(air_.begin(), air_.end(), [i](const Packet& p) { return p.sender == i; }), air_.end());
        board.store.reset(new FlashRecordStore(board.flash));
        board.radio = Radio{};
        board.bootAt = t;
        host_clock::set(0);
        Serial.reset();
        Serial.capacity = 4096;
        board.runtime.reset(new FirmwareRuntime(board.nvs, board.radio, nullptr, nullptr, nullptr, soak::soakEntropy,
                                                nullptr, s_.durable ? board.store.get() : nullptr));
        if (!i) {
            board.runtime->attachRecordSink(sink_);
            sink_.filter().clear();
        }
        board.runtime->setup();
    }

    void generate(uint16_t i, uint64_t t) {
        auto& source = sources_[i];
        auto& board = *boards_[i];
        if (t < source.next || t < board.bootAt || (s_.sampleLimit && source.generated >= s_.sampleLimit)) return;
        uint8_t bytes[26]{};
        put16(bytes, uint16_t(i + 1));
        put32(bytes + 2, uint32_t(source.next / 1000));
        enter(board, t);
        // A random Client has exponential intervals of at least 2 s and cannot announce the next sample.
        const auto next = source.next + (source.random ?
            std::max<uint64_t>(2 * kSecond, uint64_t(-std::log((rng_.next() + 1.0) / 4294967297.0) * double(source.period)) / 1000 * 1000) : source.period);
        const auto result = board.runtime->submitPayload(bytes, sizeof(bytes));
        if (s_.durable && result == SubmitResult::BUSY) return;  // A flash write waits for a quiet time.
        if ((s_.durable || kScheduleMode == ScheduleMode::STATIC_TDMA) && result == SubmitResult::QUEUE_FULL) {
            s_.hold ? void(board.runtime->holdSample(bytes, sizeof(bytes))) : board.runtime->skipSample();
            ++refused;
        } else {
            TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(result));
            source.accepted.insert(uint32_t(source.next / 1000));
        }
        if (!source.random) board.runtime->setNextSampleAt(board.local(next));
        if (source.next >= s_.warmup * kSecond) ++source.generated;
        source.next = next;
    }

    static SinkResult store(void* context, const PayloadDelivery& packet) {
        auto& bench = *static_cast<Bench*>(context);
        const auto client = uint16_t(packet.source - 1);
        TEST_ASSERT_EQUAL_UINT8(26, packet.size);
        if (bench.s_.synthetic) {
            unsigned id = 0, sample = 0;
            TEST_ASSERT_EQUAL_INT(2, std::sscanf(std::string(packet.bytes, packet.bytes + packet.size).c_str(), "ID=%4X|SEQ=%4X", &id, &sample));
            TEST_ASSERT_EQUAL_UINT(packet.source, id);
            // The number of the record counts the samples, also those that were lost.
            TEST_ASSERT_EQUAL_UINT(sample - 1, packet.recordSequence);
            return bench.synthetic[client].insert(sample).second ? SinkResult::ACCEPTED : SinkResult::DUPLICATE;
        }
        TEST_ASSERT_EQUAL_UINT16(packet.source, get16(packet.bytes));
        auto& source = bench.sources_.at(client);
        const auto made = get32(packet.bytes + 2);
        if (!bench.seen_[client].insert(made).second) {
            ++bench.repeats;
            return SinkResult::DUPLICATE;  // After a Gateway reset, or when the filter forgot it.
        }
        ++bench.distinct;
        bench.arrivals_[client].push_back(bench.now_);
        if (made * 1000ull >= bench.s_.warmup * kSecond) source.delivered.insert(made);
        bench.fromStore += source.accepted.count(made);
        bench.advanceAge(source, bench.now_);
        source.newest = std::max<uint64_t>(source.newest, made * 1000ull);
        return SinkResult::ACCEPTED;
    }
    void advanceAge(Source& source, uint64_t t) const {
        const auto from = std::max(source.since, s_.warmup * kSecond);
        if (t > from) source.area += double(t - from) * (double(t + from) / 2 - double(source.newest));
        source.since = t;
    }

    void launch(size_t i) {
        auto& board = *boards_[i];
        auto& radio = board.radio;
        radio.fresh = false;
        const bool beacon = radio.out[3] == uint8_t(MessageType::BEACON);
        TEST_ASSERT_EQUAL(i == 0, beacon);
        Packet packet{i, board.real(radio.txStart), board.real(radio.txEnd), radio.sf, !beacon && v10::openSlot(radio.out[20]), false, {}, get32(radio.out + 12)};
        beacon ? ++beacons : ++data;
        if (beacon) {
            v10::Beacon body;
            TEST_ASSERT_TRUE(v10::decode(radio.out + kHeaderSize, radio.out[26], body));
            if (measured()) {
                v10::Beacon known;  // With the rest of the Clients, which the turns need. It is not on air.
                TEST_ASSERT_TRUE(v10::decode(radio.out + kHeaderSize, radio.out[26], known, MulticlientLinkTestAccess::rest(*FirmwareRuntimeTestAccess::link(*board.runtime))));
                packet.slots.resize(s_.live + 1u);
                for (uint8_t f = 0; f < known.frames; ++f) {
                    const auto frame = v10::frameSlots(known, f);
                    for (unsigned k = 0; k < frame.count; ++k)
                        if (frame.slots[k].position < s_.live) ++packet.slots[frame.slots[k].position + 1u], ++census_[frame.slots[k].position + 1u].slots;
                }
            }
            ++listed[body.list.form];
            lists.push_back({uint32_t(now_ / kSecond), body.list.form, body.list.members()});
        } else if (radio.out[20] == v10::kRescueSlot && radio.sf == v10::kRescueSf) ++rescues;
        if (!beacon) {
            const bool held = board.heldWaits && PayloadPortTestAccess::sent(FirmwareRuntimeTestAccess::port(*board.runtime));
            heldData += held;
            heldTwice += held && board.heldLast;
            board.heldWaited = board.heldWaits && !held ? board.heldWaited + 1 : 0;
            longestWait = std::max(longestWait, board.heldWaited);
            board.heldLast = held;
        }
        open += packet.open;
        if (!beacon && measured()) {
            auto& census = census_[i];
            ++(!packet.open ? census.table : radio.sf == v10::kRescueSf ? census.rescue : census.open);
        }
        for (auto& other : air_) {
            if (packet.start >= other.end) continue;
            // A Client that heard no Beacon since the Gateway restarted sends on in the frame grid of the old session (ERR-292).
            const bool restarted = s_.oldSessions && packet.session != other.session;
            char text[160];
            std::snprintf(text, sizeof(text), "Two packets overlap outside the open slots: boards %u and %u, sessions %u and %u, open %u and %u, %.1f s", unsigned(other.sender),
                          unsigned(packet.sender), unsigned(other.session), unsigned(packet.session), other.open, packet.open, double(packet.start) / kSecond);
            TEST_ASSERT_TRUE_MESSAGE((packet.open && other.open) || restarted, text);
            packet.collided = other.collided = true;
            ++(packet.open && other.open ? collisions : gridOverlaps);
        }
        // SecureLink::protectData(): the Client, the session and the boot give the key, the boot and the frame the nonce. The slot,
        // the SF and the length are in neither, so a second packet with another slot in the same frame repeats the nonce.
        if (!beacon) {
            const std::array<uint32_t, 4> nonce{get16(radio.out + 8), get32(radio.out + 12), get32(radio.out + 16), get32(radio.out + kHeaderSize)};
            TEST_ASSERT_TRUE_MESSAGE(nonces_.insert(nonce).second, "A Client used one nonce twice");
        }
        checkSlot(packet, radio);
        airtime_[i].push_back({packet.end, uint32_t(packet.end - packet.start)});
        air_.push_back(packet);
    }

    // Each DATA lies inside the slot that its number names, counted from the last Beacon of its session at or before its frame.
    // The Client can count from an older Beacon. The room of the slot covers that.
    void checkSlot(const Packet& packet, const Radio& radio) {
        const auto session = get32(radio.out + 12), frame = get32(radio.out + 16);
        const auto slot = radio.out[20];
        if (!packet.sender) {
            v10::Beacon body;
            TEST_ASSERT_TRUE(v10::decode(radio.out + kHeaderSize, radio.out[26], body, MulticlientLinkTestAccess::rest(*FirmwareRuntimeTestAccess::link(*boards_[0]->runtime))));
            if constexpr (kScheduleMode == ScheduleMode::STATIC_TDMA) {
                TEST_ASSERT_TRUE(static_tdma::syncFrame(frame));
                TEST_ASSERT_FALSE(body.n || body.ackBack || body.m || body.o || body.e || body.list.form ||
                                  body.rescue.often || body.rescue.shift);
            }
            TEST_ASSERT_TRUE_MESSAGE(beacons_.emplace(std::make_pair(session, frame), std::make_pair(packet.start, body)).second, "Two Beacons have one number");
            return;
        }
        auto it = beacons_.upper_bound({session, frame});
        TEST_ASSERT_TRUE_MESSAGE(it != beacons_.begin() && (--it)->first.first == session, "DATA names a session without a Beacon");
        const auto& [at, body] = it->second;
        const auto offset = frame - it->first.second;
        const auto frameAt = at + uint64_t(offset) * v10::kFrameUs;
        uint64_t begin = 0, end = 0;
        if constexpr (kScheduleMode == ScheduleMode::STATIC_TDMA) {
            const auto slots = static_tdma::slots(frame);
            TEST_ASSERT_LESS_THAN_UINT(slots.last - slots.first, slot);
            const auto& planned = slots.first[slot];
            TEST_ASSERT_EQUAL_UINT(packet.sender, planned.position + 1);
            TEST_ASSERT_EQUAL_UINT8(static_tdma::kClients[planned.position].sf, radio.sf);
            TEST_ASSERT_TRUE(staticFrames_.insert({uint32_t(packet.sender), session, frame}).second);
            auto& board = *boards_[packet.sender];
            MulticlientLinkTestAccess::checkStaticLaunch(*FirmwareRuntimeTestAccess::link(*board.runtime),
                                                        radio.txStart, frame, planned.position);
            // Compare to the Gateway's nominal grid. Its loop quantizes each Sync start by at most one tick.
            const auto origin = beacons_.lower_bound({session, 0});
            begin = origin->second.first + uint64_t(frame - origin->first.second) * v10::kFrameUs + planned.startUs;
            end = begin + beacon_frame::slotUs({planned.position, radio.sf, static_tdma::kCeiling}) + static_tdma::kGuardUs;
            begin -= kTick;
        } else if (slot >= v10::kReservedOpenBase) {
            const bool rescue = radio.sf == v10::kRescueSf;
            begin = frameAt + v10::reservedStartUs(slot, body.ceiling);
            end = begin + (rescue ? v10::kReservedOpen : 1) * v10::reservedSlotUs(body.ceiling);
        } else {
            TEST_ASSERT_TRUE_MESSAGE(offset < body.frames, "DATA in a slot after its span");
            const auto slots = v10::frameSlots(body, uint8_t(offset));
            if (v10::openSlot(slot)) {
                TEST_ASSERT_TRUE_MESSAGE(slot - v10::kOpenBase + v10::kReservedOpen < slots.open, "DATA in an open slot that does not exist");
                begin = frameAt + v10::openStartUs(slots, uint8_t(slot - v10::kOpenBase), body.ceiling);
                end = begin + v10::openSlotUs(body.ceiling);
            } else {
                TEST_ASSERT_TRUE_MESSAGE(slot >= slots.first && slot < slots.first + slots.count, "DATA in a table slot of another frame");
                begin = frameAt + slots.firstUs;
                for (unsigned i = 0; ; ++i) {
                    end = begin + v10::tableSlotUs({slots.slots[i].position, slots.slots[i].sf, body.ceiling}, uint8_t(offset));
                    if (i + slots.first == slot) {
                        TEST_ASSERT_EQUAL_UINT_MESSAGE(packet.sender, slots.slots[i].position + 1u, "DATA in the slot of another Client");
                        TEST_ASSERT_EQUAL_UINT8(slots.slots[i].sf, radio.sf);
                        break;
                    }
                    begin = end;
                }
            }
        }
        char text[160];
        std::snprintf(text, sizeof(text), "DATA outside its slot: Client %u, session %u, frame %u, slot %u, %ld us after its start, %ld us before its end",
                      unsigned(packet.sender), unsigned(session), unsigned(frame), unsigned(slot), long(packet.start) - long(begin), long(end) - long(packet.end));
        TEST_ASSERT_TRUE_MESSAGE(packet.start >= begin && packet.end <= end, text);
    }

    void finishAir(uint64_t t) {
        for (size_t k = 0; k < air_.size();) {
            if (t < air_[k].end) { ++k; continue; }
            const auto packet = air_[k];
            air_.erase(air_.begin() + long(k));
            auto& sender = boards_[packet.sender]->radio;
            sender.flags = radio_irq::txDone;
            sender.irqAt = sender.txEnd;
            const bool beacon = packet.sender == 0;
            for (size_t j = 0; j < boards_.size(); ++j) {
                auto& board = *boards_[j];
                auto& radio = board.radio;
                if (beacon == (j == 0) || t < board.bootAt || packet.start < board.bootAt) continue;
                const bool listened = !radio.stalled && radio.rx && !radio.flags && radio.sf == packet.sf &&
                    radio.rxSince <= board.local(packet.start) + 1000;
                const bool lost = rng_.next() / 4294967296.0 < (beacon ? s_.beaconLoss : s_.dataLoss);
                float snr = s_.snr;
                const bool faded = s_.channel && s_.channel(packet.sender, j, packet.start, packet.end, packet.sf, sender.outLength, snr);
                const bool deaf = beacon && std::any_of(s_.deaf.begin(), s_.deaf.end(), [&](const auto& d) {
                    return d[0] == j && t >= d[1] * kSecond && t < d[2] * kSecond; });
                const bool rescue = !beacon && sender.out[20] == v10::kRescueSlot && packet.sf == v10::kRescueSf;
                rescuesCollided += rescue && packet.collided;
                if (measured() && !beacon) {
                    auto& census = census_[packet.sender];
                    ++(packet.collided ? census.collided : !listened || lost || faded ? census.lost : census.received);
                }
                if (!listened || lost || faded || packet.collided || deaf) continue;
                if (measured() && beacon) {
                    ++census_[j].heard;
                    if (!packet.slots.empty()) census_[j].slotsHeard += packet.slots[j];
                }
                rescuesHeard += rescue;
                std::memcpy(radio.in, sender.out, sender.outLength);
                radio.inLength = sender.outLength;
                radio.flags = radio_irq::rxDone | radio_irq::headerValid;
                radio.irqAt = board.local(packet.end);
                radio.snr = snr;
            }
        }
    }

    void countClient(uint16_t i) {
        const auto& link = FirmwareRuntimeTestAccess::link(*boards_[i]->runtime);
        if (!link) return;
        const auto now = link->telemetry();
        auto& last = counted_[i];
        if (now.accepted < last.first || now.authenticated < last.second) last = {};  // After a reset.
        for (auto n = last.first; n < now.accepted; ++n) acks_[i].push_back(now_);
        if (measured()) {
            census_[i].acks += now.accepted - last.first;
            census_[i].usable += now.authenticated - last.second;
        }
        last = {now.accepted, now.authenticated};
    }

    // One drain writes at most 128 B and can end inside a line (ERR-311), so scan whole lines only.
    void scanLog(const std::string& chunk, size_t board) {
        auto& text = partial_[board];
        text += chunk;
        const auto end = text.rfind('\n');
        if (end == std::string::npos) return;
        const std::string output = text.substr(0, end + 1);
        text.erase(0, end + 1);
        for (const char* word : {"security_launch_late", "radio_launch_late", "completion_missing", "seal_failed"})
            if (output.find(word) != std::string::npos) ++lateOrDropped;
        for (size_t at = 0; (at = output.find("event=RADIO_RESTART", at)) != std::string::npos; ++at) {
            ++restarts;
            gatewayRestarts += !board;
            if (board && measured()) ++census_[board].restarts;
            if (!board) gatewayRestartTimes.push_back(now_);
        }
        sessions += output.find("event=V11_SESSION,result=started") != std::string::npos;
    }

    const Settings s_;
    soak::Rng rng_;
    uint64_t now_ = 0;
    RecordSink sink_;
    std::vector<std::unique_ptr<Board>> boards_;
    std::map<uint16_t, Source> sources_;
    std::vector<Packet> air_;
    std::map<uint16_t, std::set<uint32_t>> seen_;
    std::map<uint16_t, std::vector<uint64_t>> arrivals_, acks_;
    std::map<size_t, Census> census_;
    std::map<size_t, std::string> partial_;  // Log text after the last newline of each board.
    std::map<uint16_t, std::pair<uint32_t, uint32_t>> counted_;  // ACKs and Beacons that the link of a Client has counted.
    std::set<std::array<uint32_t, 4>> nonces_;
    std::set<std::array<uint32_t, 3>> staticFrames_;
    std::map<std::pair<uint32_t, uint32_t>, std::pair<uint64_t, v10::Beacon>> beacons_;  // Start and content by session and frame.
    std::map<size_t, std::vector<std::pair<uint64_t, uint32_t>>> airtime_;
};

// Rotation gives each Client one slot in the longest span, so it does not carry one record each minute.
double share(double adaptive) { return kScheduleMode == ScheduleMode::ADAPTIVE ? adaptive : 0.4; }

// The two boards of the first radio test: no loss, one report each minute.
void two_boards_deliver_each_record_once() {
    for (const bool durable : {false, true}) {
    Settings s;
    s.registered = s.live = 1;
    s.durable = durable;
    // Rotation Mode has half the slots that it needs. The queue then delivers 7 samples from before the count starts.
    if (durable) s.seconds = 7200;
    Bench bench(s);
    bench.run();
    bench.report(durable ? "two_boards_flash" : "two_boards");
    TEST_ASSERT_TRUE(bench.delivery() > share(0.9));
    TEST_ASSERT_EQUAL_UINT(0, bench.lateOrDropped);
    TEST_ASSERT_TRUE(bench.busiestHour(0) <= 36);
    }
}

void clocks_that_differ_by_40_ppm_stay_inside_the_slots() {
    Settings s;
    s.registered = 64;
    s.live = 6;
    s.driftPpm = 20;
    s.periods = {60, 900, 120};
    s.beaconLoss = 0.1;
    s.dataLoss = 0.1;
    Bench bench(s);
    bench.run();
    bench.report("drift_and_loss");
    TEST_ASSERT_TRUE(bench.delivery() > share(0.8));
    TEST_ASSERT_EQUAL_UINT(0, bench.lateOrDropped);
}

void resets_of_each_role_recover_without_a_second_nonce() {
    Settings s;
    s.registered = s.live = 4;
    s.seconds = 5400;
    s.resets = {{1200, 1}, {1500, 0}, {2100, 2}, {2101, 0}, {3000, 3}, {3010, 3}};
    s.beaconLoss = 0.05;
    Bench bench(s);
    bench.run();
    bench.report("resets");
    TEST_ASSERT_TRUE(bench.delivery() > share(0.75));
}

void no_limit_uses_the_shortest_span() {
    Settings s;
    s.registered = 8;
    s.live = 4;
    s.duty = false;
    s.seconds = 1800;
    Bench bench(s);
    bench.run();
    bench.report("no_limit");
    TEST_ASSERT_TRUE(bench.delivery() > 0.95);
    TEST_ASSERT_TRUE(bench.age() < 0.75);  // Half a period is the age of a source that is heard at once.
    TEST_ASSERT_GREATER_THAN_UINT(100, bench.beacons);
}

// All Clients of the largest registry report each minute. The Gateway has 36 s in an hour, so only a list reaches all of them.
// The clocks differ from the Gateway by 100 ppm in both directions, the most that a table slot has room for.
// The Gateway needs up to an hour to learn all Clients, and how many Beacons carry a list until then is chance: 13 to 17 of the
// first 28 with other random numbers. After it each Beacon has all Clients in its list.
void a_full_registry_shares_the_channel_by_lists() {
    Settings s;
    s.registered = s.live = 128;
    s.seconds = 4800;
    s.idleTicks = 4;  // 16 ms, inside the launch window. This test has the most boards.
    s.warmup = 2400;  // At first the Gateway knows no period and all Clients meet in the open slots.
    s.driftPpm = 100;
    Bench bench(s);
    bench.run();
    bench.report("full_registry");
    TEST_ASSERT_EQUAL_UINT(0, bench.lateOrDropped);
    TEST_ASSERT_TRUE(bench.busiestHour(0) <= 36);
    if (kScheduleMode != ScheduleMode::ADAPTIVE) return;
    TEST_ASSERT_GREATER_THAN_UINT(bench.beacons / 2, bench.listed[1] + bench.listed[2]);
    TEST_ASSERT_GREATER_THAN_UINT(3, bench.listed[2]);
    unsigned steady = 0;
    for (const auto& list : bench.lists) {
        if (list.at < 3900) continue;
        TEST_ASSERT_EQUAL_UINT8(v10::List::TURNS, list.form);
        TEST_ASSERT_EQUAL_UINT(kPopulationLimit, list.members);
        ++steady;
    }
    TEST_ASSERT_GREATER_THAN_UINT(5, steady);
    TEST_ASSERT_TRUE(bench.delivery() > 0.4);  // 0.68 in the steady state. The Gateway still learns the last Clients here.
}

void periodic_and_random_clients_share_the_channel() {
    Settings s;
    s.registered = s.live = 48;
    s.randomPeriods.assign(16, 180);
    s.periods = {60, 120, 300};
    s.seconds = 3000;
    s.beaconLoss = s.dataLoss = 0.05;
    s.driftPpm = 50;
    Bench bench(s);
    bench.run();
    bench.report("mixed");
    TEST_ASSERT_EQUAL_UINT(0, bench.lateOrDropped);
    if (kScheduleMode != ScheduleMode::ADAPTIVE) return;
    TEST_ASSERT_TRUE(bench.delivery() > 0.7);
}

// One Client hears no Beacon for 39 minutes, another one was reset just before. Both clocks have the largest error.
void clients_without_a_beacon_use_the_rescue_slot() {
    Settings s;
    s.registered = s.live = 12;
    s.seconds = 4200;
    s.periods = {120};
    s.driftPpm = 100;
    s.deaf = {{3, 1200, 3540}, {4, 1200, 3540}};
    s.resets = {{1100, 4}};
    Bench bench(s);
    bench.run();
    bench.report("rescue");
    TEST_ASSERT_EQUAL_UINT(0, bench.lateOrDropped);
    if (kScheduleMode != ScheduleMode::ADAPTIVE) {
        TEST_ASSERT_EQUAL_UINT(0, bench.rescues);
        return;
    }
    TEST_ASSERT_GREATER_THAN_UINT(20, bench.rescues);
    // The Gateway hears each one that did not meet the packet of the other Client.
    TEST_ASSERT_EQUAL_UINT(bench.rescues, bench.rescuesHeard + bench.rescuesCollided);
    TEST_ASSERT_GREATER_THAN_UINT(5, bench.rescuesHeard);
}

// A span of 8 frames is 60 s, as long as the shortest time without a Beacon that counts as a lost link (ERR-233).
void a_long_span_is_not_a_lost_link() {
    Settings s;
    s.registered = s.live = 30;
    s.duty = false;
    s.durable = true;
    s.snr = -14;  // SF10
    s.seconds = 1800;
    Bench bench(s);
    bench.run();
    bench.report("long_span");
    TEST_ASSERT_EQUAL_UINT(0, bench.restarts);
    TEST_ASSERT_TRUE(bench.delivery() > share(0.97));
    // Else the spans are short and the test shows nothing.
    if (kScheduleMode == ScheduleMode::ADAPTIVE) TEST_ASSERT_LESS_THAN_UINT(60, bench.beacons);
}

// Clients that report once an hour look unreachable between two reports, and the Gateway learns their rate slowly (ERR-261).
void hourly_reports_are_no_reason_for_a_radio_restart() {
    Settings s;
    s.registered = s.live = 1;
    s.idleTicks = 4;
    s.seconds = 43200;
    s.warmup = 0;
    s.periods = {3600};
    Bench bench(s);
    bench.run();
    bench.report("hourly");
    TEST_ASSERT_EQUAL_UINT(0, bench.restarts);
    TEST_ASSERT_EQUAL_UINT(1, bench.sessions);
    TEST_ASSERT_TRUE(bench.delivery() > share(0.9));
}

// With a clock measured over the first 1800 s a Client goes on in the rescue slot for 5950 s without a Beacon, not for
// 2400 s. So the silence of the next two tests starts an hour later in Adaptive Mode.
constexpr uint32_t kRescueLater = kScheduleMode == ScheduleMode::ADAPTIVE ? 3600 : 0;

// No Client hears a Beacon for 3 h or more. The Gateway restarts its radio early, because a sample was announced, then once in 600 s,
// and keeps its session (ERR-261). Afterwards the Clients deliver again.
void check_gateway_restarts(uint32_t deafAt, uint32_t extraOutage) {
    Settings s;
    s.registered = s.live = 2;
    s.idleTicks = 4;
    const auto recoveryAt = deafAt + 10800 + extraOutage;
    s.seconds = recoveryAt + 3600;
    s.warmup = recoveryAt + 1800;
    s.periods = {120};
    s.deaf = {{1, deafAt, recoveryAt}, {2, deafAt, recoveryAt}};
    Bench bench(s);
    bench.run();
    bench.report("nobody_heard");
    // The first one comes within an hour of the outage, so 2 to 3 h are left. Rotation Mode waits for the longest report interval.
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(kScheduleMode == ScheduleMode::ADAPTIVE ? 13 : 7, bench.gatewayRestarts);
    TEST_ASSERT_LESS_OR_EQUAL_UINT(18, bench.gatewayRestarts);
    for (size_t i = 1; i < bench.gatewayRestartTimes.size(); ++i) {
        const auto elapsed = bench.gatewayRestartTimes[i] - bench.gatewayRestartTimes[i - 1];
        TEST_ASSERT_GREATER_OR_EQUAL_UINT64(600 * kSecond, elapsed);
        TEST_ASSERT_LESS_OR_EQUAL_UINT64(601 * kSecond, elapsed);
    }
    TEST_ASSERT_EQUAL_UINT(1, bench.sessions);
    TEST_ASSERT_TRUE(bench.delivery() > share(0.9));
}

void a_gateway_that_hears_nobody_restarts_its_radio_again_and_again() {
    check_gateway_restarts(1800, kRescueLater);
    // A Client cannot measure its clock over the first 600 s, so rescue ends after 2400 s.
    if (kScheduleMode == ScheduleMode::ADAPTIVE) check_gateway_restarts(600, 0);
}

// The receiver of the Gateway stops after its first restart in a long silence. The Clients come back after 2 h or more, and the
// Gateway hears them within 20 minutes. Rotation Mode uses no announcement, so its first restart comes later than the stop.
void check_gateway_receiver_restart(uint32_t deafAt, uint32_t extraOutage) {
    Settings s;
    s.registered = s.live = 2;
    s.idleTicks = 4;
    const auto recoveryAt = deafAt + 7200 + extraOutage;
    s.seconds = recoveryAt + 3000;
    s.warmup = recoveryAt + 1200;
    s.periods = {120};
    s.deaf = {{1, deafAt, recoveryAt}, {2, deafAt, recoveryAt}};
    s.stalled = 0;
    s.stallAt = recoveryAt - 3000;
    Bench bench(s);
    bench.run();
    bench.report("stopped_gateway_receiver");
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(kScheduleMode == ScheduleMode::ADAPTIVE ? 2 : 1, bench.gatewayRestarts);
    if (kScheduleMode == ScheduleMode::ADAPTIVE)
        TEST_ASSERT_LESS_THAN_UINT64(s.stallAt * kSecond, bench.gatewayRestartTimes.front());
    TEST_ASSERT_GREATER_THAN_UINT64(s.stallAt * kSecond, bench.gatewayRestartTimes.back());
    TEST_ASSERT_EQUAL_UINT(1, bench.sessions);
    TEST_ASSERT_TRUE(bench.delivery() > share(0.9));
}

void a_gateway_receiver_that_stops_in_a_silence_comes_back() {
    check_gateway_receiver_restart(1800, kRescueLater);
    if (kScheduleMode == ScheduleMode::ADAPTIVE) check_gateway_receiver_restart(600, 0);
}

// The receiver of the Gateway stops before the first DATA, so nothing tells when a sample is due. The Gateway waits for the
// longest report interval and 600 s more, not for two intervals (ERR-261).
void a_gateway_receiver_that_stops_before_the_first_data_comes_back() {
    Settings s;
    s.registered = s.live = 2;
    s.idleTicks = 4;
    s.seconds = 7200;
    s.warmup = 5400;
    s.periods = {120};
    s.stalled = 0;
    s.stallAt = 10;
    Bench bench(s);
    bench.run();
    bench.report("deaf_from_the_start");
    TEST_ASSERT_EQUAL_UINT(1, bench.gatewayRestarts);
    TEST_ASSERT_EQUAL_UINT(1, bench.sessions);
    TEST_ASSERT_TRUE(bench.delivery() > share(0.9));
}

// The receiver of a silent Client stops after its first radio restart. The next ones come 600 s apart (ERR-262).
void a_receiver_that_stops_during_an_outage_comes_back() {
    Settings s;
    s.registered = s.live = 2;
    s.idleTicks = 4;
    s.seconds = 6600;
    s.warmup = 4800;
    s.periods = {120};
    s.deaf = {{1, 1800, 4000}};
    s.stalled = 1;
    s.stallAt = 3000;
    Bench bench(s);
    bench.run();
    bench.report("stopped_receiver");
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(3, bench.restarts);  // With one in an hour there are 2.
    TEST_ASSERT_LESS_OR_EQUAL_UINT(4, bench.restarts);
    TEST_ASSERT_TRUE(bench.delivery(1) > share(0.9));
}

// Each Client loses three Beacons in a row, at another place of the time than the others. The loss limit of 60 s ends when
// the fourth one is on air. A radio restart there would cut it (ERR-270).
void a_radio_restart_does_not_cut_the_beacon_that_ends_an_outage() {
    Settings s;
    s.registered = s.live = 8;
    s.duty = false;
    s.seconds = 1800;
    s.periods = {120};
    s.driftPpm = 100;
    for (uint32_t i = 1; i <= s.live; ++i) for (uint32_t k = 0; k < 3; ++k) s.deaf.push_back({i, 700 + 300 * k + 2 * i, 745 + 300 * k + 2 * i});
    Bench bench(s);
    bench.run();
    bench.report("restart_and_beacon");
    TEST_ASSERT_GREATER_THAN_UINT(100, bench.beacons);  // One in 15 s.
    TEST_ASSERT_EQUAL_UINT(0, bench.restarts);
    TEST_ASSERT_TRUE(bench.delivery() > share(0.9));
}

// The transmitter of a board stops while its receiver works, so nothing is on air and no TX completes (ERR-267).
void a_transmitter_that_stops_comes_back() {
    for (const int board : {0, 1}) {
        Settings s;
        s.registered = s.live = 2;
        s.idleTicks = 4;
        s.duty = false;
        s.seconds = 2400;
        s.warmup = 1200;
        s.silentTx = board;
        s.silentAt = 1000;
        Bench bench(s);
        bench.run();
        bench.report(board ? "silent_client" : "silent_gateway");
        TEST_ASSERT_EQUAL_UINT(1, bench.restarts);
        TEST_ASSERT_EQUAL_UINT(board ? 0 : 1, bench.gatewayRestarts);
        TEST_ASSERT_EQUAL_UINT(1, bench.sessions);
        TEST_ASSERT_TRUE(bench.delivery(1) > share(0.95));
    }
}

// The transmitter stays dead. At 1 % its tries are more than 60 s apart, and the radio looks healthy between them (ERR-283).
void a_transmitter_that_stays_dead_shows_degraded() {
    for (const int board : {0, 1}) {
        Settings s;
        s.registered = s.live = 2;
        s.idleTicks = 4;
        s.seconds = 7200;
        s.silentTx = board;
        s.silentAt = 1200;
        s.deadTx = true;
        Bench bench(s);
        bench.run();
        bench.report(board ? "dead_client" : "dead_gateway");
        TEST_ASSERT_LESS_OR_EQUAL_UINT64(3600 * kSecond, bench.notDegradedAt);
        // The other boards hear no Gateway in the first case and restart their radios for that (ERR-262).
        const unsigned restarts = board ? bench.restarts - bench.gatewayRestarts : bench.gatewayRestarts;
        TEST_ASSERT_GREATER_THAN_UINT(kRadioRestartLimit, restarts);  // It still probes.
        TEST_ASSERT_LESS_OR_EQUAL_UINT(kRadioRestartLimit + (s.seconds - s.silentAt) * kSecond / kRadioProbeUs, restarts);
    }
}

// The flash refuses the session floor of a Client for a time. The Client tries again each 600 s, not at each Beacon, and
// tells that the number is not saved (ERR-285).
void a_session_floor_that_was_not_saved_is_saved_later() {
    for (const bool recovers : {false, true}) {
        Settings s;
        s.registered = s.live = 1;
        s.duty = false;
        s.seconds = 3000;
        s.floorFailsUntil = recovers ? 1500 : s.seconds;
        Bench bench(s);
        bench.run();
        bench.report(recovers ? "floor_saved_late" : "floor_never_saved");
        const auto& tries = bench.nvs(1).floorTries;
        TEST_ASSERT_GREATER_OR_EQUAL_UINT(3, tries.size());
        TEST_ASSERT_LESS_OR_EQUAL_UINT(1 + s.seconds / 600, tries.size());
        for (size_t i = 1; i < tries.size(); ++i) TEST_ASSERT_GREATER_OR_EQUAL_UINT64(600 * kSecond, tries[i] - tries[i - 1]);
        const auto& flash = bench.nvs(1).credentials->session;
        TEST_ASSERT_EQUAL_UINT(recovers ? 1 : 0, flash.count("floor"));
        if (recovers) TEST_ASSERT_LESS_THAN_UINT64((s.floorFailsUntil + 620) * kSecond, tries.back());
        const auto status = bench.status(1);
        TEST_ASSERT_TRUE(status.find(recovers ? "session_floor=1,floor_saved=1" : "session_floor=1,floor_saved=0") != std::string::npos);
        TEST_ASSERT_TRUE(bench.delivery() > share(0.9));
    }
}

// The built-in sampler with the flash queue, both factory defaults. An interval of whole frames keeps its place in the
// frame, also where no flash write is possible (ERR-251).
void the_sampler_loses_no_sample_at_any_phase_of_the_frame() {
    // Rotation Mode gives a Client one slot in a span of 2 frames, so it carries one record in 15 s and not one in 10 s.
    const uint32_t shortest = kScheduleMode == ScheduleMode::ADAPTIVE ? 10 : 20;
    for (const uint32_t period : {60u, shortest}) for (unsigned phase = 0; phase < 8; ++phase) {
        Settings s;
        s.registered = 2;
        s.live = 1;
        s.duty = false;
        s.durable = s.synthetic = true;
        s.periods = {period};
        s.startMs = 1000 + phase * v10::kFrameUs / 8000;
        s.seconds = 900;
        Bench bench(s);
        bench.run();
        const auto& got = bench.synthetic[1];
        const unsigned made = (s.seconds - s.startMs / 1000 - 60) / period;  // The last minute can still be on its way.
        char where[48];
        std::snprintf(where, sizeof(where), "period %u s, phase %u", unsigned(period), phase);
        for (unsigned n = 1; n <= made; ++n) TEST_ASSERT_EQUAL_UINT_MESSAGE(1, got.count(n), where);
    }
}

// The flash of the queue is dead for half an hour, the radio works. The Client goes on with its newest samples. Only the first
// ones are lost, while the store looks for a good sector (store() checks each record number).
void a_client_with_a_dead_flash_goes_on_sending() {
    Settings s;
    s.registered = 2;
    s.live = 1;
    s.duty = false;
    s.durable = s.synthetic = true;
    s.periods = {60};
    s.startMs = 1000;
    s.seconds = 3600;
    s.flashDeadFrom = 900;
    s.flashDeadUntil = 2700;
    Bench bench(s);
    bench.run();
    const auto& got = bench.synthetic[1];
    TEST_ASSERT_EQUAL_UINT(0, bench.lateOrDropped);
    for (unsigned n = 1; n <= 58; ++n)
        if (n < 16 || n > 17) TEST_ASSERT_EQUAL_UINT_MESSAGE(1, got.count(n), std::to_string(n).c_str());
}

// More samples than slots, all the time. The rule promises turns here, and no younger data. Holding a sample costs age against
// skipping it: 1.159 on seeds 1 to 4 and 1.127 on 24 seeds, and 1.056 and 1.064 before the repair of ERR-295, which made the
// data younger in both cases. The limits were set after that result (ADR-131). They catch the fault that this test is for,
// put back in two ways. With every stored record before the held sample the ratio is 1.342 and the wait 10 to 13 DATA. With
// a line that never gives up its turn the held age is 17.5 report periods and not 6.5. The first limit, 1.06 on seed 1
// alone, was exceeded on 12 of 24 seeds before the repair.
void a_full_queue_does_not_hide_the_newest_sample() {
    const bool adaptive = kScheduleMode == ScheduleMode::ADAPTIVE;
    const unsigned seeds = adaptive ? 4 : 1;
    double age[2]{}, delivery[2]{};
    for (unsigned seed = 1; seed <= seeds; ++seed) for (const bool hold : {false, true}) {
        Settings s;
        s.registered = s.live = 8;
        s.seconds = 3600;
        s.periods = {10};
        s.beaconLoss = 0.1;
        s.durable = true;
        s.hold = hold;
        s.seed = seed;
        Bench bench(s);
        bench.run();
        bench.report(hold ? "full_queue_held" : "full_queue_skipped");
        TEST_ASSERT_EQUAL_UINT(0, bench.lateOrDropped);
        TEST_ASSERT_GREATER_THAN_UINT(1000, bench.refused);
        age[hold] += bench.age() / seeds;
        delivery[hold] += bench.delivery() / seeds;
        TEST_ASSERT_EQUAL_UINT(0, bench.rescues);  // They use no turn.
        std::printf("held DATA %u of %u, longest wait %u DATA\n", bench.heldData, bench.data, bench.longestWait);
        TEST_ASSERT_EQUAL_UINT(0, bench.heldTwice);
        TEST_ASSERT_TRUE(bench.longestWait <= PayloadQueue::kTurnsAfterHeld);
        TEST_ASSERT_TRUE(hold ? bench.heldData >= 0.1 * bench.data : !bench.heldData);
    }
    // Rotation Mode has fewer slots: 1.126 on seed 1.
    TEST_ASSERT_TRUE(age[1] < (adaptive ? 1.25 : 1.14) * age[0]);
    if (adaptive) TEST_ASSERT_TRUE(age[1] < 7.3);  // 6.50, and 6.83 on the same seeds before the repair of ERR-295.
    TEST_ASSERT_TRUE(delivery[1] > 0.95 * delivery[0]);
}

// A record with a lost ACK goes behind the other seven. When samples come much faster than slots, each accepted number lies far
// from the last one, and the Gateway can have forgotten the record when it comes again (ERR-242). The application then gets it twice.
// Values at the time of writing, seeds 890001 to 890004, one hour each: 104 repeats for 1,625 records, Rotation Mode 17 for 388.
// With three windows in the filter in place of four it is 129. With the older order, newest and then oldest, it was 44 for 2,605
// in 1.5 h, where this rule gives 155 for 2,619. A higher limit needs a reason and a new number on the pages.
void a_full_queue_repeats_few_records_to_the_application() {
    unsigned distinct = 0, repeats = 0;
    for (uint64_t seed = 890001; seed <= 890004; ++seed) {
        soak::soakEntropyCalls = 0;
        Settings s;
        s.registered = s.live = 4;
        s.periods = {1};
        s.beaconLoss = s.dataLoss = 0.1;
        s.seed = seed;
        s.idleTicks = 4;
        s.durable = true;
        Bench bench(s);
        bench.run();
        bench.report("full_queue_repeats");
        TEST_ASSERT_GREATER_THAN_UINT(10000, bench.refused);
        distinct += bench.distinct;
        repeats += bench.repeats;
    }
    std::printf("repeats at the application: %u of %u records\n", repeats, distinct);
    TEST_ASSERT_GREATER_THAN_UINT(kScheduleMode == ScheduleMode::ADAPTIVE ? 1400 : 300, distinct);
    TEST_ASSERT_TRUE(repeats <= (kScheduleMode == ScheduleMode::ADAPTIVE ? 0.075 : 0.07) * distinct);
}

// Without a Beacon the queue stays full. In the rescue slot the held sample goes first, so the Gateway still gets new data.
void a_held_sample_keeps_the_data_young_without_a_beacon() {
    double age[2]{};
    for (const bool hold : {false, true}) {
        Settings s;
        s.registered = s.live = 2;
        s.seconds = 9000;
        s.deaf = {{1, 1200, 9000}, {2, 1200, 9000}};
        s.durable = true;
        s.hold = hold;
        Bench bench(s);
        bench.run();
        bench.report(hold ? "deaf_held" : "deaf_skipped");
        age[hold] = bench.age();
        // Rotation Mode has no rescue slot, so a Client without a Beacon has only a few open slots.
        if (hold) TEST_ASSERT_EQUAL(kScheduleMode == ScheduleMode::ADAPTIVE, bench.rescues != 0);
    }
    TEST_ASSERT_TRUE(age[1] < (kScheduleMode == ScheduleMode::ADAPTIVE ? 0.6 : 1) * age[0]);
}

// Without a lost Beacon the held samples took every slot, and none of the accepted records left the store in an hour.
void accepted_records_keep_a_share_of_the_slots() {
    unsigned stored[2]{};
    for (const bool hold : {false, true}) {
        Settings s;
        s.registered = s.live = 8;
        s.seconds = 3600;
        s.warmup = 0;
        s.periods = {10};
        s.seed = 890001;
        s.durable = true;
        s.hold = hold;
        Bench bench(s);
        bench.run();
        bench.report(hold ? "store_share_held" : "store_share_skipped");
        TEST_ASSERT_GREATER_THAN_UINT(1000, bench.refused);
        stored[hold] = bench.fromStore;
        std::printf("deliveries from the store: %u\n", stored[hold]);
    }
    TEST_ASSERT_TRUE(stored[1] >= 0.45 * stored[0]);
}

// ERR-291. A Client under a limit of 1 % keeps a rest between two DATA, 3 frames at SF7 and 7 at SF9. With a slot right after each
// sample and a period of 4 or 8 frames no slot between two samples kept the rest on both sides. So a queue that an outage filled
// stayed full for hours. All seeds count: before the repair the result depended on the phase.
void a_queue_that_an_outage_filled_empties() {
    // At SF9 the limit leaves about one DATA in seven min beside the new samples, so eight records need nearly an hour.
    struct Case { uint32_t period; float snr; uint32_t minutes; };
    for (const auto c : {Case{30, 6, 30}, Case{60, -9, 60}}) for (uint64_t seed = 893401; seed <= 893404; ++seed) {
        Settings s;
        s.registered = s.live = 1;
        s.periods = {c.period};
        s.snr = c.snr;
        s.seed = seed;
        s.seconds = 4200 + 60 * c.minutes;
        s.durable = true;
        s.deaf = {{1, 3600, 4200}};
        Bench bench(s);
        bench.run();
        bench.report("outage_fills_queue");
        std::printf("period %u s, seed %u: %u records wait %u min after the outage\n", unsigned(c.period), unsigned(seed), bench.stored(1), unsigned(c.minutes));
        // Rotation Mode gives each Client its turn whatever its queue holds.
        if (kScheduleMode == ScheduleMode::ADAPTIVE) TEST_ASSERT_LESS_OR_EQUAL_UINT(2, bench.stored(1));
    }
}

// Limit 7 of iteration 099: 24 Clients, each of which hears about 30 % of the Beacons, half of them in bursts, and loses 20 % of its
// DATA. After 2 h no Beacon comes through for 10 min, or the Gateway restarts. A Client is back with its first new record at the
// application, and confirmed again with its first ACK.
struct Return { double record = 0, ack = 0; };
std::vector<Return> weak_clients_return(bool restart, unsigned seed) {
    constexpr uint32_t kEvent = 7200, kOutage = 600;
    constexpr double kNever = 1e9;
    const double from = restart ? kEvent : kEvent + kOutage;
    Settings s;
    s.registered = s.live = 24;
    s.seconds = kEvent + kOutage + 14400;
    s.warmup = kEvent;
    s.periods = {120, 300};
    s.idleTicks = 4;
    s.driftPpm = 16;
    s.durable = true;
    s.seed = seed;
    s.snr = -13;
    if (restart) s.resets = {{kEvent, 0}};
    else for (uint32_t i = 1; i <= s.live; ++i) s.deaf.push_back({i, kEvent, kEvent + kOutage});
    // Fixed times in bursts: 15 % good with 90 %, the other time 20 %. In the mean 30 %, as for the others.
    soak::Rng rng(seed + 991);
    std::vector<std::vector<bool>> good(s.live + 1u);
    for (auto& times : good) {
        bool now = false;
        for (uint32_t t = 0; t <= s.seconds; t += 15) {
            now = rng.perMille(now ? 945 : 10);  // 4.5 min in the mean.
            times.push_back(now);
        }
    }
    s.channel = [&](size_t sender, size_t receiver, uint64_t start, uint64_t, uint8_t, size_t, float&) {
        if (sender) return rng.perMille(200);
        if (receiver % 2) return rng.perMille(700);
        return rng.perMille(good[receiver][size_t(start / 15000000)] ? 100 : 807);
    };
    Bench bench(s);
    bench.run();
    std::vector<Return> back;
    std::vector<double> records, acks;
    unsigned heard = 0;
    const auto first = [&](const std::vector<uint64_t>& times) {
        for (const auto at : times) if (double(at) / kSecond >= from) return double(at) / kSecond - from;
        return kNever;
    };
    for (uint16_t i = 1; i <= s.live; ++i) {
        back.push_back({first(bench.arrivals(i)), first(bench.acks(i))});
        records.push_back(back.back().record);
        acks.push_back(back.back().ack);
        heard += bench.census(i).heard;
    }
    std::sort(records.begin(), records.end());
    std::sort(acks.begin(), acks.end());
    const auto mean = [&](const std::vector<double>& x) { double sum = 0; for (double v : x) sum += v; return sum / double(x.size()); };
    std::printf("WEAK_RETURN,evidence=HOST_SM,event=%s,seed=%u,heard=%.3f,record_mean_s=%.0f,record_median_s=%.0f,record_last_s=%.0f,"
                "ack_mean_s=%.0f,ack_median_s=%.0f,ack_last_s=%.0f,age=%.3f,late=%u\n", restart ? "restart" : "outage", seed,
                double(heard) / s.live / bench.lists.size() * s.seconds / (s.seconds - s.warmup), mean(records), records[12], records.back(), mean(acks), acks[12],
                acks.back(), bench.age(), bench.lateOrDropped);
    TEST_ASSERT_EQUAL_UINT(0, bench.lateOrDropped);
    return back;
}

// The fixed limits lie above what 12 seeds of 0.4.0-alpha.1 gave: the last Client after 2575 s and 3464 s, in the mean after 611 s and
// 1314 s. They find a Client that stays away. Whether a change makes the return later needs the comparison with the same seeds.
void every_weak_client_returns() {
    if (kScheduleMode != ScheduleMode::ADAPTIVE) return;  // Rotation Mode has no slot for a Client without a Beacon.
    for (const bool restart : {false, true}) {
        double sum = 0;
        const auto back = weak_clients_return(restart, 903001);
        for (const auto& client : back) {
            TEST_ASSERT_TRUE(client.record < 5400);
            TEST_ASSERT_TRUE(client.ack < 10800);
            sum += client.record;
        }
        TEST_ASSERT_TRUE(sum / double(back.size()) < (restart ? 2000 : 1200));
    }
}

// Random faults for two hours, then two hours without: restarts of any board, outages of one Client or of all in both directions, loss,
// and the three at once. All boards keep their records in flash. Bench checks each packet for its slot, its nonce and an overlap.
// At the end every accepted record is at the application or in flash, and each Client was heard in the last hour.
void random_faults(unsigned seed) {
    enum : unsigned { RESTART = 1, OUTAGE = 2, LOSS = 4 };
    constexpr unsigned kKinds[]{RESTART, OUTAGE, LOSS, RESTART | OUTAGE | LOSS, RESTART | OUTAGE};
    constexpr uint32_t kPeriods[]{30, 60, 120, 300, 600}, kFaults = 7200, kQuiet = 7200;
    const unsigned kind = kKinds[seed % 5];
    soak::Rng rng(seed);
    Settings s;
    s.live = uint16_t(1 + rng.below(12));
    s.registered = uint16_t(s.live + rng.below(20));
    s.seconds = kFaults + kQuiet;
    s.warmup = kFaults;
    s.periods.clear();
    for (unsigned i = 0; i < 3; ++i) s.periods.push_back(kPeriods[rng.below(5)]);
    s.driftPpm = rng.below(50);
    s.snr = float(int(rng.below(20)) - 13);
    s.idleTicks = 4;
    s.durable = true;
    s.oldSessions = true;
    s.seed = seed;
    struct Outage { size_t board; uint64_t from, to; };  // Board 0: all.
    std::vector<Outage> outages;
    if (kind & RESTART) {
        for (unsigned i = 2 + rng.below(6); i; --i) {
            const auto at = 60 + rng.below(kFaults - 60);
            s.resets.push_back({at, rng.below(s.live + 1u)});
            if (rng.below(3) == 0) s.resets.push_back({at + rng.below(20), rng.below(s.live + 1u)});  // A second board, or the same one again.
        }
        std::sort(s.resets.begin(), s.resets.end());
    }
    if (kind & OUTAGE)
        for (unsigned i = 1 + rng.below(5); i; --i) {
            const uint64_t from = 60 + rng.below(kFaults - 60);
            outages.push_back({rng.below(2) ? rng.below(s.live + 1u) : 0, from * kSecond, std::min<uint64_t>(kFaults, from + 30 + rng.below(3600)) * kSecond});
        }
    const unsigned beaconLoss = kind & LOSS ? rng.below(400) : 0, dataLoss = kind & LOSS ? rng.below(400) : 0;
    s.channel = [&](size_t sender, size_t receiver, uint64_t start, uint64_t end, uint8_t, size_t, float&) {
        for (const auto& o : outages)
            if (start < o.to && end > o.from && (!o.board || o.board == std::max(sender, receiver))) return true;
        return start < kFaults * kSecond && rng.perMille(sender ? dataLoss : beaconLoss);
    };
    Bench bench(s);
    bench.run();
    const auto waiting = bench.checkRecords();
    double silent = 0;  // The Client whose last delivery lies longest ago.
    for (uint16_t i = 1; i <= s.live; ++i) {
        const auto& times = bench.arrivals(i);
        silent = std::max(silent, s.seconds - (times.empty() ? 0 : double(times.back()) / kSecond));
    }
    std::printf("RANDOM_FAULTS,evidence=HOST_SM,seed=%u,kind=%u,live=%u,resets=%u,outages=%u,beacon_loss=%u,data_loss=%u,data=%u,rescues=%u,"
                "records=%u,repeats=%u,in_flash=%u,refused=%u,grid_overlaps=%u,last_heard_s=%.0f,late=%u\n", seed, kind, unsigned(s.live), unsigned(s.resets.size()),
                unsigned(outages.size()), beaconLoss, dataLoss, bench.data, bench.rescues, bench.distinct, bench.repeats, waiting, bench.refused, bench.gridOverlaps, silent, bench.lateOrDropped);
    std::fflush(stdout);
    TEST_ASSERT_GREATER_THAN_UINT(0, bench.distinct);
    TEST_ASSERT_TRUE_MESSAGE(silent < 3600, "A Client stayed silent after the faults");
    // A Gateway that hears nobody for 4,200 s restarts its radio. This is 560 frames, so it can stop a Beacon on air (radio_supervisor.h).
    TEST_ASSERT_LESS_OR_EQUAL_UINT(bench.gatewayRestarts, bench.lateOrDropped);
}
void random_faults_lose_no_record() {
    for (const unsigned seed : {903203u, 903204u}) {  // The three at once, then restarts with outages.
        soak::soakEntropyCalls = 0;
        random_faults(seed);
    }
}
unsigned faultSeed = 0;
void random_faults_of_one_seed() { random_faults(faultSeed); }

// tools/compare_bench_model.py runs the same scenario here and in the experiment engine.
void scenario_from_the_environment(const char* text) {
    Settings s;
    unsigned registered = 0, live = 0, seconds = 0, warmup = 0, period = 0, duty = 0, seed = 0, durable = 0;
    TEST_ASSERT_EQUAL_INT(9, std::sscanf(text, "%u,%u,%u,%u,%u,%lf,%u,%u,%u", &registered, &live, &seconds, &warmup, &period,
                                         &s.beaconLoss, &duty, &seed, &durable));
    s.registered = uint16_t(registered);
    s.live = uint16_t(live);
    s.seconds = seconds;
    s.warmup = warmup;
    s.periods = {period};
    s.duty = duty;
    s.seed = seed;
    s.durable = durable;
    Bench bench(s);
    bench.run();
    bench.report("scenario");
}
#if ADAPTIVE_LORA_STATIC_TDMA
Settings staticTdmaSettings() {
    Settings settings;
    settings.registered = settings.live = std::size(static_tdma::kClients);
    settings.periods.clear();
    for (const auto& client : static_tdma::kClients) settings.periods.push_back(client.reportMs / 1000);
    return settings;
}

void static_tdma_delivers_with_clocks_at_the_guard_limit() {
    auto settings = staticTdmaSettings();
    settings.seconds = 3750;
    settings.warmup = 60;
    settings.driftPpm = 100;  // Half of the 180 ms guard over the 900 s hold.
    for (unsigned client = 1; client <= settings.live; client += 2)
        settings.deaf.push_back({client, 380, 1230});
    Bench bench(settings);
    bench.run();
    TEST_ASSERT_EQUAL_UINT(0, bench.open + bench.gridOverlaps + bench.lateOrDropped + bench.repeats);
    TEST_ASSERT_GREATER_THAN_UINT(0, bench.recordDuplicates());
    for (unsigned i = 0; i <= settings.live; ++i) {
        TEST_ASSERT_TRUE(bench.busiestHour(i) <= 36);
        const auto status = bench.status(i);
        TEST_ASSERT_NOT_EQUAL(std::string::npos, status.find("event=SCHEDULE_CONFIG"));
        TEST_ASSERT_NOT_EQUAL(std::string::npos, status.find("scheduler=static_tdma,plan_hash="));
        TEST_ASSERT_NOT_EQUAL(std::string::npos, status.find("queue_records=" + std::to_string(static_tdma::kQueueRecords)));
        if (!i) continue;
        TEST_ASSERT_GREATER_THAN_UINT(1, bench.arrivals(i).size());
        TEST_ASSERT_TRUE(bench.acks(i).empty());
        TEST_ASSERT_GREATER_THAN_UINT(1, bench.census(i).received);
    }
}

void static_tdma_waits_without_a_sync_and_recovers_after_resets() {
    constexpr uint64_t kGatewayReset = 1500;
    auto settings = staticTdmaSettings();
    settings.seconds = 2500;
    settings.warmup = 0;
    settings.deaf = {{1, 0, 410}, {2, 380, 1400}};
    settings.resets = {{540, 3}, {kGatewayReset, 0}};
    settings.oldSessions = true;  // Permit overlap only between packets on different session grids.
    Bench bench(settings);
    bench.run();
    TEST_ASSERT_EQUAL_UINT_MESSAGE(0, bench.open, "Open slots");
    TEST_ASSERT_EQUAL_UINT_MESSAGE(0, bench.lateOrDropped, "Operational errors");
    // The volatile Gateway filter starts empty after a reset. The stable run
    // checks its suppression of repeats within one boot.
    TEST_ASSERT_GREATER_THAN_UINT64(410 * kSecond, bench.packets(1).front().first);
    const auto sendsDuring = [&](size_t client, uint64_t from, uint64_t to) {
        const auto& packets = bench.packets(client);
        return std::any_of(packets.begin(), packets.end(), [&](const auto& packet) {
            return packet.first >= from * kSecond && packet.first < to * kSecond;
        });
    };
    TEST_ASSERT_TRUE(sendsDuring(2, 430, 1000));  // An earlier Sync still serves this Client.
    TEST_ASSERT_FALSE(sendsDuring(2, 1290, 1400));
    TEST_ASSERT_TRUE(sendsDuring(2, 1400, 1500));
    TEST_ASSERT_FALSE(sendsDuring(3, 540, 570));
    TEST_ASSERT_TRUE(sendsDuring(3, 570, 1500));
    const auto resetUs = kGatewayReset * kSecond;
    const auto& syncs = bench.packets(0);
    const auto sync = std::find_if(syncs.begin(), syncs.end(), [=](const auto& packet) {
        return packet.first - packet.second >= resetUs;
    });
    TEST_ASSERT_TRUE(sync != syncs.end());
    const auto syncDelay = sync->first - sync->second - resetUs;
    const auto coldStartDelay = syncs.front().first - syncs.front().second;
    TEST_ASSERT_UINT64_WITHIN(kTick, coldStartDelay, syncDelay);
    uint64_t recoveredUs = 0;
    for (unsigned i = 1; i <= settings.live; ++i) {
        const auto& arrivals = bench.arrivals(i);
        const auto first = std::lower_bound(arrivals.begin(), arrivals.end(), sync->first);
        char message[72];
        std::snprintf(message, sizeof(message), "Client %u did not deliver again after Gateway restart", i);
        TEST_ASSERT_TRUE_MESSAGE(first != arrivals.end(), message);
        recoveredUs = std::max(recoveredUs, *first - resetUs);
        TEST_ASSERT_TRUE(bench.acks(i).empty());
    }
    TEST_ASSERT_LESS_THAN_UINT64(static_tdma::kHoldUs, recoveredUs);
    std::printf("STATIC_TDMA_RESTART,clients=%u,first_sync_delay_us=%llu,all_delivered_delay_us=%llu,grid_overlaps=%u\n",
                unsigned(settings.live), static_cast<unsigned long long>(syncDelay),
                static_cast<unsigned long long>(recoveredUs), bench.gridOverlaps);
}

void static_tdma_stops_repeating_a_record_without_an_ack() {
    auto settings = staticTdmaSettings();
    settings.seconds = 1100;
    settings.warmup = 0;
    settings.sampleLimit = 1;
    settings.first.assign(settings.live, 550);
    Bench bench(settings);
    bench.run();
    for (unsigned i = 1; i <= settings.live; ++i) {
        TEST_ASSERT_EQUAL_UINT(static_tdma::kAttemptLimit, bench.packets(i).size());
        TEST_ASSERT_EQUAL_UINT(1, bench.arrivals(i).size());
        TEST_ASSERT_EQUAL_UINT(0, bench.stored(i));
        TEST_ASSERT_TRUE(bench.acks(i).empty());
    }
}

void static_tdma_rejects_a_mismatched_role_before_radio_start() {
    auto settings = staticTdmaSettings();
    settings.configure = [](DeviceConfig& config, size_t i) {
        if (i == 1) ++config.helloIntervalMs;
        if (i == 2) --config.payloadCeiling;
    };
    Bench bench(settings);
    TEST_ASSERT_TRUE(bench.linked(0));
    TEST_ASSERT_FALSE(bench.linked(1));
    TEST_ASSERT_FALSE(bench.linked(2));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, bench.status(1).find("static_tdma_report_interval"));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, bench.status(2).find("static_tdma_payload_ceiling"));

    settings.configure = {};
    --settings.registered;
    --settings.live;
    Bench wrongRegistry(settings);
    TEST_ASSERT_FALSE(wrongRegistry.linked(0));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, wrongRegistry.status(0).find("static_tdma_registry"));

    settings = staticTdmaSettings();
    settings.configure = [](DeviceConfig& config, size_t board) {
        if (!board) config.nodeId = config.gatewayId = 2;
    };
    Bench wrongId(settings);
    TEST_ASSERT_FALSE(wrongId.linked(0));
    TEST_ASSERT_NOT_EQUAL(std::string::npos, wrongId.status(0).find("static_tdma_gateway_id"));
}

void static_tdma_full_queue_sends_fresh_records_and_evicts_oldest_repeat() {
    if constexpr (static_tdma::kQueueRecords == 1) TEST_IGNORE_MESSAGE("Requires the eight-record plan");
    TEST_ASSERT_EQUAL_UINT(2, static_tdma::kAttemptLimit);
    Bench bench(staticTdmaSettings());
    auto& runtime = bench.runtime(1);
    auto& port = FirmwareRuntimeTestAccess::port(runtime);
    auto& queue = PayloadPortTestAccess::queue(port);
    const auto submit = [&](uint8_t sample, SubmitResult expected) {
        TEST_ASSERT_EQUAL_INT(int(expected), int(queue.submit(&sample, 1)));
    };
    const auto send = [&](uint8_t expected) {
        const auto next = PayloadPortTestAccess::candidate(port);
        TEST_ASSERT_TRUE(bool(next));
        TEST_ASSERT_EQUAL_UINT8(expected, next.bytes[kRecordHeaderBytes]);
        MulticlientLinkTestAccess::finish(*FirmwareRuntimeTestAccess::link(runtime), next.token);
    };
    for (uint8_t sample = 1; sample <= 8; ++sample) submit(sample, SubmitResult::QUEUED);
    const auto inFlight = PayloadPortTestAccess::candidate(port);
    TEST_ASSERT_TRUE(bool(inFlight));
    TEST_ASSERT_EQUAL_UINT8(8, inFlight.bytes[kRecordHeaderBytes]);
    PayloadPortTestAccess::start(port, inFlight.token);
    submit(9, SubmitResult::QUEUE_FULL);  // An in-flight record is ineligible for eviction.
    MulticlientLinkTestAccess::finish(*FirmwareRuntimeTestAccess::link(runtime), inFlight.token);
    submit(9, SubmitResult::QUEUED);  // Only 8 has a repeat to evict.
    TEST_ASSERT_EQUAL_UINT(1, queue.counters().evicted);
    const uint8_t held = 10;
    submit(held, SubmitResult::QUEUE_FULL);
    TEST_ASSERT_TRUE(queue.holdSample(&held, 1));
    send(10);  // A fresh held sample is newer than every fresh queued sample.
    send(9);   // The held repeat waits while fresh samples remain.
    for (uint8_t sample = 7; sample; --sample) send(sample);
    send(10);  // When only repeats remain, the held sample is the newest.
    submit(11, SubmitResult::QUEUED);  // Evict 1, the oldest queued repeat.
    TEST_ASSERT_EQUAL_UINT(2, queue.counters().evicted);
    send(11);
    send(11);
    send(9);
    for (uint8_t sample = 7; sample > 1; --sample) send(sample);
    TEST_ASSERT_EQUAL_UINT(0, queue.depth());
    TEST_ASSERT_EQUAL_UINT(0, queue.counters().delivered);
}
#endif

}  // namespace

void setUp() { Serial.reset(); host_clock::set(0); soak::soakEntropyCalls = 0; }
void tearDown() {}

int main() {
#if ADAPTIVE_LORA_STATIC_TDMA
    UNITY_BEGIN();
    RUN_TEST(static_tdma_delivers_with_clocks_at_the_guard_limit);
    RUN_TEST(static_tdma_waits_without_a_sync_and_recovers_after_resets);
    RUN_TEST(static_tdma_stops_repeating_a_record_without_an_ack);
    RUN_TEST(static_tdma_rejects_a_mismatched_role_before_radio_start);
    RUN_TEST(static_tdma_full_queue_sends_fresh_records_and_evicts_oldest_repeat);
    return UNITY_END();
#endif
    if (const char* scenario = std::getenv("ADAPTIVE_LORA_BENCH_SCENARIO")) {
        scenario_from_the_environment(scenario);
        return 0;
    }
    // ADAPTIVE_LORA_WEAK_RETURN=FIRST,LAST gives one line for each seed and event, to compare two versions with the same seeds.
    if (const char* range = std::getenv("ADAPTIVE_LORA_WEAK_RETURN")) {
        unsigned first = 0, last = 0;
        if (std::sscanf(range, "%u,%u", &first, &last) != 2) return 2;
        for (unsigned seed = first; seed <= last; ++seed)
            for (const bool restart : {false, true}) weak_clients_return(restart, seed);
        return 0;
    }
    // ADAPTIVE_LORA_RANDOM_FAULTS=FIRST,LAST runs one test for each seed.
    if (const char* range = std::getenv("ADAPTIVE_LORA_RANDOM_FAULTS")) {
        unsigned last = 0;
        if (std::sscanf(range, "%u,%u", &faultSeed, &last) != 2) return 2;
        UNITY_BEGIN();
        for (; faultSeed <= last; ++faultSeed) RUN_TEST(random_faults_of_one_seed);
        return UNITY_END();
    }
    UNITY_BEGIN();
    RUN_TEST(two_boards_deliver_each_record_once);
    RUN_TEST(clocks_that_differ_by_40_ppm_stay_inside_the_slots);
    RUN_TEST(resets_of_each_role_recover_without_a_second_nonce);
    RUN_TEST(no_limit_uses_the_shortest_span);
    RUN_TEST(a_full_registry_shares_the_channel_by_lists);
    RUN_TEST(periodic_and_random_clients_share_the_channel);
    RUN_TEST(clients_without_a_beacon_use_the_rescue_slot);
    RUN_TEST(a_long_span_is_not_a_lost_link);
    RUN_TEST(hourly_reports_are_no_reason_for_a_radio_restart);
    RUN_TEST(a_gateway_that_hears_nobody_restarts_its_radio_again_and_again);
    RUN_TEST(a_gateway_receiver_that_stops_in_a_silence_comes_back);
    RUN_TEST(a_gateway_receiver_that_stops_before_the_first_data_comes_back);
    RUN_TEST(a_receiver_that_stops_during_an_outage_comes_back);
    RUN_TEST(a_radio_restart_does_not_cut_the_beacon_that_ends_an_outage);
    RUN_TEST(a_transmitter_that_stops_comes_back);
    RUN_TEST(a_transmitter_that_stays_dead_shows_degraded);
    RUN_TEST(a_session_floor_that_was_not_saved_is_saved_later);
    RUN_TEST(the_sampler_loses_no_sample_at_any_phase_of_the_frame);
    RUN_TEST(a_client_with_a_dead_flash_goes_on_sending);
    RUN_TEST(a_full_queue_does_not_hide_the_newest_sample);
    RUN_TEST(a_full_queue_repeats_few_records_to_the_application);
    RUN_TEST(a_held_sample_keeps_the_data_young_without_a_beacon);
    RUN_TEST(accepted_records_keep_a_share_of_the_slots);
    RUN_TEST(a_queue_that_an_outage_filled_empties);
    RUN_TEST(every_weak_client_returns);
    RUN_TEST(random_faults_lose_no_record);
    return UNITY_END();
}
