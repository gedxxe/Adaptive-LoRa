// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "health_report.h"
#include <cinttypes>
#include <cstdio>

namespace adaptive_lora {
const char* nodeStateName(NodeState state) {
    switch (state) {
        case NodeState::PROVISIONING: return "PROVISIONING";
        case NodeState::RESTART_HOLD: return "RESTART_HOLD";
        case NodeState::RADIO_DEGRADED: return "RADIO_DEGRADED";
        case NodeState::RADIO_RECOVERING: return "RADIO_RECOVERING";
        case NodeState::LINK_LOST: return "LINK_LOST";
        case NodeState::PEERS_UNREACHABLE: return "PEERS_UNREACHABLE";
        case NodeState::OK: return "OK";
    }
    return "OK";
}

bool linkSilent(const HealthInputs& in) {
    if (!in.hasLink) return false;
    if (!in.gateway) return in.clientBeaconsMissing;
    return in.registered && in.link.unreachableClients >= in.registered;
}

bool receiverSuspect(const HealthInputs& in) { return linkSilent(in) && (!in.gateway || in.gatewayUnheard); }

NodeState nodeState(const HealthInputs& in) {
    if (in.provisioning) return NodeState::PROVISIONING;
    if (in.holding) return NodeState::RESTART_HOLD;
    if (in.radio == RadioHealth::DEGRADED) return NodeState::RADIO_DEGRADED;
    if (in.radio == RadioHealth::RECOVERING || !in.hasLink) return NodeState::RADIO_RECOVERING;
    if (linkSilent(in)) return NodeState::LINK_LOST;
    if (in.gateway && in.link.unreachableClients) return NodeState::PEERS_UNREACHABLE;
    return NodeState::OK;
}

bool formatHealth(char* line, size_t size, const HealthInputs& in) {
    const RestartHistory empty{};
    const auto& h = in.restart ? in.restart->history() : empty;
    const char* history = in.restart && in.restart->error() ? in.restart->error() : "ok";
    const int written = std::snprintf(line, size,
        "event=HEALTH,state=%s,reset=%s,abnormal_streak=%u,abnormal_total=%" PRIu32 ",watchdogs=%" PRIu32
        ",panics=%" PRIu32 ",brownouts=%" PRIu32 ",history_writes=%" PRIu32 ",history=%s,hold_ms=%" PRIu64
        ",radio=%s,radio_restarts=%" PRIu32 ",radio_restart_failures=%" PRIu32 ",stall_restarts=%" PRIu32
        ",unreachable_clients=%u,first_unreachable=%u,beacon_missed_periods=%" PRIu32 ",beacons_unprepared=%" PRIu32,
        nodeStateName(nodeState(in)), in.restart ? resetClassName(in.restart->lastReset()) : "N/A",
        unsigned(h.consecutive), h.abnormal, h.watchdogs, h.panics, h.brownouts, h.writes, history,
        in.holdRemainingUs / 1000, radioHealthName(in.radio),
        in.supervisor ? in.supervisor->restarts() : 0u, in.supervisor ? in.supervisor->failedRestarts() : 0u,
        in.supervisor ? in.supervisor->stallRestarts() : 0u, unsigned(in.link.unreachableClients),
        unsigned(in.link.firstUnreachable), in.link.beaconMissedPeriods, in.link.beaconsUnprepared);
    return written > 0 && size_t(written) < size;
}

bool formatDelivery(char* line, size_t size, const MulticlientTelemetry& t, bool gateway) {
    // Keep the ack_meaning token for existing log readers. The Gateway
    // application decides whether the Client may retire the record.
    const int written = std::snprintf(line, size,
        "event=DELIVERY,role=%s,ack_meaning=gateway_application,rx_packets=%" PRIu32 ",authenticated=%" PRIu32
        ",auth_drops=%" PRIu32 ",app_accepted=%" PRIu32 ",app_persisted=%" PRIu32 ",app_refused=%" PRIu32
        ",frame_duplicates=%" PRIu32 ",record_duplicates=%" PRIu32 ",worst_sink_us=%" PRIu32
        ",ack_frame=%" PRIu32 ",ack_slots=%u,ack_echoes=%u,app_discarded=%" PRIu32 ",lower_boots=%" PRIu32,
        gateway ? "gateway" : "client", t.rxPackets, t.authenticated, t.authDrops, t.accepted,
        t.persisted, t.refused, t.duplicates, t.recordDuplicates, t.worstSinkUs, t.ack.frame,
        unsigned(t.ack.slots), unsigned(t.ack.echoes), t.discarded, t.lowerBoots);
    return written > 0 && size_t(written) < size;
}

bool formatQueue(char* line, size_t size, const PayloadQueue& q, uint64_t now) {
    const auto& c = q.counters();
    const int written = std::snprintf(line, size,
        "event=QUEUE,active=%u,depth=%u,high_water=%u,in_flight=%u,head_attempts=%u,submitted=%" PRIu32
        ",rejected_full=%" PRIu32 ",store_failed=%" PRIu32 ",superseded=%" PRIu32 ",evicted=%" PRIu32
        ",delivered=%" PRIu32 ",retried=%" PRIu32 ",expired=%" PRIu32 ",not_admitted=%" PRIu32
        ",restored=%" PRIu32 ",store_errors=%" PRIu32 ",oldest_age_ms=%" PRIu64
        ",held=%" PRIu32 ",held_delivered=%" PRIu32,
        unsigned(q.active()), unsigned(q.depth()), unsigned(c.highWater), unsigned(q.inFlight()),
        unsigned(q.headAttempts()), c.submitted, c.rejectedFull, c.storeFailed, c.superseded, c.evicted,
        c.delivered, c.retried, c.expired, c.notAdmitted, c.restored, c.storeErrors, q.oldestAgeUs(now) / 1000,
        c.held, c.heldDelivered);
    return written > 0 && size_t(written) < size;
}
}  // namespace adaptive_lora
