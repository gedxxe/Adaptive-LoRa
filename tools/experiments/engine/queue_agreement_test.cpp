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
    static auto candidate(PayloadPort& port, bool rescue) { return port.candidate(rescue); }
    static void start(PayloadPort& port, uint32_t token, bool rescue) { port.startAttempt(token, rescue); }
    static void end(PayloadPort& port, uint32_t token, PayloadResult result) { port.endAttempt(token, result); }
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
    static Scenario scenario() {
        Scenario s;
        s.periodA = 60;
        s.clients = 1;
        s.queueDepth = 8;
        s.newestFirst = s.holdNewest = s.countRefused = s.wireV9 = true;
        s.heldTurns = PayloadQueue::kTurnsAfterHeld;
        s.hours = 24;
        return s;
    }
    Scenario config = scenario();
    CsvFile disabled{"", "", "", false};
    Environment env{config, kSfPolicies[0], 892001, disabled};
    V8Scheduled engine{env, Access::ADAPTIVE};
    V8Scheduled::Client client;
    MemoryStore store;
    PayloadPort port;
    PayloadQueue queue;
    std::vector<std::pair<uint32_t, uint64_t>> attempts;
    uint64_t serial = 0;
    unsigned sent = 0;

    QueueAgreement() {
        QueueSettings settings;
        settings.policy = QueuePolicy::STORE_AND_FORWARD;
        settings.attemptLimit = 0;
        settings.retainNotAdmitted = true;
        const bool started = queue.begin(settings, 64, 1, &store);
        assert(started);
        queue.serviceSpan(port, 0, true);
    }
    Node& node() { return env.nodes[0]; }
    void generate() {
        constexpr unsigned size = 32;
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
    void slot(bool rescue, bool allowed = true) {
        const auto model = engine.choose(node(), client, rescue);
        const auto firm = PayloadPortTestAccess::candidate(port, rescue);
        if (model.serial != id(firm)) {
            std::printf("mismatch after %llu generations and %u sends: model=%llu firmware=%llu rescue=%d\n",
                (unsigned long long) serial, sent, (unsigned long long) model.serial, (unsigned long long) id(firm), rescue);
            std::exit(1);
        }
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
    experiment::QueueAgreement randomTrace;
    std::mt19937 random(892001);
    for (int event = 0; event < 50000; ++event) {
        for (unsigned n = random() % 4; n > 0; --n) randomTrace.generate();
        if (random() % 5 == 0) randomTrace.feedback(random);
        const bool rescue = random() % 3 == 0;
        const bool admitted = random() % 7 != 0;
        randomTrace.slot(rescue, admitted);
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
