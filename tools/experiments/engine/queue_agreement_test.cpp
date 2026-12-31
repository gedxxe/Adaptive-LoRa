// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Compare the model's queue decisions to the production durable payload port.
#define main experimentCommand
#include "lora_experiment.cpp"
#undef main
#include <cassert>
#include <random>

namespace adaptive_lora {
struct PayloadPortTestAccess {
    static auto candidate(PayloadPort& port, bool rescue, uint8_t ceiling) { return port.candidate(rescue, ceiling); }
    static void start(PayloadPort& port, uint32_t token, bool rescue) { port.startAttempt(token, rescue); }
    static void end(PayloadPort& port, uint32_t token, PayloadResult result, uint8_t refusedCeiling = 0) {
        port.endAttempt(token, result, refusedCeiling);
    }
};
}  // namespace adaptive_lora

namespace experiment {
using namespace adaptive_lora;

struct MemoryStore final : RecordStore {
    std::vector<StoredRecord> records;
    bool update(uint8_t drop, const StoredRecord* add) override {
        for (size_t i = records.size(); i > 0; --i)
            if (drop & (1u << (i - 1))) records.erase(records.begin() + i - 1);
        if (add) records.push_back(*add);
        return true;
    }
    size_t load(StoredRecord* dest, size_t capacity) override {
        std::copy_n(records.begin(), std::min(capacity, records.size()), dest);
        return records.size();
    }
};

struct QueueAgreement {
    static Scenario scenario(uint8_t ceiling) {
        Scenario s;
        s.periodA = 60;
        s.clients = 1;
        s.queueDepth = 8;
        s.ceiling = ceiling;
        s.newestFirst = s.holdNewest = s.countRefused = s.wireV9 = true;
        s.keepSample = true;
        s.heldTurns = PayloadQueue::kTurnsAfterHeld;
        s.hours = 24;
        return s;
    }
    Scenario config;
    CsvFile disabled{"", "", "", false};
    Environment env{config, kSfPolicies[0], 892001, disabled};
    V8Scheduled engine{env, Access::ADAPTIVE};
    V8Scheduled::Client& client = engine.clients_[0];
    MemoryStore store;
    PayloadPort port;
    PayloadQueue queue;
    std::vector<std::pair<uint32_t, uint64_t>> attempts;
    uint64_t serial = 0;
    uint32_t stream = 1;
    unsigned sent = 0;

    explicit QueueAgreement(uint8_t ceiling = 64) : config(scenario(ceiling)) {
        restore();
    }
    void restore() {
        QueueSettings settings;
        settings.policy = QueuePolicy::STORE_AND_FORWARD;
        settings.attemptLimit = 0;
        settings.retainNotAdmitted = true;
        const bool started = queue.begin(settings, 64, stream, &store);
        assert(started);
        queue.serviceSpan(port, 0, true);
        client.resetBoot = node().boot;
    }
    Node& node() { return env.nodes[0]; }
    void reset() {
        queue = PayloadQueue{};
        port = PayloadPort{};
        attempts.clear();
        client = V8Scheduled::Client{};
        node().reset(config, serial);
        ++stream;
        restore();
    }
    void generate(unsigned size = 32) {
        Sample sample;
        sample.serial = ++serial;
        sample.bytes = size;
        node().store(config, sample);
        uint8_t bytes[64]{};
        std::memcpy(bytes, &sample.serial, sizeof sample.serial);
        const auto result = queue.submit(bytes, size - kRecordHeaderBytes);
        const bool taken = result == SubmitResult::QUEUE_FULL ? queue.holdSample(bytes, size - kRecordHeaderBytes)
                                                              : result == SubmitResult::QUEUED;
        assert(taken);
    }
    template <typename Candidate>
    static uint64_t id(const Candidate& chosen) {
        uint64_t id = 0;
        if (chosen) std::memcpy(&id, chosen.bytes + kRecordHeaderBytes, sizeof id);
        return id;
    }
    auto compare(bool rescue, uint8_t ceiling = 64) {
        const auto model = engine.choose(node(), client, rescue, ceiling);
        const auto firm = PayloadPortTestAccess::candidate(port, rescue, ceiling);
        if (model.serial != id(firm)) {
            std::printf("mismatch after %llu generations and %u sends: model=%llu firmware=%llu rescue=%d\n",
                (unsigned long long) serial, sent, (unsigned long long) model.serial, (unsigned long long) id(firm), rescue);
            std::exit(1);
        }
        return std::make_pair(model, firm);
    }
    void slot(bool rescue, bool allowed = true) {
        const auto [model, firm] = compare(rescue);
        if (!firm || !allowed) return;
        if (attempts.size() == bf::v10::kMaxClientAttempts) {
            PayloadPortTestAccess::end(port, attempts.front().first, PayloadResult::UNKNOWN);
            attempts.erase(attempts.begin());
        }
        PayloadPortTestAccess::start(port, firm.token, rescue);
        attempts.push_back({firm.token, model.serial});
        client.attempt.serial = model.serial;
        engine.rememberAttempt(node(), client, model, rescue);
        ++sent;
    }

    void refuseTableSize(uint8_t ceiling) {
        const auto [model, firm] = compare(false, ceiling);
        assert(model.bytes > ceiling && firm.size > ceiling);
        const auto initialSourceTime = node().source.next();
        FrameStats stats;
        double radioFree = 0;
        engine.data(1, 1, bf::Entry{0, 7, ceiling}, 0, 0, 0, true, radioFree, stats);
        assert(stats.dataTx == 0 && node().source.next() == initialSourceTime);
        PayloadPortTestAccess::end(port, firm.token, PayloadResult::NOT_ADMITTED, ceiling);
    }

    void refuseOpenSize(bool rescue) {
        const auto [model, firm] = compare(rescue, config.ceiling);
        assert(model.bytes > config.ceiling && firm.size > config.ceiling);
        const auto initialSourceTime = node().source.next();
        const auto sample = engine.openSample(0, 0, rescue ? bf::v10::kRescueSf : multiclient::kControlSf);
        assert(!sample.serial && node().source.next() == initialSourceTime);
        PayloadPortTestAccess::end(port, firm.token, PayloadResult::NOT_ADMITTED, config.ceiling);
        assert(compare(rescue, config.ceiling).first.serial == 1);
    }

    void feedback(std::mt19937& random) {
        for (auto [token, record] : attempts) {
            const bool ack = random() % 4 != 0;
            PayloadPortTestAccess::end(port, token, ack ? PayloadResult::ACCEPTED : PayloadResult::MISSING);
            if (ack) node().finish(record);
        }
        attempts.clear();
        engine.endSpan(node(), client);
        queue.serviceSpan(port, serial, true);
    }
};

}  // namespace experiment

int main() {
    {
        experiment::QueueAgreement trace;
        trace.generate(32);
        trace.generate(48);
        trace.refuseTableSize(32);
        assert(trace.compare(false, 32).first.serial == 1);
        assert(trace.compare(true, 32).first.serial == 1);
        assert(trace.compare(false, 64).first.serial == 2);
    }
    {
        // With three records the turn of a newest one that is too large goes to the line, not to the second newest.
        experiment::QueueAgreement trace;
        trace.generate(32);
        trace.generate(32);
        trace.generate(48);
        trace.refuseTableSize(32);
        assert(trace.compare(false, 32).first.serial == 1);
        assert(trace.compare(true, 32).first.serial == 1);
        assert(trace.compare(false, 64).first.serial == 3);
    }
    for (const bool rescue : {false, true}) {
        experiment::QueueAgreement trace{32};
        trace.generate(32);
        trace.generate(48);
        trace.refuseOpenSize(rescue);
    }
    for (const uint32_t seed : {903001u, 903002u, 903003u, 903004u}) {
        experiment::QueueAgreement trace;
        std::mt19937 random(seed);
        std::printf("queue trace seed %u\n", seed);
        for (int event = 0; event < 30000; ++event) {
            const auto op = random() % 100;
            if (op < 35) trace.generate();
            else if (op < 45) trace.feedback(random);
            else if (op == 45) trace.reset();
            else trace.slot(op >= 80, op % 7 != 0);
            trace.compare(false);
            trace.compare(true);
        }
    }

    // Send all stored records, then fill and overflow the attempt list with replaced held samples.
    // The next slot has only the newly released stored record.
    constexpr auto depth = adaptive_lora::kPayloadQueueDepth;
    constexpr auto attemptCapacity = adaptive_lora::beacon_frame::v10::kMaxClientAttempts;
    experiment::QueueAgreement longGap;
    for (unsigned i = 0; i < depth; ++i) longGap.generate();
    for (unsigned i = 0; i < depth; ++i) longGap.slot(true);
    for (unsigned i = depth; i <= attemptCapacity; ++i) {
        longGap.generate();
        longGap.slot(true);
    }
    const unsigned sends = longGap.sent;
    longGap.slot(true);
    assert(longGap.sent == sends + 1);
}
