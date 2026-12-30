// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#include "airtime_accountant.h"
#include "radio_hardware.h"
#include "radio_transport.h"

namespace adaptive_lora {
class RadioDriver final : public RadioTransport {
public:
    explicit RadioDriver(RadioHardware& hardware) : hardware_(hardware) {}
    // The access rules of the regional profile. Without a call, or with
    // inactive rules, every transmission is admitted.
    void configureAirtime(const regulatory::AccessRules& rules, uint64_t bootUs, uint32_t burstUs = 0) {
        airtime_.configure(rules, bootUs, burstUs);
    }
    int16_t begin(const phy::RfSettings& rf);
    int16_t receive() override;
    // Every transmission passes the airtime accountant before SET_TX.
    int16_t transmit(const uint8_t* bytes, size_t length, uint64_t now,
                     uint64_t launchBeforeUs = 0) override;
    int16_t stop();
    RadioEvent poll(uint64_t nowUs);
    bool transmitting() const override { return state_ == State::TX; }
    bool receiving() const override { return state_ == State::RX; }
    bool healthy() const override { return initialized_ && state_ != State::FAULT; }
    // Two transmissions in a row failed. One that never completes leaves the driver healthy, and a retune or the next
    // reception ends the FAULT of a failed start, so healthy() alone does not show it (ERR-267).
    static constexpr uint8_t kTxStalledAfter = 2;
    bool txStalled() const { return txFailures_ >= kTxStalledAfter; }
    // The radio started again after such a stall and has completed no transmission since, so nothing shows that it works.
    bool txUnproven() const { return txUnproven_; }
    bool initialized() const { return initialized_; }
    bool irqPending() const { return (transmitting() || receiving()) && hardware_.irqSignalled(); }
    const char* stateName() const;
    const char* chip() const { return "SX1262_driver_id_not_exposed"; }
    uint32_t timeOnAir(size_t length) override { return hardware_.getTimeOnAir(length); }
    int16_t setSpreadingFactor(uint8_t sf) override;
    bool reserveFrame(uint64_t now, uint64_t txUs, uint64_t calendarUs) override {
        return airtime_.reserveFrame(now, txUs, calendarUs, txUs ? kTxTimeoutUs : 0);
    }
    const AirtimeAccountant& airtime() const { return airtime_; }
    uint8_t spreadingFactor() const { return sf_; }
private:
    enum class State { OFF, IDLE, RX, TX, FAULT };
    RadioHardware& hardware_;
    State state_ = State::OFF;
    bool initialized_ = false;
    uint8_t txFailures_ = 0;    // In a row. TX_DONE and begin() clear it.
    bool txUnproven_ = false;
    uint8_t sf_ = phy::dataSf;  // begin() programs the base DATA SF.
    uint64_t txStartedAt_ = 0;
    uint32_t txAirUs_ = 0;      // Nominal airtime of the current TX.
    AirtimeAccountant airtime_;
};
}  // namespace adaptive_lora
