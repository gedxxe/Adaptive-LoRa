// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "radio_hardware.h"
#include "radio_transport.h"

namespace adaptive_lora {
class RadioDriver final : public RadioTransport {
public:
    explicit RadioDriver(RadioHardware& hardware) : hardware_(hardware) {}
    int16_t begin(const phy::RfSettings& rf);
    int16_t receive() override;
    int16_t transmit(const uint8_t* bytes, size_t length, uint32_t now,
                     uint64_t launchBeforeUs = 0) override;
    int16_t stop();
    RadioEvent poll(uint64_t nowUs);
    bool transmitting() const override { return state_ == State::TX; }
    bool receiving() const override { return state_ == State::RX; }
    bool healthy() const override { return initialized_ && state_ != State::FAULT; }
    bool initialized() const { return initialized_; }
    bool irqPending() const { return (transmitting() || receiving()) && hardware_.irqSignalled(); }
    const char* stateName() const;
    const char* chip() const { return "SX1262_driver_id_not_exposed"; }
    uint32_t timeOnAir(size_t length) override { return hardware_.getTimeOnAir(length); }
    int16_t setSpreadingFactor(uint8_t sf) override;
private:
    enum class State { OFF, IDLE, RX, TX, FAULT };
    RadioHardware& hardware_;
    State state_ = State::OFF;
    bool initialized_ = false;
    uint32_t txStartedAt_ = 0;
};
}  // namespace adaptive_lora
