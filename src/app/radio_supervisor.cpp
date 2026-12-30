// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include "radio_supervisor.h"

namespace adaptive_lora {
const char* radioHealthName(RadioHealth health) {
    switch (health) {
        case RadioHealth::OK: return "ok";
        case RadioHealth::RECOVERING: return "recovering";
        case RadioHealth::DEGRADED: return "degraded";
    }
    return "degraded";
}

bool RadioSupervisor::review(uint64_t now, bool healthy, bool silent, bool unproven) {
    if (healthy) {
        faulty_ = false;
        if (!healthyRun_) { healthyRun_ = true; healthySince_ = now; }
        // A healthy minute ends a recovery and clears the attempt count. A radio that was restarted because its
        // transmitter stopped must also have completed a transmission.
        if (!unproven && health_ != RadioHealth::OK && now - healthySince_ >= kRadioStableUs) {
            health_ = RadioHealth::OK;
            attempts_ = 0;
            nextAttempt_ = 0;
        }
        if (!silent) { silentChecked_ = false; return false; }
        if (silentChecked_ && now - silentAt_ < kSilentRepeatUs) return false;
        silentChecked_ = true;
        silentAt_ = now;
        pendingStall_ = true;
        return true;
    }
    healthyRun_ = false;
    if (!faulty_) { faulty_ = true; faultSince_ = now; }
    return now - faultSince_ >= kRadioFaultUs && now >= nextAttempt_;
}

void RadioSupervisor::restarted(uint64_t now, bool ok) {
    ++restarts_;
    if (!ok) ++failed_;
    if (pendingStall_) {
        pendingStall_ = false;
        ++stallRestarts_;
        return;
    }
    if (attempts_ < kRadioRestartLimit) ++attempts_;
    if (attempts_ >= kRadioRestartLimit) {
        health_ = RadioHealth::DEGRADED;
        nextAttempt_ = now + kRadioProbeUs;
        return;
    }
    health_ = RadioHealth::RECOVERING;
    uint64_t backoff = kRadioBackoffBaseUs;
    for (uint8_t i = 1; i < attempts_; ++i) backoff *= 4;  // 1 s, then 4 s.
    nextAttempt_ = now + backoff;
}
}  // namespace adaptive_lora
