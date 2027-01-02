// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include "payload_port.h"

namespace adaptive_lora {
// Record header that PayloadQueue prepends and RecordSink removes:
// the Client's record stream (u32) and sequence (u16), little-endian. It is
// part of the application payload and is
// protected by the DATA encryption like the rest of the payload.
constexpr uint8_t kRecordHeaderBytes = 6;

// Numbers of one record stream. A number belongs to an admitted sample or to
// one that the sampler gave up, never to a refused call. Thus the caller can
// retry, and the Gateway still learns the report rate from the gaps.
class RecordNumbers {
public:
    // A longer gap could wrap into a number that the Gateway still remembers.
    static constexpr uint16_t kMaxSkipped = 32000;
    uint16_t next() const { return next_; }
    void use() { ++next_; skipped_ = 0; }
    // False at the limit: the number then stays free for the next sample.
    bool skip() {
        if (skipped_ >= kMaxSkipped) return false;
        ++next_;
        ++skipped_;
        return true;
    }
    void pass() { ++next_; }  // Steps over a number that is still queued.

private:
    uint16_t next_ = 0;
    uint16_t skipped_ = 0;
};

// One record as PayloadQueue keeps it and RecordStore persists it. bytes
// hold the payload as it goes on air, with the record header if enabled.
struct StoredRecord {
    uint32_t stream = 0;
    uint16_t sequence = 0;
    uint8_t size = 0;
    uint8_t bytes[multiclient::kMaxData]{};
};

// Durable list for STORE_AND_FORWARD, supplied by the application (FRAM, an
// SD card, a host link). The queue never writes NVS: the firmware rules
// forbid per-sample NVS writes. Contract:
// - update removes record i for each bit i of drop, then appends add. The
//   whole change is atomic across power loss: after a reset the store holds
//   the state before or after the call, never a mix.
// - It returns true only once the change is durable.
// - A false return leaves the list unchanged. Resolve an uncertain outcome
//   before returning; a retry must still address the same records.
// - load copies min(backlog, capacity) records in append order. It may
//   return the copied count or the total backlog. Never write beyond the
//   supplied buffer. Startup asks for one extra record to detect overflow.
// - The store bounds itself and refuses an append when it is full.
static_assert(kPayloadQueueDepth <= 8, "RecordStore::update names the records in one byte");
class RecordStore {
public:
    virtual ~RecordStore() = default;
    virtual bool update(uint8_t drop, const StoredRecord* add) = 0;
    bool append(const StoredRecord& record) { return update(0, &record); }
    bool popFront() { return update(1, nullptr); }
    virtual size_t load(StoredRecord* records, size_t capacity) = 0;
};

// LATEST_VALUE replaces the newest unsent sample. With a full queue it
// discards the oldest, even while that sample waits for an ACK. ORDERED and
// STORE_AND_FORWARD let the newest sample and the line of the others take turns, see candidate().
enum class QueuePolicy : uint8_t { LATEST_VALUE, ORDERED, STORE_AND_FORWARD };
// What a full ORDERED queue does with a new sample. STORE_AND_FORWARD
// accepts only REJECT_NEW: the queue never drops a durable record to make room.
enum class OverflowRule : uint8_t {
    REJECT_NEW, DROP_OLDEST
#if ALORA_HAS_STATIC_TDMA
    , DROP_OLDEST_REPEAT
#endif
};

struct QueueSettings {
    QueuePolicy policy = QueuePolicy::ORDERED;
    OverflowRule overflow = OverflowRule::REJECT_NEW;
    uint8_t capacity = kPayloadQueueDepth;  // 1..kPayloadQueueDepth
    // Frames in which one sample may be sent before it expires, 1..
    // kPayloadAttemptLimit. 0 means no limit and is allowed only for
    // STORE_AND_FORWARD, whose retries the schedule bounds to one DATA
    // transaction per roster turn.
    uint8_t attemptLimit = 8;
    bool recordHeader = true;   // Required on a firmware link.
    bool retainNotAdmitted = false;  // Keep a durable head across a peer ceiling mismatch.
};

// Every sample leaves the queue through exactly one counter, so
// submitted == delivered + superseded + evicted + expired + notAdmitted + depth
// (+ restored records, which were submitted before the reset).
struct QueueCounters {
    uint32_t submitted = 0;     // Accepted by submit().
    uint32_t rejectedFull = 0;  // submit() returned QUEUE_FULL.
    uint32_t storeFailed = 0;   // submit() returned STORE_FAILED.
    uint32_t superseded = 0;    // LATEST_VALUE: replaced by a newer value.
    uint32_t evicted = 0;       // Dropped to make room for a new submission.
    uint32_t delivered = 0;     // The Gateway's ACK (PayloadResult::ACCEPTED).
    uint32_t retried = 0;       // MISSING or UNKNOWN; sent again in a later frame.
    uint32_t expired = 0;       // Reached the attempt limit without an ACK.
    uint32_t notAdmitted = 0;   // Larger than the Gateway's announced ceiling.
    uint32_t restored = 0;      // Loaded from the RecordStore at begin().
    uint32_t storeErrors = 0;   // A RecordStore call failed after an ACK or expiry.
    // Samples of holdSample() are in no other count.
    uint32_t held = 0;           // Kept in RAM after a refusal.
    uint32_t heldDelivered = 0;  // The Gateway's ACK for one of them. The others were replaced or lost.
    uint8_t highWater = 0;
};

// Turns of the line after a held sample. The study of iteration 099 builds with 1, option held_turns of the engine.
#ifndef ADAPTIVE_LORA_HELD_TURNS
#define ADAPTIVE_LORA_HELD_TURNS 4
#endif

// Bounded Client-side queue in front of PayloadPort. All storage is fixed;
// restore checks pairs of identities once at startup. Loop operations are
// O(capacity) and allocation-free.
class PayloadQueue {
public:
    // stream identifies this boot's records and must be nonzero and differ
    // from every restored record's stream. ceiling is the payload ceiling.
    // Returns false for invalid settings; the queue then refuses samples.
    // Call begin before attaching the port and restart the board to apply new settings to an attached queue.
    bool begin(const QueueSettings& settings, uint8_t ceiling, uint32_t stream,
               RecordStore* store = nullptr, uint64_t now = 0);
    // Copies the bytes; the caller may reuse its buffer at once. Only QUEUED
    // uses a record number, so a refused sample can be submitted again.
    SubmitResult submit(const uint8_t* bytes, size_t length, uint64_t now = 0);
    // Call once for each sample that is given up after a refusal. It leaves a
    // gap in the numbers, from which the Gateway learns the report rate.
    void skipSample() { if (active_) numbers_.skip(); }
    // Call instead of skipSample() to give up a refused sample but let it use a slot that comes in time.
    // The attached port keeps it in RAM. While records wait, it has one of five DATA. It is not accepted:
    // the next sample that is held or queued replaces it, and a reset loses it. Returns false if it was
    // only counted, as by skipSample(). Do not submit a held sample again.
    bool holdSample(const uint8_t* bytes, size_t length);
    // Attach for direct slot-time reads, and remove every settled record from
    // the store in one write. submit() does the same with the write of its record.
    void serviceSpan(PayloadPort& port, uint64_t now, bool allowStoreWrite);

    uint8_t depth() const { return count_; }
    const QueueSettings& settings() const { return settings_; }
    bool inFlight() const { return spanInFlight_ != 0; }
    bool active() const { return active_; }
    bool usesStore() const { return durable(); }
    static constexpr uint8_t kTurnsAfterHeld = ADAPTIVE_LORA_HELD_TURNS;  // See candidate().
    static_assert(kTurnsAfterHeld > 0, "The line needs a turn after each held sample");
    bool hasRecordHeader() const { return active_ && settings_.recordHeader; }
    const QueueCounters& counters() const { return counters_; }
    // Age of the oldest sample, 0 when empty. Restored records count from begin().
    uint64_t oldestAgeUs(uint64_t now) const;
    uint8_t headAttempts() const { return count_ ? attempts_[0] : 0; }

private:
    enum class Removal : uint8_t { NONE, DELIVERED, NOT_ADMITTED, SUPERSEDED, EXPIRED };
    friend class PayloadPort;
    SubmitResult frame(const uint8_t* bytes, size_t length, StoredRecord& record);
    // Who sends next. The newest sample, held or queued, goes first. After a held one the next four DATA, and after a
    // queued one the next, take the first record of the line. A record without an ACK goes to the end of the line.
    // If the newest record cannot go, because it is on its way or larger than the limit, its DATA goes to the first of the
    // line too, not to the second newest (ADR-126).
    // So the line has at least every second DATA: while samples come without end, each of 8 records goes out within 16
    // DATA, and again within 16 after a lost ACK. A record that is on its way gives its turn to the next one.
    // DATA in a rescue slot do not count: there the newest sample always goes first. So the records have no bound while
    // a Client sends only there and has a new sample for each of these slots.
    PayloadPort::Candidate candidate(bool held, bool rescue, uint8_t ceiling) const;
    bool fits(uint8_t index, uint8_t ceiling) const;
    uint8_t first(unsigned& ready, uint8_t ceiling) const;
    void startAttempt(uint32_t token, bool rescue, uint8_t ceiling);
    void endAttempt(uint32_t token, PayloadResult result, uint8_t refusedCeiling);
    void countRemoval(Removal reason);
    // Parallel arrays for the active queue. Restore uses startup scratch.
    void put(uint8_t index, const StoredRecord& record, uint64_t now);
    void moveToBack(uint8_t index);
    void removeAt(uint8_t index);
    uint8_t settledRecords() const;
    void forget(uint8_t settled);
    bool queued(uint16_t sequence) const;
    void reset();
    bool durable() const { return settings_.policy == QueuePolicy::STORE_AND_FORWARD; }

    QueueSettings settings_{};
    uint8_t oldestTurns_ = 0;  // DATA that the line has before the newest sample.
    uint8_t refusedCeiling_ = 0;  // Skip ineligible stored records after a refusal at this ceiling.
    RecordStore* store_ = nullptr;
    PayloadPort* port_ = nullptr;  // Attached by serviceSpan().
    StoredRecord records_[kPayloadQueueDepth]{};
    uint64_t queuedAt_[kPayloadQueueDepth]{};
    uint8_t attempts_[kPayloadQueueDepth]{};
    struct Position {
        uint8_t rank : 3;  // Retry order, independent of the attempt token.
        uint8_t sent : 1;
    };
    static_assert(sizeof(Position) == 1);
    Position position_[kPayloadQueueDepth]{};
    Removal settled_[kPayloadQueueDepth]{};
    uint32_t token_[kPayloadQueueDepth]{};
    uint32_t nextToken_ = 0;
    uint8_t spanInFlight_ = 0;
    uint8_t count_ = 0;
    uint8_t ceiling_ = 0;
    bool active_ = false;
    uint64_t retryRemovalAt_ = 0;
    uint32_t stream_ = 0;
    RecordNumbers numbers_;
    QueueCounters counters_{};
};
}  // namespace adaptive_lora
