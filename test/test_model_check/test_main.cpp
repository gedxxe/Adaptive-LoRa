// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Explore bounded sequences through the production span queue and port.
// Check candidate identity, independent attempt outcomes, accounting and
// durability after each step. ADAPTIVE_LORA_MODEL_DEPTH raises the bound.
#include <Arduino.h>
#include <unity.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include "app/payload_queue.h"
#include "../support/link_pair.h"

using namespace adaptive_lora;

#ifndef ADAPTIVE_LORA_MODEL_DEPTH
#define ADAPTIVE_LORA_MODEL_DEPTH 7
#endif

namespace {
constexpr unsigned kDepth = ADAPTIVE_LORA_MODEL_DEPTH;
enum Op : uint8_t {
    SUBMIT, SERVICE, READ_ONLY, START, ACCEPT, MISSING, UNKNOWN, NOT_ADMITTED, ACCEPT_NEWEST, FOREIGN, OP_COUNT
};
const char* const kOpNames[] = {"submit", "service", "read_only", "start", "accept", "missing", "unknown",
                                "not_admitted", "accept_newest", "foreign"};

struct MemoryStore final : RecordStore {
    StoredRecord items[kPayloadQueueDepth]{};
    size_t count = 0;
    size_t capacity = 2;
    bool update(uint8_t drop, const StoredRecord* add) override {
        size_t kept = 0;
        for (size_t i = 0; i < count; ++i) kept += !((drop >> i) & 1u);
        if ((drop >> count) || (!drop && !add) || (add && kept >= capacity)) return false;
        kept = 0;
        for (size_t i = 0; i < count; ++i) if (!((drop >> i) & 1u)) items[kept++] = items[i];
        count = kept;
        if (add) items[count++] = *add;
        return true;
    }
    size_t load(StoredRecord*, size_t) override { return 0; }
};

struct Config {
    const char* name;
    QueueSettings settings;
    size_t storeCapacity;
};

// An attempt is identified by the sample we observed at START and the
// token given to the link. Check outcomes against that observation.
struct Run {
    const Config& config;
    MemoryStore store;
    PayloadPort port;
    PayloadQueue queue;
    uint8_t nextId = 1;
    uint8_t newestQueued = 0;
    uint32_t tokens[kDepth + 1]{};
    bool accepted[kDepth + 1]{}, notAdmitted[kDepth + 1]{};
    unsigned onAir = 0, acknowledgements = 0;
    char trace[256]{};

    explicit Run(const Config& c) : config(c) {
        store.capacity = c.storeCapacity;
        TEST_ASSERT_TRUE(queue.begin(c.settings, 32, 0x51, durable() ? &store : nullptr));
        queue.serviceSpan(port, 0, false);
    }

    bool durable() const { return config.settings.policy == QueuePolicy::STORE_AND_FORWARD; }

    void check(bool condition, const char* what) {
        if (condition) return;
        char message[400];
        std::snprintf(message, sizeof(message), "%s: %s after [%s]", config.name, what, trace);
        TEST_FAIL_MESSAGE(message);
    }

    uint8_t flight(bool newest = false) const {
        uint8_t selected = 0;
        for (uint8_t id = 1; id < nextId; ++id)
            if (tokens[id] && (!selected || newest)) selected = id;
        return selected;
    }

    bool apply(Op op) {
        std::snprintf(trace + std::strlen(trace), sizeof(trace) - std::strlen(trace), "%s%s",
                      trace[0] ? " " : "", kOpNames[op]);
        const auto before = queue.counters();
        const auto oldDepth = queue.depth();
        bool changed = true;
        switch (op) {
            case SUBMIT: {
                const uint8_t id = nextId++;
                const auto result = queue.submit(&id, 1);
                const auto& c = queue.counters();
                check((result == SubmitResult::QUEUED) == (c.submitted == before.submitted + 1),
                      "submitted counts exactly the QUEUED samples");
                check((result == SubmitResult::QUEUE_FULL) == (c.rejectedFull == before.rejectedFull + 1),
                      "rejectedFull counts exactly the QUEUE_FULL samples");
                check((result == SubmitResult::STORE_FAILED) == (c.storeFailed == before.storeFailed + 1),
                      "storeFailed counts exactly the STORE_FAILED samples");
                if (result == SubmitResult::QUEUED) {
                    newestQueued = id;
                    if (oldDepth && oldDepth == onAir &&
                        (c.evicted > before.evicted || c.superseded > before.superseded)) {
                        const auto evicted = flight();
                        const auto stale = tokens[evicted];
                        tokens[evicted] = 0;
                        --onAir;
                        const auto delivered = c.delivered;
                        PayloadPortTestAccess::end(port, stale, PayloadResult::ACCEPTED);
                        check(c.delivered == delivered, "an ACK for an evicted record changes no delivery counter");
                    }
                }
                break;
            }
            case SERVICE:
            case READ_ONLY: {
                const auto beforeCount = store.count;
                queue.serviceSpan(port, 0, op == SERVICE);
                if (op == READ_ONLY) check(store.count == beforeCount, "read-only service never removes records");
                changed = store.count != beforeCount;
                break;
            }
            case START: {
                const auto record = PayloadPortTestAccess::candidate(port);
                if (!record) return false;
                const auto id = record.bytes[kRecordHeaderBytes];
                check(id < nextId && !tokens[id] && !accepted[id], "candidate is available before TX");
                tokens[id] = record.token;
                ++onAir;
                PayloadPortTestAccess::start(port, record.token);
                break;
            }
            case ACCEPT:
            case MISSING:
            case UNKNOWN:
            case NOT_ADMITTED:
            case ACCEPT_NEWEST: {
                const auto id = flight(op == ACCEPT_NEWEST);
                if (!id || (op == ACCEPT_NEWEST && onAir == 1)) return false;
                const PayloadResult results[] = {PayloadResult::ACCEPTED, PayloadResult::MISSING,
                    PayloadResult::UNKNOWN, PayloadResult::NOT_ADMITTED, PayloadResult::ACCEPTED};
                const auto result = results[op - ACCEPT];
                if (result == PayloadResult::ACCEPTED) {
                    check(!accepted[id], "no sample is delivered twice");
                    accepted[id] = true;
                    ++acknowledgements;
                } else if (result == PayloadResult::NOT_ADMITTED) {
                    notAdmitted[id] = true;
                }
                PayloadPortTestAccess::end(port, tokens[id], result);
                tokens[id] = 0;
                --onAir;
                break;
            }
            case FOREIGN: {
                const uint8_t foreign = 200;
                check(port.submit(&foreign, 1) == SubmitResult::BUSY, "attached port refuses a foreign producer");
                changed = false;
                break;
            }
            default:
                changed = false;
        }
        invariants();
        return changed;
    }

    void invariants() {
        const auto& c = queue.counters();
        const uint32_t out = c.delivered + c.superseded + c.evicted + c.expired + c.notAdmitted + queue.depth();
        check(c.submitted + c.restored == out, "every accepted sample leaves through exactly one counter");
        check(queue.depth() <= config.settings.capacity, "depth stays within the configured bound");
        check(c.highWater >= queue.depth(), "highWater covers the depth");
        check(queue.inFlight() == (onAir != 0), "attempts stay in flight until settlement or eviction");
        unsigned pendingAcks = 0;
        if (durable()) {
            check(store.count == queue.depth(), "the durable store holds exactly the queued records");
            for (size_t i = 0; i < store.count; ++i) pendingAcks += accepted[store.items[i].bytes[kRecordHeaderBytes]];
        }
        check(c.delivered + pendingAcks == acknowledgements, "deliveries correspond exactly to acknowledged samples");
        const auto record = PayloadPortTestAccess::candidate(port);
        if (record) {
            const auto id = record.bytes[kRecordHeaderBytes];
            check(id < nextId && !tokens[id] && !accepted[id] && !notAdmitted[id],
                  "a pending or terminal attempt never returns as a candidate");
            if (config.settings.policy == QueuePolicy::LATEST_VALUE && config.settings.capacity == 1)
                check(id == newestQueued, "LATEST_VALUE selects the newest waiting record");
        }
    }
};

unsigned long g_states = 0;

void explore(const Config& config, std::vector<Op>& prefix) {
    if (prefix.size() == kDepth) return;
    for (uint8_t candidate = 0; candidate < OP_COUNT; ++candidate) {
        prefix.push_back(Op(candidate));
        Run run(config);
        bool changed = true;
        for (size_t i = 0; i < prefix.size() && changed; ++i) changed = run.apply(prefix[i]);
        ++g_states;
        if (changed) explore(config, prefix);
        prefix.pop_back();
    }
}

void exploreConfig(const Config& config) {
    std::vector<Op> prefix;
    const unsigned long before = g_states;
    explore(config, prefix);
    std::printf("MODEL_CHECK,config=%s,depth=%u,sequences=%lu\n", config.name, kDepth, g_states - before);
}

QueueSettings settings(QueuePolicy policy, OverflowRule overflow, uint8_t attemptLimit) {
    QueueSettings s;
    s.policy = policy;
    s.overflow = overflow;
    s.capacity = 2;
    s.attemptLimit = attemptLimit;
    return s;
}

void latest_value_invariants_hold_for_every_bounded_sequence() {
    auto config = settings(QueuePolicy::LATEST_VALUE, OverflowRule::REJECT_NEW, 2);
    exploreConfig({"latest_value", config, 0});
    config.capacity = 1;
    exploreConfig({"latest_value_single", config, 0});
}
void ordered_reject_new_invariants_hold_for_every_bounded_sequence() {
    exploreConfig({"ordered_reject_new", settings(QueuePolicy::ORDERED, OverflowRule::REJECT_NEW, 2), 0});
}
void ordered_drop_oldest_invariants_hold_for_every_bounded_sequence() {
    exploreConfig({"ordered_drop_oldest", settings(QueuePolicy::ORDERED, OverflowRule::DROP_OLDEST, 2), 0});
}
void store_and_forward_invariants_hold_for_every_bounded_sequence() {
    exploreConfig({"store_and_forward", settings(QueuePolicy::STORE_AND_FORWARD, OverflowRule::REJECT_NEW, 0), 2});
    exploreConfig({"store_and_forward_small_store",
                   settings(QueuePolicy::STORE_AND_FORWARD, OverflowRule::REJECT_NEW, 0), 1});
}
}  // namespace

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(latest_value_invariants_hold_for_every_bounded_sequence);
    RUN_TEST(ordered_reject_new_invariants_hold_for_every_bounded_sequence);
    RUN_TEST(ordered_drop_oldest_invariants_hold_for_every_bounded_sequence);
    RUN_TEST(store_and_forward_invariants_hold_for_every_bounded_sequence);
    std::printf("MODEL_CHECK,total_sequences=%lu\n", g_states);
    return UNITY_END();
}
