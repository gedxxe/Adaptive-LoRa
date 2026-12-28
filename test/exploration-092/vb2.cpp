// SPDX-License-Identifier: GPL-3.0-only
// The complete FirmwareRuntime of one Gateway and several Clients over a modeled channel. Each board has its
// own clock, flash and radio. The tests check what the protocol promises between boards: each record arrives
// once, scheduled packets never overlap, no board exceeds its airtime limit and no nonce repeats. The channel
// is a model, never RF evidence.
#include <Arduino.h>
#include <esp_system.h>
#include <unity.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <map>
#include <memory>
#include <set>
#include <vector>
#include "app/firmware_runtime.h"
#include "app/record_filter.h"
#include "<SCRATCH>/tree/test/support/fault_storage.h"
#include "<SCRATCH>/tree/test/support/soak_network.h"

using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;
using namespace adaptive_lora::test;
namespace v9 = adaptive_lora::beacon_frame::v9;

namespace {
struct Settings {
    uint16_t registered = 2, live = 2;  // Clients in the registry and Clients that exist.
    uint32_t seconds = 3600, warmup = 600;
    std::vector<uint32_t> periods{60};  // Report period in seconds, repeated over the Clients.
    double beaconLoss = 0, dataLoss = 0;
    double driftPpm = 0;                // The Clients alternate between + and - this value.
    float snr = 6;
    uint64_t seed = 1;
    std::vector<std::pair<uint32_t, uint16_t>> resets;  // Second and board, 0 is the Gateway.
    bool duty = true;                   // 1 % for each board, else no limit.
    bool durable = false;               // The factory default keeps every record in flash. Else the newest ones in RAM.
};

struct Radio final : RadioHardware {
    uint8_t sf = phy::dataSf;
    bool rx = false, tx = false, fresh = false;
    uint64_t rxSince = 0, txStart = 0, txEnd = 0, irqAt = 0;
    uint32_t flags = 0;
    uint8_t in[kRadioPacketLimit]{}, out[kRadioPacketLimit]{};
    size_t inLength = 0, outLength = 0;
    float snr = 0;

    static uint64_t now() { return uint64_t(esp_timer_get_time()); }
    int16_t begin(const phy::RfSettings&) override { *this = Radio{}; return 0; }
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
        tx = fresh = true;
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

    uint64_t local(uint64_t t) const { return uint64_t(double(t - bootAt) * rate); }
    uint64_t real(uint64_t at) const { return bootAt + uint64_t(double(at) / rate); }
};

struct Source {
    uint64_t period = 0, next = 0, newest = 0, since = 0;
    double area = 0;
    unsigned generated = 0;
    std::set<uint32_t> delivered, accepted; std::map<uint32_t,uint64_t> at; unsigned again=0;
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
            config.workload = Workload::APPLICATION;
            config.site = attenuatedSite();
            if (s_.duty) {
                config.site = {regulatory::ProfileId::ID_920_923, 1, 30, 0, false};
                config.site.revision = regulatory::find(config.site.profile)->revision;
            } else config.rf.frequencyKhz = 915000;
            board.nvs.provision(config, s_.registered);
            if (i) board.rate = 1 + (i % 2 ? 1 : -1) * s_.driftPpm * 1e-6;
            boot(i, i ? 1000ull * phase.below(3000) : 0);
            if (!i) continue;
            auto& source = sources_[i];
            source.period = s_.periods[(i - 1u) % s_.periods.size()] * kSecond;
            source.next = 20 * kSecond + 1000ull * phase.below(uint32_t(source.period / 1000));
        }
    }

    void run() {
        const uint64_t end = s_.seconds * kSecond;
        size_t reset = 0;
        for (uint64_t t = kTick; t < end; t += kTick) {
            now_ = t;
            if (reset < s_.resets.size() && t >= s_.resets[reset].first * kSecond) boot(s_.resets[reset++].second, t);
            for (uint16_t i = 1; i <= s_.live; ++i) generate(i, t);
            for (size_t i = 0; i < boards_.size(); ++i) {
                auto& board = *boards_[i];
                if (t < board.bootAt) continue;
                enter(board, t);
                board.runtime->loop();
                scanLog(Serial.output);
            }
            for (size_t i = 0; i < boards_.size(); ++i) {
                auto& radio = boards_[i]->radio;
                if (radio.fresh) launch(i);
            }
            finishAir(t);
        }
        for (auto& entry : sources_) advanceAge(entry.second, end);
    }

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
                    "refused=%u,beacons=%u,data=%u,open=%u,open_collisions=%u,duplicates=%u,gateway_busiest_hour_s=%.2f\n",
                    name, unsigned(s_.registered), unsigned(s_.live), static_cast<unsigned long>(s_.seconds),
                    static_cast<unsigned long long>(s_.seed), age(), delivery(), refused, beacons, data, open, collisions,
                    unsigned(sink_.counters().duplicates), airtime_.count(0) ? busiestHour(0) : 0.0);
    }

    unsigned beacons = 0, data = 0, open = 0, collisions = 0, lateOrDropped = 0, refused = 0, restarts = 0;

    void audit(const char* name) {
        for (auto& e : sources_) {
            auto& q = e.second; StoredRecord rec[8]; std::set<uint32_t> held;
            const auto n = boards_[e.first]->store->load(rec, 8);
            for (size_t k = 0; k < n && k < 8; ++k) held.insert(get32(rec[k].bytes + 8));
            unsigned lost = 0; double longest = 0, oldest = 0; std::vector<double> waits;
            for (auto a : q.accepted) {
                if (!q.at.count(a)) { if (held.count(a)) oldest = std::max(oldest, now_ / 1e6 - a / 1e3); else ++lost; }
                else { waits.push_back(q.at[a] / 1e6 - a / 1e3); longest = std::max(longest, waits.back()); }
            }
            std::sort(waits.begin(), waits.end());
            std::printf("AUDIT,%s,client=%u,accepted=%zu,app_got=%zu,twice=%u,lost=%u,held=%zu,oldest_held_s=%.0f,median_wait_s=%.0f,longest_wait_s=%.0f\n",
                name, unsigned(e.first), q.accepted.size(), q.at.size(), q.again, lost, n, oldest, waits.empty() ? -1 : waits[waits.size() / 2], longest);
        }
    }

private:
    static constexpr uint64_t kSecond = 1000000;
    static constexpr uint32_t kTick = 4000;

    struct Packet {
        size_t sender;
        uint64_t start, end;
        uint8_t sf;
        bool open, collided = false;
    };

    void enter(Board& board, uint64_t t) {
        host_clock::set(board.local(t));
        Serial.reset();
        Serial.capacity = 4096;
    }
    void boot(size_t i, uint64_t t) {
        auto& board = *boards_[i];
        board.runtime.reset();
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
        if (t < source.next || t < board.bootAt) return;
        uint8_t bytes[26]{};
        put16(bytes, uint16_t(i + 1));
        put32(bytes + 2, uint32_t(source.next / 1000));
        enter(board, t);
        const auto next = source.next + source.period;
        const auto result = board.runtime->submitPayload(bytes, sizeof(bytes));
        if (s_.durable && result == SubmitResult::BUSY) return;  // A flash write waits for a quiet time.
        if (s_.durable && result == SubmitResult::QUEUE_FULL) {
            board.runtime->skipSample();
            ++refused;
        } else TEST_ASSERT_EQUAL_INT(int(SubmitResult::QUEUED), int(result));
        if (result == SubmitResult::QUEUED) { source.accepted.insert(uint32_t(source.next/1000)); }
        board.runtime->setNextSampleAt(board.local(next));
        if (source.next >= s_.warmup * kSecond) ++source.generated;
        source.next = next;
    }

    static SinkResult store(void* context, const PayloadDelivery& packet) {
        auto& bench = *static_cast<Bench*>(context);
        const auto client = uint16_t(packet.source - 1);
        TEST_ASSERT_EQUAL_UINT8(26, packet.size);
        TEST_ASSERT_EQUAL_UINT16(packet.source, get16(packet.bytes));
        auto& source = bench.sources_.at(client);
        const auto made = get32(packet.bytes + 2);
        if (!bench.seen_[client].insert(made).second) { ++source.again; const auto when = source.at[made]; unsigned newer = 0; for (auto& x : source.at) newer += x.second > when; std::printf("AGAIN client=%u after_s=%.0f newer_accepted=%u\n", unsigned(client), (bench.now_ - when) / 1e6, newer); return SinkResult::DUPLICATE; }
        source.at[made]=bench.now_;  // After a Gateway reset only.
        if (made * 1000ull >= bench.s_.warmup * kSecond) source.delivered.insert(made);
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
        Packet packet{i, board.real(radio.txStart), board.real(radio.txEnd), radio.sf, !beacon && v9::openSlot(radio.out[20])};
        beacon ? ++beacons : ++data;
        open += packet.open;
        for (auto& other : air_) {
            if (packet.start >= other.end) continue;
            TEST_ASSERT_TRUE_MESSAGE(packet.open && other.open, "Two packets overlap outside the open slots");
            packet.collided = other.collided = true;
            ++collisions;
        }
        // The nonce of DATA has the session, the frame, the Client boot, the Client and the slot.
        if (!beacon) {
            std::vector<uint8_t> nonce(radio.out, radio.out + kHeaderSize);
            TEST_ASSERT_TRUE_MESSAGE(nonces_.insert(nonce).second, "A Client used one nonce twice");
        }
        airtime_[i].push_back({packet.end, uint32_t(packet.end - packet.start)});
        air_.push_back(packet);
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
                const bool listened = radio.rx && !radio.flags && radio.sf == packet.sf &&
                    radio.rxSince <= board.local(packet.start) + 1000;
                const bool lost = rng_.next() / 4294967296.0 < (beacon ? s_.beaconLoss : s_.dataLoss);
                if (!listened || lost || packet.collided) continue;
                std::memcpy(radio.in, sender.out, sender.outLength);
                radio.inLength = sender.outLength;
                radio.flags = radio_irq::rxDone | radio_irq::headerValid;
                radio.irqAt = board.local(packet.end);
                radio.snr = s_.snr;
            }
        }
    }

    void scanLog(const std::string& output) {
        for (const char* word : {"security_launch_late", "radio_launch_late", "completion_missing", "seal_failed"})
            if (output.find(word) != std::string::npos) ++lateOrDropped;
        for (size_t at = 0; (at = output.find("event=RADIO_RESTART", at)) != std::string::npos; ++at) ++restarts;
    }

    const Settings s_;
    soak::Rng rng_;
    uint64_t now_ = 0;
    RecordSink sink_;
    std::vector<std::unique_ptr<Board>> boards_;
    std::map<uint16_t, Source> sources_;
    std::vector<Packet> air_;
    std::map<uint16_t, std::set<uint32_t>> seen_;
    std::set<std::vector<uint8_t>> nonces_;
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
}  // namespace

void setUp() { Serial.reset(); host_clock::set(0); }
void tearDown() {}

int main(int argc, char** argv) {
    // registered live seconds period beaconLoss dataLoss seed duty resetsEveryS(0 none) resetGateway
    UNITY_BEGIN();
    Settings s; s.registered = atoi(argv[1]); s.live = atoi(argv[2]); s.seconds = atoi(argv[3]); s.periods = {uint32_t(atoi(argv[4]))};
    s.beaconLoss = atof(argv[5]); s.dataLoss = atof(argv[6]); s.seed = atoi(argv[7]); s.duty = atoi(argv[8]); s.durable = true;
    const unsigned every = atoi(argv[9]); const bool gw = atoi(argv[10]);
    for (unsigned t = every, k = 0; every && t < s.seconds - 1800; t += every, ++k) s.resets.push_back({t, uint16_t(gw && k % 3 == 2 ? 0 : 1 + k % s.live)});
    Bench bench(s); bench.run(); bench.report("x"); bench.audit(argv[11]);
    return 0;
}
