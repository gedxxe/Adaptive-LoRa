// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#pragma once
#ifndef ADAPTIVE_LORA_NATIVE_TEST
#error "Native RadioLib call recorder must never be used in firmware"
#endif
#include <SPI.h>
#include <cstring>
#define IRAM_ATTR

constexpr int16_t RADIOLIB_ERR_NONE = 0, RADIOLIB_ERR_UNKNOWN = -1;
constexpr int16_t RADIOLIB_ERR_PACKET_TOO_LONG = -4, RADIOLIB_ERR_TX_TIMEOUT = -5;
constexpr int16_t RADIOLIB_ERR_RX_TIMEOUT = -6, RADIOLIB_ERR_CRC_MISMATCH = -7;
constexpr int16_t RADIOLIB_ERR_SPI_CMD_TIMEOUT = -705, RADIOLIB_ERR_INVALID_FREQUENCY = -12;
constexpr int16_t RADIOLIB_ERR_INVALID_OUTPUT_POWER = -13;
constexpr uint32_t RADIOLIB_SX126X_IRQ_TX_DONE = 1, RADIOLIB_SX126X_IRQ_RX_DONE = 2;
constexpr uint32_t RADIOLIB_SX126X_IRQ_HEADER_VALID = 0x10, RADIOLIB_SX126X_IRQ_HEADER_ERR = 0x20;
constexpr uint32_t RADIOLIB_SX126X_IRQ_CRC_ERR = 0x40, RADIOLIB_SX126X_IRQ_TIMEOUT = 0x200;
constexpr uint32_t RADIOLIB_SX126X_RX_TIMEOUT_INF = 0xFFFFFF;
// Generic IRQ positions in pinned 7.8.1: RX_DONE, HEADER_VALID/ERR, CRC_ERR, TIMEOUT.
constexpr unsigned RADIOLIB_IRQ_HEADER_VALID = 4;
constexpr uint32_t RADIOLIB_IRQ_RX_DEFAULT_FLAGS = (1u << 1) | (1u << 4) | (1u << 5) | (1u << 6) | (1u << 9);
constexpr uint16_t RADIOLIB_SX126X_CMD_SET_TX = 0x83;
constexpr uint8_t RADIOLIB_RADIO_MODE_TX = 1;
struct RadioModeConfig_t { struct { const uint8_t* data; size_t len; uint8_t addr; } transmit; };

using RadioLibTime_t = unsigned long;
class ArduinoHal {
public:
    ArduinoHal(HostSPI&, SPISettings settings) {
        auto& s = host_adapter::state();
        s.spiHz = settings.hz; s.bitOrder = settings.order; s.mode = settings.mode;
    }
    virtual ~ArduinoHal() = default;
    virtual uint32_t digitalRead(uint32_t pin) { return uint32_t(::digitalRead(int(pin))); }
    virtual void delay(RadioLibTime_t ms) { host_clock::advance(1000 * uint64_t(ms)); }
};

class Module {
public:
    static constexpr uint8_t MODE_TX = 2;
    Module(ArduinoHal* hal, int cs, int dio, int reset, int busy) {
        auto& s = host_adapter::state();
        s.cs = cs; s.dio = dio; s.reset = reset; s.busy = busy;
        radioHal = hal;
    }
    ArduinoHal* radioHal;
    void setRfSwitchState(uint8_t mode) {
        auto& s = host_adapter::state();
        s.rfMode = mode;
        s.record(host_adapter::RF_SWITCH);
    }
    int16_t SPIwriteStream(uint16_t command, const uint8_t* bytes, size_t size, bool waitForGpio = true) {
        auto& s = host_adapter::state();
        s.spiWaitForGpio = waitForGpio;
        s.spiCommand = command;
        if (size == 3) s.hardwareTxTicks = uint32_t(bytes[0]) << 16 | uint32_t(bytes[1]) << 8 | bytes[2];
        return s.record(host_adapter::SET_TX);
    }
};
class SX1262 {
public:
    explicit SX1262(Module* module) : module_(module) {}
    // The two waits for BUSY at the end of SX126x::config() in 7.8.1: the first has no limit, the second has 1 s.
    int16_t waitAfterCalibration() {
        auto& s = host_adapter::state();
        const auto read = [this, &s] { host_clock::advance(100); return module_->radioHal->digitalRead(uint32_t(s.busy)); };
        module_->radioHal->delay(5);
        s.busyHigh = s.busyAfterCalibration;
        for (const auto from = host_clock::value(); read();)
            if (host_clock::value() - from > 60000000) { s.endlessWait = true; return RADIOLIB_ERR_UNKNOWN; }
        for (const auto from = host_clock::value(); read();)
            if (host_clock::value() - from >= 1000000) return RADIOLIB_ERR_SPI_CMD_TIMEOUT;
        return RADIOLIB_ERR_NONE;
    }
    int16_t begin(float frequency, float bandwidth, uint8_t sf, uint8_t cr,
                  uint8_t sync, int8_t power, uint16_t preamble, float tcxo, bool ldo) {
        auto& s = host_adapter::state();
        s.frequency = frequency; s.bandwidth = bandwidth; s.sf = sf; s.cr = cr;
        s.sync = sync; s.power = power; s.preamble = preamble; s.tcxo = tcxo; s.ldo = ldo;
        const auto code = s.record(host_adapter::BEGIN);
        return code ? code : waitAfterCalibration();
    }
    int16_t setCurrentLimit(float limit) {
        auto& s = host_adapter::state(); s.currentLimit = limit;
        return s.record(host_adapter::CURRENT_LIMIT);
    }
    int16_t explicitHeader() { return host_adapter::state().record(host_adapter::HEADER); }
    int16_t setCRC(uint8_t length) {
        host_adapter::state().crc = length; return host_adapter::state().record(host_adapter::CRC);
    }
    void setDio1Action(void (*callback)()) {
        host_adapter::state().callback = callback; host_adapter::state().record(host_adapter::IRQ);
    }
    int16_t standby() { return host_adapter::state().record(host_adapter::STANDBY); }
    int16_t setSpreadingFactor(uint8_t sf) {
        auto& s = host_adapter::state();
        const auto code = s.record(host_adapter::RETUNE);
        if (!code) s.sf = sf;
        return code;
    }
    int16_t startReceive(uint32_t timeout, uint32_t flags, uint32_t mask, size_t length) {
        auto& s = host_adapter::state(); s.rxTimeout = timeout; s.rxFlags = flags; s.rxMask = mask; s.rxLength = length;
        return s.record(host_adapter::RX);
    }
    int16_t startTransmit(const uint8_t* bytes, size_t length) {
        auto& s = host_adapter::state(); s.txLength = length;
        if (length <= sizeof(s.txBytes)) std::memcpy(s.txBytes, bytes, length);
        else s.overflow = true;
        return s.record(host_adapter::TX);
    }
    int16_t stageMode(uint8_t, RadioModeConfig_t* config) {
        return startTransmit(config->transmit.data, config->transmit.len); // Record staging arguments.
    }
    int16_t finishTransmit() { return host_adapter::state().record(host_adapter::FINISH_TX); }
    int16_t finishReceive() { return host_adapter::state().record(host_adapter::FINISH_RX); }
    uint32_t getIrqFlags() { auto& s = host_adapter::state(); s.record(host_adapter::FLAGS); return s.irqFlags; }
    size_t getPacketLength() { auto& s = host_adapter::state(); s.record(host_adapter::LENGTH); return s.packetLength; }
    int16_t readData(uint8_t* bytes, size_t length) {
        auto& s = host_adapter::state(); s.readLength = length;
        if (length <= sizeof(s.rxBytes)) std::memcpy(bytes, s.rxBytes, length);
        else s.overflow = true;
        return s.record(host_adapter::READ);
    }
    float getRSSI() { auto& s = host_adapter::state(); s.record(host_adapter::RSSI); return s.rssi; }
    float getSNR() { auto& s = host_adapter::state(); s.record(host_adapter::SNR); return s.snr; }
    uint32_t getTimeOnAir(size_t length) {
        auto& s = host_adapter::state(); s.toaLength = length; s.record(host_adapter::TOA); return s.toa;
    }
private:
    Module* module_;
};
