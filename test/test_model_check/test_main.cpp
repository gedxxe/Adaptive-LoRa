// SPDX-License-Identifier: GPL-3.0-only
// Bounded exhaustive exploration of the production PayloadQueue in front of
// the production PayloadPort (iteration 060, docs/en/CI.md). Every sequence
// of up to kDepth operations from the alphabet below runs from a fresh state
// for each queue policy, and invariants are checked after every step. An
// operation that changes nothing in a state ends that branch. The oracles
// are properties of the documented contract, not a second queue model:
// - every accepted sample leaves through exactly one counter;
// - depth stays within the policy bound, and a durable queue's store holds
//   exactly the queued records;
// - a DATA-committed sample in the port never changes (ERR-109);
// - another submitter's sample in the port is never replaced;
// - LATEST_VALUE: after a pump an uncommitted queue sample in the port is the
//   newest accepted value (ERR-109);
// - no sample is delivered twice, deliveries keep submission order, and a
//   delivery is counted only for the queue's own sample.
// ADAPTIVE_LORA_MODEL_DEPTH raises the bound in the nightly run.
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
constexpr uint8_t kForeign = 200;  // Sample IDs from another submitter start here.

enum Op : uint8_t {
    SUBMIT, PUMP, COMMIT, UNCOMMIT, ACCEPT, MISSING, UNKNOWN, NOT_ADMITTED, FOREIGN, OP_COUNT
};
const char* const kOpNames[] = {"submit", "pump", "commit", "uncommit", "accept", "missing", "unknown",
                                "not_admitted", "foreign"};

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

// One run of a sequence with the facts the oracles need.
struct Run {
    const Config& config;
    MemoryStore store;
    PayloadPort port;
    PayloadQueue queue;
    uint8_t nextId = 1, nextForeign = kForeign;
    uint8_t newestQueued = 0;   // Newest sample ID that submit() accepted.
    uint8_t lastDelivered = 0;  // Newest ID counted as delivered.
    bool delivered[256]{};
    bool committed = false;
    uint8_t committedId = 0;
    uint8_t acceptedId = 0;  // Port sample finished ACCEPTED, not yet settled by a pump.
    bool acceptedForeign = false;
    char trace[256]{};

    explicit Run(const Config& c) : config(c) {
        store.capacity = c.storeCapacity;
        const bool durable = c.settings.policy == QueuePolicy::STORE_AND_FORWARD;
        TEST_ASSERT_TRUE(queue.begin(c.settings, 32, 0x51, durable ? &store : nullptr));
    }
    uint8_t portId() const { return PayloadPortTestAccess::bytes(port)[kRecordHeaderBytes]; }

    void fail(const char* what) {
        char message[400];
        std::snprintf(message, sizeof(message), "%s: %s after [%s]", config.name, what, trace);
        TEST_FAIL_MESSAGE(message);
    }
    void check(bool condition, const char* what) {
        if (!condition) fail(what);
    }

    // Applies one operation. Returns false when it changes nothing.
    bool apply(Op op) {
        std::snprintf(trace + std::strlen(trace), sizeof(trace) - std::strlen(trace), "%s%s",
                      trace[0] ? " " : "", kOpNames[op]);
        const bool pendingBefore = port.pending();
        const uint8_t idBefore = pendingBefore ? portId() : 0;
        const QueueCounters before = queue.counters();
        bool changed = true;
        switch (op) {
            case SUBMIT: {
                const uint8_t id = nextId++;
                const SubmitResult result = queue.submit(&id, 1);
                const QueueCounters& after = queue.counters();
                check((result == SubmitResult::QUEUED) == (after.submitted == before.submitted + 1),
                      "submitted counts exactly the QUEUED samples");
                check((result == SubmitResult::QUEUE_FULL) == (after.rejectedFull == before.rejectedFull + 1),
                      "rejectedFull counts exactly the QUEUE_FULL samples");
                check((result == SubmitResult::STORE_FAILED) == (after.storeFailed == before.storeFailed + 1),
                      "storeFailed counts exactly the STORE_FAILED samples");
                if (result == SubmitResult::QUEUED) newestQueued = id;
                break;
            }
            case PUMP: {
                queue.pump(port);
                const QueueCounters& after = queue.counters();
                check(after.delivered <= before.delivered + 1, "one pump settles one sample at most");
                if (after.delivered == before.delivered + 1) {
                    check(acceptedId != 0, "a delivery is counted only after an ACCEPTED finish");
                    check(!acceptedForeign, "another submitter's sample is not counted as the queue's delivery");
                    check(!delivered[acceptedId], "no sample is delivered twice");
                    check(acceptedId > lastDelivered, "deliveries keep submission order");
                    delivered[acceptedId] = true;
                    lastDelivered = acceptedId;
                }
                if (after.delivered != before.delivered || !queue.inFlight()) acceptedId = 0;
                break;
            }
            case COMMIT:
                if (!port.pending() || port.committed()) return false;
                PayloadPortTestAccess::commit(port);
                committed = true;
                committedId = portId();
                break;
            case UNCOMMIT:
                if (!port.committed()) return false;
                PayloadPortTestAccess::uncommit(port);
                committed = false;
                break;
            case ACCEPT:
            case MISSING:
            case UNKNOWN:
            case NOT_ADMITTED: {
                if (!port.pending()) return false;
                static const PayloadResult results[] = {PayloadResult::ACCEPTED, PayloadResult::MISSING,
                                                        PayloadResult::UNKNOWN, PayloadResult::NOT_ADMITTED};
                const PayloadResult result = results[op - ACCEPT];
                if (result == PayloadResult::ACCEPTED) {
                    acceptedId = portId();
                    acceptedForeign = acceptedId >= kForeign;
                }
                if (result == PayloadResult::MISSING || result == PayloadResult::UNKNOWN)
                    PayloadPortTestAccess::attemptEnded(port, result);
                else PayloadPortTestAccess::finish(port, result);
                committed = false;
                break;
            }
            case FOREIGN: {
                if (port.pending()) return false;
                const uint8_t id = nextForeign++;
                uint8_t sample[kRecordHeaderBytes + 1]{};
                put32(sample, 0x55);
                sample[kRecordHeaderBytes] = id;
                check(port.submit(sample, sizeof(sample)) == SubmitResult::QUEUED, "a free port takes a foreign sample");
                break;
            }
            default:
                changed = false;
        }
        invariants(op, pendingBefore, idBefore);
        return changed;
    }

    void invariants(Op op, bool pendingBefore, uint8_t idBefore) {
        const QueueCounters& c = queue.counters();
        const uint32_t out = c.delivered + c.superseded + c.evicted + c.expired + c.notAdmitted + queue.depth();
        check(c.submitted + c.restored == out, "every accepted sample leaves through exactly one counter");
        const uint8_t bound = config.settings.policy == QueuePolicy::LATEST_VALUE ? 2 : config.settings.capacity;
        check(queue.depth() <= bound, "depth stays within the policy bound");
        check(c.highWater >= queue.depth(), "highWater covers the depth");
        if (config.settings.policy == QueuePolicy::STORE_AND_FORWARD) {
            check(store.count == queue.depth(), "the durable store holds exactly the queued records");
        }
        if (committed) {
            check(port.pending() && port.committed(), "a committed sample stays pending until it finishes");
            check(portId() == committedId, "a committed sample never changes (ERR-109)");
        }
        const bool finishOp = op >= ACCEPT && op <= NOT_ADMITTED;
        if (pendingBefore && idBefore >= kForeign && !finishOp) {
            check(port.pending() && portId() == idBefore, "another submitter's sample is never replaced");
        }
        if (port.pending() && portId() < kForeign) {
            check(!delivered[portId()], "a delivered sample never returns to the port");
            if (config.settings.policy == QueuePolicy::LATEST_VALUE && op == PUMP && !port.committed()) {
                check(portId() == newestQueued, "LATEST_VALUE puts the newest value in an uncommitted port");
            }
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
    exploreConfig({"latest_value", settings(QueuePolicy::LATEST_VALUE, OverflowRule::REJECT_NEW, 2), 0});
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
