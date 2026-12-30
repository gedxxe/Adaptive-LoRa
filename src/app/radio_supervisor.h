// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include <cstdint>

namespace adaptive_lora {
enum class RadioHealth : uint8_t { OK, RECOVERING, DEGRADED };
const char* radioHealthName(RadioHealth health);

// Operational recovery policy for the radio, separate from the SF policy.
// Pure: the runtime reports what it sees and performs the restart.
//
// A fault is a radio that stays unhealthy for kRadioFaultUs (RadioDriver in
// FAULT, a failed start, two failed TX in a row) or that was never
// started. The runtime then restarts it with RadioDriver::begin, at most
// kRadioRestartLimit times, 1 s and then 4 s apart, then reports DEGRADED
// and probes once every kRadioProbeUs. A healthy minute returns it to OK. A silent link (a Client
// without a Beacon, a Gateway that should hear a Client) can be a stalled
// receiver or an absent peer. It earns one restart at the start of a silent episode and
// one more in each kSilentRepeatUs, because the receiver can also stop while the peer is absent. Such a
// restart costs one log line and at most one packet that is on air, and writes nothing to flash. It is
// never DEGRADED, because a restart cannot bring back a missing peer.
constexpr uint64_t kRadioFaultUs = 3000000;
constexpr uint8_t kRadioRestartLimit = 3;
constexpr uint64_t kRadioBackoffBaseUs = 1000000;
constexpr uint64_t kRadioProbeUs = 300000000;
constexpr uint64_t kRadioStableUs = 60000000;
constexpr uint64_t kSilentRepeatUs = 600000000;

class RadioSupervisor {
public:
    // Returns true when the runtime should restart the radio now. While unproven is true, a healthy minute does not
    // end the recovery (ERR-283).
    bool review(uint64_t now, bool healthy, bool silent, bool unproven = false);
    // Reports the restart outcome.
    void restarted(uint64_t now, bool ok);
    RadioHealth health() const { return health_; }
    uint32_t restarts() const { return restarts_; }
    uint32_t failedRestarts() const { return failed_; }
    uint32_t stallRestarts() const { return stallRestarts_; }
    uint8_t attempts() const { return attempts_; }

private:
    RadioHealth health_ = RadioHealth::OK;
    uint64_t faultSince_ = 0;
    uint64_t healthySince_ = 0;
    uint64_t nextAttempt_ = 0;
    uint64_t silentAt_ = 0;  // Last restart for silence.
    bool faulty_ = false;
    bool healthyRun_ = false;
    bool silentChecked_ = false;
    bool pendingStall_ = false;
    uint8_t attempts_ = 0;
    uint32_t restarts_ = 0;
    uint32_t failed_ = 0;
    uint32_t stallRestarts_ = 0;
};
}  // namespace adaptive_lora
