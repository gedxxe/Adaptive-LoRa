// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
#include <unity.h>
#include <esp_timer.h>
#include <cstring>
#include <initializer_list>
#include <limits>
#include "common/radio/radio_driver.h"
#include "common/protocol/multiclient_protocol.h"
#include "../support/fake_radio_hardware.h"

using namespace adaptive_lora;
using namespace adaptive_lora::test;
namespace {
constexpr int16_t injected = -701;  // Synthetic, opaque RadioLib-operation failure.
constexpr int16_t cleanupError = -702;
constexpr uint32_t unrelated = 0x0080;  // CAD_DONE, not a TX/RX completion.

void state(const RadioDriver& d, bool initialized, bool healthy, bool rx = false, bool tx = false) {
    TEST_ASSERT_EQUAL(initialized, d.initialized());
    TEST_ASSERT_EQUAL(healthy, d.healthy());
    TEST_ASSERT_EQUAL(rx, d.receiving());
    TEST_ASSERT_EQUAL(tx, d.transmitting());
}
void eventIs(const RadioEvent& e, RadioEventType type, int16_t code, bool metrics = false) {
    TEST_ASSERT_EQUAL_INT(int(type), int(e.type));
    TEST_ASSERT_EQUAL_INT16(code, e.code);
    TEST_ASSERT_EQUAL(metrics, e.metrics);
}
void order(const FakeRadioHardware& h, std::initializer_list<HardwareCall> expected) {
    TEST_ASSERT_FALSE(h.violation);
    TEST_ASSERT_EQUAL_UINT(expected.size(), h.traceLength);
    size_t i = 0;
    for (auto call : expected) TEST_ASSERT_EQUAL_INT(int(call), int(h.trace[i++]));
}
struct Fixture {
    FakeRadioHardware h;
    RadioDriver d{h};
    uint8_t packet[kRadioPacketLimit]{};
    Fixture() {
        for (size_t i = 0; i < sizeof(packet); ++i) packet[i] = static_cast<uint8_t>(i ^ 0xa5);
        std::memcpy(h.rxBytes, packet, sizeof(packet));
    }
    void init() { TEST_ASSERT_EQUAL_INT16(0, d.begin({})); h.resetTrace(); }
    void rx() { init(); TEST_ASSERT_EQUAL_INT16(0, d.receive()); h.resetTrace(); }
    void tx(uint64_t now = 100) {
        init(); TEST_ASSERT_EQUAL_INT16(0, d.transmit(packet, kHeaderSize, now)); h.resetTrace();
    }
    RadioEvent receiveEvent(uint32_t flags = radio_irq::rxDone) { h.signal(flags); return d.poll(101); }
    void noMetrics() {
        TEST_ASSERT_EQUAL_UINT(0, h.count(HardwareCall::RSSI));
        TEST_ASSERT_EQUAL_UINT(0, h.count(HardwareCall::SNR));
    }
};

void test_init_success_and_order() {
    Fixture f;
    TEST_ASSERT_EQUAL_INT16(0, f.d.begin({}));
    state(f.d, true, true);
    TEST_ASSERT_EQUAL_UINT8(2, f.h.crcLength);
    order(f.h, {HardwareCall::BEGIN, HardwareCall::HEADER, HardwareCall::CRC, HardwareCall::ENABLE_IRQ});
    TEST_ASSERT_EQUAL_STRING("SX1262_driver_id_not_exposed", f.d.chip());
}
void test_init_radio_failure_short_circuits() {
    Fixture f; f.h.beginCode = injected;
    TEST_ASSERT_EQUAL_INT16(injected, f.d.begin({}));
    state(f.d, false, false); order(f.h, {HardwareCall::BEGIN});
}
void test_init_header_failure_short_circuits() {
    Fixture f; f.h.headerCode = injected;
    TEST_ASSERT_EQUAL_INT16(injected, f.d.begin({}));
    state(f.d, false, false); order(f.h, {HardwareCall::BEGIN, HardwareCall::HEADER});
}
void test_init_crc_failure_does_not_enable_irq() {
    Fixture f; f.h.crcCode = injected;
    TEST_ASSERT_EQUAL_INT16(injected, f.d.begin({}));
    state(f.d, false, false); order(f.h, {HardwareCall::BEGIN, HardwareCall::HEADER, HardwareCall::CRC});
}
void test_failed_init_rejects_operations_and_poll() {
    Fixture f; f.h.beginCode = injected; TEST_ASSERT_EQUAL_INT16(injected, f.d.begin({})); f.h.resetTrace();
    TEST_ASSERT_EQUAL_INT16(radio_status::unknown, f.d.receive());
    TEST_ASSERT_EQUAL_INT16(radio_status::packetTooLong, f.d.transmit(f.packet, kHeaderSize, 0));
    TEST_ASSERT_EQUAL_INT16(0, f.d.stop());
    f.h.signal(radio_irq::rxDone);
    eventIs(f.d.poll(0), RadioEventType::NONE, 0); state(f.d, false, false); order(f.h, {});
}
void test_init_retry_after_failure() {
    Fixture f; f.h.beginCode = injected; TEST_ASSERT_EQUAL_INT16(injected, f.d.begin({}));
    f.h.beginCode = 0; f.init(); state(f.d, true, true);
    TEST_ASSERT_EQUAL_INT16(0, f.d.receive()); state(f.d, true, true, true);
}
void test_failed_reinitialization_requires_a_successful_begin() {
    Fixture f; f.init(); f.h.headerCode = injected;
    TEST_ASSERT_EQUAL_INT16(injected, f.d.begin({}));
    f.h.resetTrace();
    TEST_ASSERT_EQUAL_INT16(radio_status::unknown, f.d.receive());
    TEST_ASSERT_EQUAL_INT16(radio_status::unknown, f.d.setSpreadingFactor(phy::dataSf));
    TEST_ASSERT_EQUAL_INT16(radio_status::packetTooLong, f.d.transmit(f.packet, kHeaderSize, 0));
    TEST_ASSERT_EQUAL_INT16(0, f.d.stop());
    state(f.d, false, false);
    order(f.h, {});
    f.h.headerCode = 0;
    f.init();
    state(f.d, true, true);
}
void test_uninitialized_poll_ignores_irq() {
    Fixture f; f.h.signal(radio_irq::txDone | radio_irq::rxDone);
    eventIs(f.d.poll(UINT32_MAX), RadioEventType::NONE, 0); state(f.d, false, false); order(f.h, {});
}
void test_receive_before_init() {
    Fixture f; TEST_ASSERT_EQUAL_INT16(radio_status::unknown, f.d.receive());
    state(f.d, false, false); order(f.h, {});
}
void test_receive_while_transmitting_preserves_tx() {
    Fixture f; f.tx(); TEST_ASSERT_EQUAL_INT16(radio_status::unknown, f.d.receive());
    state(f.d, true, true, false, true); order(f.h, {});
}
void test_receive_start_clears_latch_and_enters_rx() {
    Fixture f; f.init(); f.h.irqFlag = true;
    TEST_ASSERT_EQUAL_INT16(0, f.d.receive()); TEST_ASSERT_FALSE(f.h.irqFlag);
    state(f.d, true, true, true); order(f.h, {HardwareCall::CLEAR_SIGNAL, HardwareCall::START_RX});
}
void test_receive_start_failure_and_recovery() {
    Fixture f; f.init(); f.h.startRxCode = injected;
    TEST_ASSERT_EQUAL_INT16(injected, f.d.receive()); state(f.d, true, false);
    eventIs(f.d.poll(100), RadioEventType::NONE, 0);
    f.h.startRxCode = 0;
    TEST_ASSERT_EQUAL_INT16(0, f.d.receive()); state(f.d, true, true, true);
}
void test_receive_restart_while_receiving() {
    Fixture f; f.rx(); TEST_ASSERT_EQUAL_INT16(0, f.d.receive());
    state(f.d, true, true, true); order(f.h, {HardwareCall::CLEAR_SIGNAL, HardwareCall::START_RX});
}
void test_transmit_null_buffer() {
    Fixture f; f.init(); TEST_ASSERT_EQUAL_INT16(radio_status::packetTooLong, f.d.transmit(nullptr, kHeaderSize, 0));
    state(f.d, true, true); order(f.h, {});
}
void test_transmit_every_short_length() {
    Fixture f; f.init();
    for (size_t length = 0; length < kHeaderSize; ++length)
        TEST_ASSERT_EQUAL_INT16(radio_status::packetTooLong, f.d.transmit(f.packet, length, 0));
    state(f.d, true, true); order(f.h, {});
}
void test_transmit_oversize_lengths() {
    Fixture f; f.init();
    for (size_t length : {kRadioPacketLimit + 1, size_t(256), std::numeric_limits<size_t>::max()})
        TEST_ASSERT_EQUAL_INT16(radio_status::packetTooLong, f.d.transmit(f.packet, length, 0));
    state(f.d, true, true); order(f.h, {});
}
void test_transmit_maximum_valid_packet_and_order() {
    Fixture f; f.init(); f.h.irqFlag = true;
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kRadioPacketLimit, 100));
    state(f.d, true, true, false, true); TEST_ASSERT_FALSE(f.h.irqFlag);
    TEST_ASSERT_EQUAL_UINT(kRadioPacketLimit, f.h.txLength);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(f.packet, f.h.txBytes, kRadioPacketLimit);
    order(f.h, {HardwareCall::STANDBY, HardwareCall::CLEAR_SIGNAL, HardwareCall::START_TX});
}
void test_transmit_before_init() {
    Fixture f; TEST_ASSERT_EQUAL_INT16(radio_status::packetTooLong, f.d.transmit(f.packet, kHeaderSize, 0));
    state(f.d, false, false); order(f.h, {});
}
void test_transmit_while_transmitting_preserves_packet_and_deadline() {
    Fixture f; f.tx();
    TEST_ASSERT_EQUAL_INT16(radio_status::packetTooLong, f.d.transmit(f.packet, kRadioPacketLimit, 500));
    state(f.d, true, true, false, true); order(f.h, {});
    TEST_ASSERT_EQUAL_UINT(kHeaderSize, f.h.txLength);
    eventIs(f.d.poll(100 + kTxTimeoutUs), RadioEventType::ERROR, radio_status::txTimeout);
}
void test_transmit_standby_failure() {
    Fixture f; f.rx(); f.h.standbyCode = injected; f.h.irqFlag = true;
    TEST_ASSERT_EQUAL_INT16(injected, f.d.transmit(f.packet, kHeaderSize, 100));
    state(f.d, true, false); TEST_ASSERT_TRUE(f.h.irqFlag); order(f.h, {HardwareCall::STANDBY});
}
void test_transmit_start_failure_then_receive_recovery() {
    Fixture f; f.init(); f.h.startTxCode = injected;
    TEST_ASSERT_EQUAL_INT16(injected, f.d.transmit(f.packet, kHeaderSize, 100)); state(f.d, true, false);
    order(f.h, {HardwareCall::STANDBY, HardwareCall::CLEAR_SIGNAL, HardwareCall::START_TX});
    TEST_ASSERT_EQUAL_INT16(0, f.d.receive()); state(f.d, true, true, true);
}
void test_transmit_from_rx_and_fault() {
    Fixture f; f.rx(); f.h.standbyCode = injected;
    TEST_ASSERT_EQUAL_INT16(injected, f.d.stop()); state(f.d, true, false);
    f.h.standbyCode = 0;
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, 100)); state(f.d, true, true, false, true);
    TEST_ASSERT_EQUAL_INT16(0, f.d.stop()); TEST_ASSERT_EQUAL_INT16(0, f.d.receive());
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, 200)); state(f.d, true, true, false, true);
}
void test_airtime_forwards_length_and_result() {
    Fixture f; f.init(); f.h.airtime = 43210;
    TEST_ASSERT_EQUAL_UINT32(43210, f.d.timeOnAir(kRadioPacketLimit));
    TEST_ASSERT_EQUAL_UINT(kRadioPacketLimit, f.h.airtimeLength); order(f.h, {HardwareCall::AIRTIME});
}
void test_idle_poll_does_not_touch_hardware() {
    Fixture f; f.init(); f.h.signal(radio_irq::rxDone);
    eventIs(f.d.poll(0), RadioEventType::NONE, 0); order(f.h, {});
}
void test_tx_poll_no_pending_irq() {
    Fixture f; f.tx(); eventIs(f.d.poll(101), RadioEventType::NONE, 0);
    state(f.d, true, true, false, true); order(f.h, {HardwareCall::SIGNAL, HardwareCall::CLEAR_SIGNAL});
}
void test_rx_poll_no_pending_irq() {
    Fixture f; f.rx(); eventIs(f.d.poll(101), RadioEventType::NONE, 0);
    state(f.d, true, true, true); order(f.h, {HardwareCall::SIGNAL, HardwareCall::CLEAR_SIGNAL});
}
void test_latched_irq_with_low_gpio_is_consumed() {
    Fixture f; f.tx(); f.h.signal(radio_irq::txDone, false, true);
    eventIs(f.d.poll(101), RadioEventType::TX_DONE, 0); TEST_ASSERT_FALSE(f.h.irqFlag); state(f.d, true, true);
}
void test_high_gpio_without_latched_irq_is_consumed() {
    Fixture f; f.tx(); f.h.signal(radio_irq::txDone, true, false);
    eventIs(f.d.poll(101), RadioEventType::TX_DONE, 0); state(f.d, true, true);
}
void test_tx_ignores_unrelated_and_zero_flags() {
    Fixture f; f.tx();
    for (uint32_t flags : {uint32_t(0), unrelated, radio_irq::rxDone, radio_irq::crcError}) {
        f.h.signal(flags); eventIs(f.d.poll(101), RadioEventType::NONE, 0); state(f.d, true, true, false, true);
    }
    TEST_ASSERT_EQUAL_UINT(0, f.h.count(HardwareCall::FINISH_TX));
}
void test_tx_done_and_completion_order() {
    Fixture f; f.tx(); f.h.signal(radio_irq::txDone);
    eventIs(f.d.poll(101), RadioEventType::TX_DONE, 0); state(f.d, true, true);
    order(f.h, {HardwareCall::SIGNAL, HardwareCall::CLEAR_SIGNAL, HardwareCall::FLAGS, HardwareCall::FINISH_TX});
    f.h.resetTrace(); eventIs(f.d.poll(102), RadioEventType::NONE, 0); order(f.h, {});
}
void test_tx_hardware_timeout_keeps_idle_after_successful_finish() {
    Fixture f; f.tx(); f.h.signal(radio_irq::timeout);
    eventIs(f.d.poll(101), RadioEventType::ERROR, radio_status::txTimeout); state(f.d, true, true);
}
void test_tx_done_and_timeout_prefers_timeout() {
    Fixture f; f.tx(); f.h.signal(radio_irq::txDone | radio_irq::timeout);
    eventIs(f.d.poll(101), RadioEventType::ERROR, radio_status::txTimeout); state(f.d, true, true);
}
void test_tx_finish_failure_and_stop_recovery() {
    Fixture f; f.tx(); f.h.finishTxCode = injected; f.h.signal(radio_irq::txDone);
    eventIs(f.d.poll(101), RadioEventType::ERROR, injected); state(f.d, true, false);
    TEST_ASSERT_EQUAL_INT16(0, f.d.stop()); state(f.d, true, true);
}
void test_tx_finish_failure_overrides_timeout_flag() {
    Fixture f; f.tx(); f.h.finishTxCode = injected; f.h.signal(radio_irq::timeout);
    eventIs(f.d.poll(101), RadioEventType::ERROR, injected); state(f.d, true, false);
}
void test_tx_deadline_immediately_before_expiration() {
    Fixture f; f.tx(); eventIs(f.d.poll(100 + kTxTimeoutUs - 1), RadioEventType::NONE, 0);
    state(f.d, true, true, false, true); TEST_ASSERT_EQUAL_UINT(0, f.h.count(HardwareCall::STANDBY));
}
void test_tx_deadline_at_expiration() {
    Fixture f; f.tx(); eventIs(f.d.poll(100 + kTxTimeoutUs), RadioEventType::ERROR, radio_status::txTimeout);
    state(f.d, true, true); order(f.h, {HardwareCall::SIGNAL, HardwareCall::CLEAR_SIGNAL, HardwareCall::STANDBY});
}
void test_tx_deadline_immediately_after_expiration() {
    Fixture f; f.tx(); eventIs(f.d.poll(100 + kTxTimeoutUs + 1), RadioEventType::ERROR, radio_status::txTimeout);
    state(f.d, true, true); order(f.h, {HardwareCall::SIGNAL, HardwareCall::CLEAR_SIGNAL, HardwareCall::STANDBY});
}
void test_tx_deadline_precedes_pending_tx_done() {
    Fixture f; f.tx(); f.h.signal(radio_irq::txDone);
    eventIs(f.d.poll(100 + kTxTimeoutUs), RadioEventType::ERROR, radio_status::txTimeout);
    order(f.h, {HardwareCall::SIGNAL, HardwareCall::CLEAR_SIGNAL, HardwareCall::STANDBY});
}
void test_late_poll_preserves_tx_done_captured_before_deadline() {
    for (const uint64_t start : {uint64_t{100}, uint64_t{UINT32_MAX} - kTxTimeoutUs / 2}) {
        Fixture f;
        f.tx(static_cast<uint32_t>(start));
        const auto done = start + kTxTimeoutUs - 1;
        f.h.signal(radio_irq::txDone);
        f.h.irqTimeValid = true;
        f.h.irqTimeUs = done;
        const auto e = f.d.poll(done + 2);
        eventIs(e, RadioEventType::TX_DONE, 0);
        TEST_ASSERT_TRUE(e.hasCompletionTime);
        TEST_ASSERT_FALSE(e.completionTimeEstimated);
        TEST_ASSERT_EQUAL_UINT64(done, e.completionUs);
        state(f.d, true, true);
    }
}
void test_late_poll_rejects_stale_late_and_ambiguous_irq() {
    constexpr uint32_t start = 100;
    constexpr uint32_t deadline = start + kTxTimeoutUs;
    for (const auto capturedAt : {start - 1, deadline, deadline + 2}) {
        Fixture f;
        f.tx(start);
        f.h.signal(radio_irq::txDone);
        f.h.irqTimeValid = true;
        f.h.irqTimeUs = capturedAt;
        eventIs(f.d.poll(deadline + 1), RadioEventType::ERROR, radio_status::txTimeout);
        TEST_ASSERT_EQUAL_UINT(0, f.h.count(HardwareCall::FLAGS));
    }
    for (const auto flags : {uint32_t{0}, radio_irq::txDone | radio_irq::timeout}) {
        Fixture f;
        f.tx(start);
        f.h.signal(flags);
        f.h.irqTimeValid = true;
        f.h.irqTimeUs = deadline - 1;
        eventIs(f.d.poll(deadline + 1), RadioEventType::ERROR, radio_status::txTimeout);
        TEST_ASSERT_EQUAL_UINT(0, f.h.count(HardwareCall::FINISH_TX));
    }
}
void test_tx_deadline_standby_failure_and_receive_recovery() {
    Fixture f; f.tx(); f.h.standbyCode = injected;
    eventIs(f.d.poll(100 + kTxTimeoutUs), RadioEventType::ERROR, injected); state(f.d, true, false);
    order(f.h, {HardwareCall::SIGNAL, HardwareCall::CLEAR_SIGNAL, HardwareCall::STANDBY}); f.h.standbyCode = 0;
    TEST_ASSERT_EQUAL_INT16(0, f.d.receive()); state(f.d, true, true, true);
}
// Transmit and poll share the 64-bit monotonic clock, so a deadline that
// crosses 2^32 us does not wrap.
void test_tx_deadline_across_uint32_wrap() {
    constexpr uint64_t start = UINT32_MAX - 1000;
    constexpr uint64_t deadline = start + kTxTimeoutUs;
    Fixture f; f.tx(start);
    eventIs(f.d.poll(start + 1), RadioEventType::NONE, 0);
    eventIs(f.d.poll(deadline - 1), RadioEventType::NONE, 0); state(f.d, true, true, false, true);
    eventIs(f.d.poll(deadline), RadioEventType::ERROR, radio_status::txTimeout); state(f.d, true, true);
}
void test_tx_deadline_after_uint32_wrap() {
    constexpr uint64_t start = UINT32_MAX - kTxTimeoutUs / 2;
    Fixture f; f.tx(start);
    eventIs(f.d.poll(start + kTxTimeoutUs + 1), RadioEventType::ERROR, radio_status::txTimeout);
    state(f.d, true, true);
}
// A transmission that never completes leaves the driver healthy, and a retune ends the FAULT of a failed start (ERR-267).
void test_two_failed_transmissions_in_a_row_stall_the_transmitter() {
    for (const bool starts : {true, false}) {
        Fixture f; f.init();
        uint64_t now = 100;
        const auto fail = [&] {
            f.h.startTxCode = starts ? 0 : injected;
            TEST_ASSERT_EQUAL_INT16(f.h.startTxCode, f.d.transmit(f.packet, kHeaderSize, now));
            now += kTxTimeoutUs;
            if (starts) eventIs(f.d.poll(now), RadioEventType::ERROR, radio_status::txTimeout);
            f.h.startTxCode = 0;
            TEST_ASSERT_EQUAL_INT16(0, f.d.setSpreadingFactor(9));
            TEST_ASSERT_EQUAL_INT16(0, f.d.receive());
            state(f.d, true, true, true);
        };
        fail();
        TEST_ASSERT_FALSE(f.d.txStalled());
        TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, now));
        f.h.signal(radio_irq::txDone);
        eventIs(f.d.poll(++now), RadioEventType::TX_DONE, 0);  // One that ends clears the count.
        f.h.signal(0, false);
        fail();
        TEST_ASSERT_FALSE(f.d.txStalled());
        fail();
        TEST_ASSERT_TRUE(f.d.txStalled());
        TEST_ASSERT_FALSE(f.d.txUnproven());
        TEST_ASSERT_EQUAL_INT16(0, f.d.begin({}));
        TEST_ASSERT_FALSE(f.d.txStalled());
        TEST_ASSERT_TRUE(f.d.txUnproven());  // Only a transmission that ends shows that the restart helped (ERR-283).
        fail();
        TEST_ASSERT_EQUAL_INT16(0, f.d.begin({}));
        TEST_ASSERT_TRUE(f.d.txUnproven());
        // Neither does one that the chip ends with an error.
        TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, now));
        f.h.finishTxCode = starts ? 0 : injected;
        f.h.signal(starts ? radio_irq::timeout : radio_irq::txDone);
        eventIs(f.d.poll(++now), RadioEventType::ERROR, starts ? radio_status::txTimeout : injected);
        TEST_ASSERT_TRUE(f.d.txUnproven());
        f.h.finishTxCode = 0;
        f.h.signal(0, false);
        TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, now));
        f.h.signal(radio_irq::txDone);
        eventIs(f.d.poll(++now), RadioEventType::TX_DONE, 0);
        TEST_ASSERT_FALSE(f.d.txUnproven());
        f.h.resetTrace();
    }
}
void test_irrelevant_irq_does_not_extend_tx_deadline() {
    Fixture f; f.tx(); f.h.signal(unrelated);
    eventIs(f.d.poll(100 + kTxTimeoutUs - 1), RadioEventType::NONE, 0);
    f.h.resetTrace(); eventIs(f.d.poll(100 + kTxTimeoutUs), RadioEventType::ERROR, radio_status::txTimeout);
    order(f.h, {HardwareCall::SIGNAL, HardwareCall::CLEAR_SIGNAL, HardwareCall::STANDBY});
}
void test_rx_minimum_packet_and_call_order() {
    Fixture f; f.rx(); const auto e = f.receiveEvent();
    eventIs(e, RadioEventType::RX_DONE, 0, true); state(f.d, true, true);
    TEST_ASSERT_EQUAL_UINT(kHeaderSize, e.length); TEST_ASSERT_EQUAL_UINT(kHeaderSize, f.h.readLength);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(f.packet, e.bytes, e.length);
    TEST_ASSERT_EQUAL_FLOAT(f.h.rssi, e.rssi); TEST_ASSERT_EQUAL_FLOAT(f.h.snr, e.snr);
    order(f.h, {HardwareCall::SIGNAL, HardwareCall::CLEAR_SIGNAL, HardwareCall::FLAGS, HardwareCall::STANDBY,
        HardwareCall::LENGTH, HardwareCall::READ, HardwareCall::RSSI, HardwareCall::SNR, HardwareCall::FINISH_RX});
}
void test_rx_maximum_packet_no_buffer_overrun() {
    Fixture f; f.rx(); f.h.packetLength = kRadioPacketLimit; const auto e = f.receiveEvent();
    eventIs(e, RadioEventType::RX_DONE, 0, true); TEST_ASSERT_EQUAL_UINT(kRadioPacketLimit, e.length);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(f.packet, e.bytes, kRadioPacketLimit); TEST_ASSERT_FALSE(f.h.violation);
}
void test_rx_timeout_no_payload_or_metrics() {
    Fixture f; f.rx(); eventIs(f.receiveEvent(radio_irq::timeout), RadioEventType::RX_TIMEOUT, radio_status::rxTimeout);
    state(f.d, true, true); f.noMetrics();
    TEST_ASSERT_EQUAL_UINT(0, f.h.count(HardwareCall::READ)); TEST_ASSERT_EQUAL_UINT(1, f.h.count(HardwareCall::FINISH_RX));
}
void test_rx_crc_error_without_rx_done() {
    Fixture f; f.rx(); eventIs(f.receiveEvent(radio_irq::crcError), RadioEventType::CRC_ERROR, radio_status::crcMismatch);
    state(f.d, true, true); f.noMetrics(); TEST_ASSERT_EQUAL_UINT(0, f.h.count(HardwareCall::READ));
}
void test_rx_header_error_without_valid_header() {
    Fixture f; f.rx(); eventIs(f.receiveEvent(radio_irq::headerError), RadioEventType::CRC_ERROR, radio_status::crcMismatch);
    state(f.d, true, true); f.noMetrics(); TEST_ASSERT_EQUAL_UINT(0, f.h.count(HardwareCall::READ));
}
void test_rx_header_error_with_valid_header_and_rx_done_is_accepted() {
    Fixture f; f.rx(); eventIs(f.receiveEvent(radio_irq::rxDone | radio_irq::headerError | radio_irq::headerValid),
        RadioEventType::RX_DONE, 0, true); state(f.d, true, true);
}
void test_rx_header_error_with_valid_header_alone_waits() {
    Fixture f; f.rx(); eventIs(f.receiveEvent(radio_irq::headerError | radio_irq::headerValid), RadioEventType::NONE, 0);
    state(f.d, true, true, true); TEST_ASSERT_EQUAL_UINT(0, f.h.count(HardwareCall::STANDBY));
}
void test_rx_crc_overrides_valid_header_and_rx_done() {
    Fixture f; f.rx(); eventIs(f.receiveEvent(radio_irq::rxDone | radio_irq::headerValid | radio_irq::crcError),
        RadioEventType::CRC_ERROR, radio_status::crcMismatch); f.noMetrics();
}
void test_rx_timeout_precedes_crc_and_data() {
    Fixture f; f.rx(); eventIs(f.receiveEvent(radio_irq::timeout | radio_irq::rxDone | radio_irq::crcError),
        RadioEventType::RX_TIMEOUT, radio_status::rxTimeout); f.noMetrics();
    TEST_ASSERT_EQUAL_UINT(0, f.h.count(HardwareCall::READ));
}
void test_rx_ignores_nonterminal_flags() {
    Fixture f; f.rx();
    for (uint32_t flags : {uint32_t(0), unrelated, radio_irq::txDone, radio_irq::headerValid}) {
        eventIs(f.receiveEvent(flags), RadioEventType::NONE, 0); state(f.d, true, true, true);
    }
    TEST_ASSERT_EQUAL_UINT(0, f.h.count(HardwareCall::STANDBY)); f.noMetrics();
}
void test_rx_every_short_packet_length() {
    for (size_t length = 0; length < kHeaderSize; ++length) {
        Fixture f; f.rx(); f.h.packetLength = length; const auto e = f.receiveEvent();
        eventIs(e, RadioEventType::ERROR, radio_status::packetTooLong); TEST_ASSERT_EQUAL_UINT(length, e.length);
        TEST_ASSERT_EQUAL_UINT(0, f.h.count(HardwareCall::READ)); TEST_ASSERT_EQUAL_UINT(1, f.h.count(HardwareCall::FINISH_RX));
        state(f.d, true, true); f.noMetrics();
    }
}
void test_rx_oversize_lengths_never_read_buffer() {
    for (size_t length : {kRadioPacketLimit + 1, size_t(256), std::numeric_limits<size_t>::max()}) {
        Fixture f; f.rx(); f.h.packetLength = length; const auto e = f.receiveEvent();
        eventIs(e, RadioEventType::ERROR, radio_status::packetTooLong); TEST_ASSERT_EQUAL_UINT(length, e.length);
        TEST_ASSERT_EQUAL_UINT(0, f.h.count(HardwareCall::READ)); TEST_ASSERT_FALSE(f.h.violation); f.noMetrics();
    }
}
void test_rx_read_failure_propagates_without_metrics() {
    Fixture f; f.rx(); f.h.readCode = injected;
    eventIs(f.receiveEvent(), RadioEventType::ERROR, injected); state(f.d, true, true); f.noMetrics();
    TEST_ASSERT_EQUAL_UINT(1, f.h.count(HardwareCall::FINISH_RX));
}
void test_rx_read_crc_failure_is_classified() {
    Fixture f; f.rx(); f.h.readCode = radio_status::crcMismatch;
    eventIs(f.receiveEvent(), RadioEventType::CRC_ERROR, radio_status::crcMismatch); state(f.d, true, true); f.noMetrics();
}
void test_rx_read_timeout_retains_generic_error_classification() {
    Fixture f; f.rx(); f.h.readCode = radio_status::rxTimeout;
    eventIs(f.receiveEvent(), RadioEventType::ERROR, radio_status::rxTimeout); state(f.d, true, true); f.noMetrics();
}
void test_rx_standby_failure_skips_payload_and_finish() {
    Fixture f; f.rx(); f.h.standbyCode = injected;
    eventIs(f.receiveEvent(), RadioEventType::ERROR, injected); state(f.d, true, false); f.noMetrics();
    TEST_ASSERT_EQUAL_UINT(0, f.h.count(HardwareCall::READ)); TEST_ASSERT_EQUAL_UINT(0, f.h.count(HardwareCall::FINISH_RX));
}
void test_rx_finish_failure_retains_successful_read_metrics() {
    Fixture f; f.rx(); f.h.finishRxCode = cleanupError; const auto e = f.receiveEvent();
    eventIs(e, RadioEventType::ERROR, cleanupError, true); state(f.d, true, false);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(f.packet, e.bytes, kHeaderSize);
    TEST_ASSERT_EQUAL_FLOAT(f.h.rssi, e.rssi); TEST_ASSERT_EQUAL_FLOAT(f.h.snr, e.snr);
}
void test_rx_finish_failure_overrides_timeout_or_crc() {
    for (uint32_t flags : {radio_irq::timeout, radio_irq::crcError, radio_irq::headerError}) {
        Fixture f; f.rx(); f.h.finishRxCode = cleanupError;
        eventIs(f.receiveEvent(flags), RadioEventType::ERROR, cleanupError); state(f.d, true, false); f.noMetrics();
    }
}
void test_rx_finish_failure_overrides_length_error() {
    Fixture f; f.rx(); f.h.packetLength = kRadioPacketLimit + 1; f.h.finishRxCode = cleanupError;
    eventIs(f.receiveEvent(), RadioEventType::ERROR, cleanupError); state(f.d, true, false); f.noMetrics();
}
void test_rx_finish_failure_overrides_read_error() {
    Fixture f; f.rx(); f.h.readCode = injected; f.h.finishRxCode = cleanupError;
    eventIs(f.receiveEvent(), RadioEventType::ERROR, cleanupError); state(f.d, true, false); f.noMetrics();
}
void test_rx_recovery_after_cleanup_failure() {
    Fixture f; f.rx(); f.h.finishRxCode = injected;
    eventIs(f.receiveEvent(), RadioEventType::ERROR, injected, true); state(f.d, true, false);
    f.h.finishRxCode = 0; f.h.signal(0, false);
    TEST_ASSERT_EQUAL_INT16(0, f.d.receive()); state(f.d, true, true, true);
    eventIs(f.receiveEvent(), RadioEventType::RX_DONE, 0, true); state(f.d, true, true);
}
void test_metrics_not_reused_after_previous_success() {
    Fixture f; f.rx(); eventIs(f.receiveEvent(), RadioEventType::RX_DONE, 0, true);
    TEST_ASSERT_EQUAL_INT16(0, f.d.receive()); f.h.resetTrace();
    const auto e = f.receiveEvent(radio_irq::crcError);
    eventIs(e, RadioEventType::CRC_ERROR, radio_status::crcMismatch);
    TEST_ASSERT_EQUAL_FLOAT(0, e.rssi); TEST_ASSERT_EQUAL_FLOAT(0, e.snr); TEST_ASSERT_EQUAL_UINT(0, e.length); f.noMetrics();
}
void test_stop_before_initialization() {
    Fixture f; TEST_ASSERT_EQUAL_INT16(0, f.d.stop()); state(f.d, false, false); order(f.h, {});
}
void test_stop_success_from_rx() {
    Fixture f; f.rx(); TEST_ASSERT_EQUAL_INT16(0, f.d.stop()); state(f.d, true, true); order(f.h, {HardwareCall::STANDBY});
}
void test_stop_success_from_tx_cancels_deadline() {
    Fixture f; f.tx(); TEST_ASSERT_EQUAL_INT16(0, f.d.stop()); state(f.d, true, true);
    f.h.resetTrace(); eventIs(f.d.poll(100 + kTxTimeoutUs), RadioEventType::NONE, 0); order(f.h, {});
}
void test_stop_success_from_idle() {
    Fixture f; f.init(); TEST_ASSERT_EQUAL_INT16(0, f.d.stop()); state(f.d, true, true); order(f.h, {HardwareCall::STANDBY});
}
void test_stop_failure_from_rx_and_successful_stop_recovery() {
    Fixture f; f.rx(); f.h.standbyCode = injected;
    TEST_ASSERT_EQUAL_INT16(injected, f.d.stop()); state(f.d, true, false);
    f.h.resetTrace(); eventIs(f.d.poll(100), RadioEventType::NONE, 0); order(f.h, {});
    f.h.standbyCode = 0; TEST_ASSERT_EQUAL_INT16(0, f.d.stop()); state(f.d, true, true);
}
void test_stop_failure_from_tx() {
    Fixture f; f.tx(); f.h.standbyCode = injected;
    TEST_ASSERT_EQUAL_INT16(injected, f.d.stop()); state(f.d, true, false);
    f.h.resetTrace(); eventIs(f.d.poll(100 + kTxTimeoutUs), RadioEventType::NONE, 0); order(f.h, {});
}
void test_repeated_rx_tx_transactions_reset_events_and_deadlines() {
    Fixture f; f.init();
    for (uint32_t i = 0; i < 32; ++i) {
        f.h.resetTrace(); f.h.signal(0, false);
        TEST_ASSERT_EQUAL_INT16(0, f.d.receive()); eventIs(f.receiveEvent(), RadioEventType::RX_DONE, 0, true);
        const uint32_t now = UINT32_MAX - 1000 + i * kTxTimeoutUs;
        TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, now));
        f.h.signal(radio_irq::txDone);
        const auto e = f.d.poll(now + 1); eventIs(e, RadioEventType::TX_DONE, 0);
        TEST_ASSERT_EQUAL_UINT(0, e.length); state(f.d, true, true); TEST_ASSERT_FALSE(f.h.violation);
    }
}
// Airtime accounting at the single SET_TX path.
regulatory::AccessRules dutyRules(uint64_t windowS = 100, uint64_t limitUs = 3000000) {
    regulatory::AccessRules rules;
    rules.duty.windowUs = windowS * 1000000u;
    rules.duty.limitUs = limitUs;
    return rules;
}
constexpr uint64_t kPastBoot = 102 * 1000000ull;  // One window and one 1.5625 s bucket after boot.
uint32_t headerAir(uint8_t sf = phy::dataSf) {
    return static_cast<uint32_t>(lora::timeOnAirUs(phy::params(sf), kHeaderSize));
}

void test_airtime_refusal_never_touches_the_radio() {
    Fixture f; f.init();
    f.d.configureAirtime(dutyRules(), 0);
    // The boot charge assumes the whole budget was used just before boot.
    TEST_ASSERT_EQUAL_INT16(radio_status::txAirtimeRefused, f.d.transmit(f.packet, kHeaderSize, 1000));
    order(f.h, {}); state(f.d, true, true);
    TEST_ASSERT_EQUAL_UINT32(1, f.d.airtime().totals().refused);
    TEST_ASSERT_EQUAL_INT16(radio_status::txAirtimeRefused, f.d.transmit(f.packet, kHeaderSize, 99 * 1000000ull));
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, kPastBoot));
    TEST_ASSERT_EQUAL_UINT64(headerAir() + kTxTimeoutUs, f.d.airtime().totals().txUs);
}
void test_airtime_budget_exhausts_and_rolls_over() {
    Fixture f; f.init();
    f.d.configureAirtime(dutyRules(), 0);
    const auto air = headerAir();
    uint64_t now = kPastBoot;
    unsigned sent = 0;
    // Bounded, so a driver that never refuses fails instead of looping.
    int16_t code = 0;
    for (; sent < 2 * 1000000 / air; ++sent) {
        code = f.d.transmit(f.packet, kHeaderSize, now);
        if (code) break;
        f.h.signal(radio_irq::txDone); f.h.irqTimeValid = true; f.h.irqTimeUs = now + air;
        eventIs(f.d.poll(now + air), RadioEventType::TX_DONE, 0);
        now += air + 1000;
    }
    // Keep watchdog headroom before each packet, including the last one.
    TEST_ASSERT_EQUAL_INT16(radio_status::txAirtimeRefused, code);
    TEST_ASSERT_EQUAL_UINT(1000000 / air, sent);
    TEST_ASSERT_TRUE(f.d.airtime().usedUs(0, now) <= 3000000);
    // The budget returns one window and one bucket after the last charge.
    TEST_ASSERT_EQUAL_INT16(radio_status::txAirtimeRefused, f.d.transmit(f.packet, kHeaderSize, now + 99 * 1000000ull));
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, now + 102 * 1000000ull));
}
void test_airtime_charges_the_current_spreading_factor() {
    Fixture f; f.init();
    f.d.configureAirtime(dutyRules(), 0);
    TEST_ASSERT_EQUAL_INT16(0, f.d.setSpreadingFactor(10));
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, kPastBoot));
    TEST_ASSERT_EQUAL_UINT64(headerAir(10) + kTxTimeoutUs, f.d.airtime().totals().txUs);
}
void test_airtime_refunds_an_expired_launch_only() {
    Fixture f; f.init();
    f.d.configureAirtime(dutyRules(), 0);
    f.h.startTxCode = radio_status::txLaunchExpired;
    TEST_ASSERT_EQUAL_INT16(radio_status::txLaunchExpired, f.d.transmit(f.packet, kHeaderSize, kPastBoot));
    TEST_ASSERT_EQUAL_UINT64(0, f.d.airtime().totals().txUs);
    TEST_ASSERT_EQUAL_UINT64(0, f.d.airtime().usedUs(0, kPastBoot + headerAir()));
}

void test_standby_failure_refunds_only_the_unlaunched_packet() {
    Fixture f; f.init();
    const auto air = headerAir();
    const auto now = kPastBoot;
    f.d.configureAirtime(dutyRules(100, 2 * air + kTxTimeoutUs), 0);
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, now));
    f.h.signal(radio_irq::txDone);
    eventIs(f.d.poll(now + air), RadioEventType::TX_DONE, 0);
    f.h.standbyCode = injected;
    TEST_ASSERT_EQUAL_INT16(injected, f.d.transmit(f.packet, kHeaderSize, now + air));
    TEST_ASSERT_EQUAL_UINT64(air, f.d.airtime().usedUs(0, now + air));
    TEST_ASSERT_EQUAL_UINT32(1, f.d.airtime().totals().transmissions);
    f.h.standbyCode = 0;
    f.init();
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, now + air + 1));
    TEST_ASSERT_EQUAL_UINT64(2 * air + kTxTimeoutUs, f.d.airtime().usedUs(0, now + air + 1));
}

void test_uncertain_tx_start_retains_a_full_timeout_charge() {
    Fixture f; f.init();
    f.d.configureAirtime(dutyRules(100, 5000000), 0);
    // A post-SET_TX BUSY timeout may mean the radio is still transmitting.
    // A clean reinitialization must not erase its charge.
    const auto reportedAt = kPastBoot + headerAir() + 2000;
    host_clock::set(reportedAt);
    f.h.startTxCode = injected;
    TEST_ASSERT_EQUAL_INT16(injected, f.d.transmit(f.packet, kHeaderSize, kPastBoot + 10));
    TEST_ASSERT_EQUAL_UINT64(headerAir() + kTxTimeoutUs, f.d.airtime().totals().txUs);
    TEST_ASSERT_EQUAL_UINT64(headerAir() + kTxTimeoutUs, f.d.airtime().usedUs(0, reportedAt));
    f.h.startTxCode = 0;
    f.init();
    // The old estimate has ended. The chip's upper bound has time left.
    TEST_ASSERT_EQUAL_INT16(radio_status::txAirtimeRefused,
                           f.d.transmit(f.packet, kHeaderSize, reportedAt + headerAir()));
    order(f.h, {});
    const auto possibleEnd = reportedAt + kTxTimeoutUs;
    TEST_ASSERT_EQUAL_INT16(radio_status::txAirtimeRefused,
                           f.d.transmit(f.packet, kHeaderSize, possibleEnd - 1));
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, possibleEnd));
    TEST_ASSERT_EQUAL_UINT64(2 * (kTxTimeoutUs + headerAir()), f.d.airtime().usedUs(0, possibleEnd));
}
void test_airtime_charges_measured_overrun_and_tx_timeout() {
    Fixture f; f.init();
    f.d.configureAirtime(dutyRules(100, 5000000), 0);
    const auto air = headerAir();
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, kPastBoot));
    // Completion 7 ms later than the computed airtime: 7 ms more is charged.
    f.h.signal(radio_irq::txDone); f.h.irqTimeValid = true; f.h.irqTimeUs = kPastBoot + air + 7000;
    eventIs(f.d.poll(kPastBoot + air + 7000), RadioEventType::TX_DONE, 0);
    TEST_ASSERT_EQUAL_UINT64(air + 7000, f.d.airtime().totals().txUs);
    // A TX timeout charges the whole hardware TX deadline.
    f.h.signal(0, false);
    const uint64_t start = kPastBoot + 1000000;
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, start));
    eventIs(f.d.poll(start + kTxTimeoutUs), RadioEventType::ERROR, radio_status::txTimeout);
    TEST_ASSERT_EQUAL_UINT64(2 * air + 7000 + kTxTimeoutUs, f.d.airtime().totals().txUs);
}
void test_without_rules_every_transmission_is_admitted() {
    Fixture f; f.init();
    f.d.configureAirtime({}, 0);
    TEST_ASSERT_FALSE(f.d.airtime().limited());
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, 0));
    TEST_ASSERT_TRUE(f.d.reserveFrame(0, UINT32_MAX, 15000000));
}

void test_one_percent_reusable_headroom_across_the_rolling_window() {
    using namespace multiclient;
    const auto& profile = *regulatory::find(regulatory::ProfileId::ID_920_923);
    const auto rules = regulatory::accessRules(profile, true);
    constexpr uint64_t first = 7200000000ull;
    for (const auto frameTx : {gatewayFrameTxUs(1), clientFrameTxUs(16)}) {
        for (const auto cadence : {360000000ull, 420000000ull}) {
            AirtimeAccountant counter;
            counter.configure(rules, 0);
            for (unsigned i = 0; i < (cadence == 360000000ull ? 10u : 22u); ++i) {
                const auto now = first + cadence * i;
                const bool admitted = counter.reserveFrame(now, frameTx, kAdaptivePeriodUs, kTxTimeoutUs);
                TEST_ASSERT_EQUAL(cadence == 420000000ull || i < 9, admitted);
                if (!admitted) break;
                TEST_ASSERT_TRUE(counter.admit(now, frameTx));
                counter.settle(now + kAdaptivePeriodUs - 1, frameTx);
                TEST_ASSERT_TRUE(counter.usedUs(0, now + kAdaptivePeriodUs - 1) <= rules.duty.limitUs);
            }
        }
    }
}

void test_profile_packet_and_frame_budgets() {
    using namespace multiclient;
    using regulatory::ProfileId;
    for (const auto& profile : regulatory::kProfiles) {
        for (bool gateway : {false, true}) {
            const auto rules = regulatory::accessRules(profile, gateway);
            const uint64_t budget = profile.id == ProfileId::US_FCC_15_247_FHSS ? 400000 :
                profile.id == ProfileId::US_FCC_15_249 ? UINT64_MAX : 36000000;
            for (uint8_t sf = 7; sf <= 10; ++sf) {
                const uint32_t packets[] = {
                    gateway ? beaconAir(kMaxClients) : requestAir(requestSfFor(sf)),
                    gateway ? grantAir(kMaxClients) : dataAir(kMaxData, sf),
                    gateway ? feedbackAir(kMaxClients) : dataAir(kMaxData, sf),
                };
                const uint32_t frame = gateway ? packets[0] + packets[1] + kAttempts * packets[2]
                                               : packets[0] + kAttempts * packets[1];
                if (gateway) TEST_ASSERT_EQUAL_UINT32(gatewayFrameTxUs(kMaxClients), frame);
                if (!gateway && sf == phy::maxDataSf) TEST_ASSERT_EQUAL_UINT32(clientFrameTxUs(kMaxData), frame);
                AirtimeAccountant counter;
                const uint64_t now = 3700000000ull;
                for (const uint32_t packet : packets) {
                    counter.configure(rules, 0);
                    TEST_ASSERT_EQUAL_UINT64(budget, counter.availableUs(now));
                    TEST_ASSERT_EQUAL(packet <= budget, counter.admit(now, packet));
                }
                counter.configure(rules, 0);
                TEST_ASSERT_EQUAL(frame <= budget, counter.reserveFrame(now, frame, kAdaptivePeriodUs));
            }
        }
    }
}

void test_profile_budget_exact_fill_and_window_boundary() {
    using regulatory::ProfileId;
    for (const auto id : {ProfileId::ID_920_923, ProfileId::US_FCC_15_247_FHSS, ProfileId::EU_868_SRD}) {
        for (bool gateway : {false, true}) {
            const auto rules = regulatory::accessRules(*regulatory::find(id), gateway);
            const auto rule = id == ProfileId::US_FCC_15_247_FHSS ? rules.dwell : rules.duty;
            const uint64_t window = id == ProfileId::US_FCC_15_247_FHSS ? 20000000 : 3600000000ull;
            const uint32_t limit = id == ProfileId::US_FCC_15_247_FHSS ? 400000 : 36000000;
            TEST_ASSERT_EQUAL_UINT64(window, rule.windowUs);
            TEST_ASSERT_EQUAL_UINT64(limit, rule.limitUs);
            const uint64_t bucket = window / AirtimeAccountant::kBucketsPerWindow;
            const uint64_t bootExpiry = window + bucket;
            AirtimeAccountant counter;
            counter.configure(rules, 0);
            TEST_ASSERT_FALSE(counter.admit(bootExpiry - 1, 2));  // Ends after the boot bucket expires.
            TEST_ASSERT_FALSE(counter.admit(bootExpiry, limit + 1));
            TEST_ASSERT_TRUE(counter.admit(bootExpiry, limit - 1));
            TEST_ASSERT_TRUE(counter.admit(bootExpiry + limit - 1, 1));
            TEST_ASSERT_FALSE(counter.admit(bootExpiry + limit, 1));
            const uint64_t expiry = (bootExpiry + limit) / bucket * bucket + bootExpiry;
            TEST_ASSERT_FALSE(counter.admit(expiry - 1, 2));  // Last charge remains until start clears it.
            TEST_ASSERT_TRUE(counter.admit(expiry, limit));
        }
    }
}

void test_actual_completion_bucket_retains_the_full_packet() {
    Fixture f; f.init();
    f.d.configureAirtime(dutyRules(100, 3000000), 0);
    constexpr uint64_t bucket = 100000000 / AirtimeAccountant::kBucketsPerWindow;
    constexpr uint64_t boundary = 70 * bucket;
    const auto air = headerAir();
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, boundary - 1 - air));
    f.h.signal(radio_irq::txDone); f.h.irqTimeValid = true; f.h.irqTimeUs = boundary + 1;
    eventIs(f.d.poll(boundary + 1), RadioEventType::TX_DONE, 0);
    TEST_ASSERT_EQUAL_UINT64(air + 2, f.d.airtime().usedUs(0, boundary + 64 * bucket));
    TEST_ASSERT_EQUAL_UINT64(0, f.d.airtime().usedUs(0, boundary + 65 * bucket));
}

void test_refund_across_bucket_boundary_keeps_prior_airtime() {
    using regulatory::ProfileId;
    for (const auto id : {ProfileId::ID_920_923, ProfileId::US_FCC_15_247_FHSS, ProfileId::EU_868_SRD}) {
        const auto rules = regulatory::accessRules(*regulatory::find(id), true);
        const unsigned ruleIndex = rules.dwell.active() ? 1 : 0;
        const auto rule = ruleIndex ? rules.dwell : rules.duty;
        const uint64_t bucket = rule.windowUs / AirtimeAccountant::kBucketsPerWindow;
        const uint64_t firstEnd = 70 * bucket + bucket / 2;
        const uint64_t rollover = 135 * bucket;
        const auto halfBudget = uint32_t(rule.limitUs / 2);

        AirtimeAccountant counter;
        counter.configure(rules, 0);
        TEST_ASSERT_TRUE(counter.admit(firstEnd - halfBudget, halfBudget));
        counter.settle(firstEnd, halfBudget);
        TEST_ASSERT_TRUE(counter.admit(rollover - 1, halfBudget));
        counter.refund();
        TEST_ASSERT_EQUAL_UINT64(halfBudget, counter.usedUs(ruleIndex, rollover - 1));
        TEST_ASSERT_FALSE(counter.admit(rollover - 1, halfBudget + 1));
        TEST_ASSERT_TRUE(counter.admit(rollover, uint32_t(rule.limitUs)));
    }
}

void test_packet_charge_is_visible_immediately_after_early_completion() {
    Fixture f; f.init();
    const auto air = headerAir();
    f.d.configureAirtime(dutyRules(100, air + kTxTimeoutUs), 0);
    constexpr uint64_t bucket = 100000000 / AirtimeAccountant::kBucketsPerWindow;
    constexpr uint64_t boundary = 70 * bucket;
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, boundary - air));
    f.h.signal(radio_irq::txDone); f.h.irqTimeValid = true; f.h.irqTimeUs = boundary - 2;
    eventIs(f.d.poll(boundary - 2), RadioEventType::TX_DONE, 0);
    TEST_ASSERT_EQUAL_UINT64(air, f.d.airtime().usedUs(0, boundary - 1));
    TEST_ASSERT_EQUAL_INT16(radio_status::txAirtimeRefused, f.d.transmit(f.packet, kHeaderSize, boundary - 1));
}

void test_nominal_credit_alone_cannot_launch() {
    Fixture f; f.init();
    f.d.configureAirtime(dutyRules(100, headerAir()), 0);
    TEST_ASSERT_EQUAL_INT16(radio_status::txAirtimeRefused,
                           f.d.transmit(f.packet, kHeaderSize, kPastBoot));
    order(f.h, {});
}

void test_admission_and_frame_headroom_boundaries() {
    const uint32_t bound = headerAir() + kTxTimeoutUs;
    for (const auto limit : {bound - 1, bound, bound + 1}) {
        Fixture f; f.init();
        f.d.configureAirtime(dutyRules(100, limit), 0);
        TEST_ASSERT_EQUAL(limit >= bound,
                          f.d.reserveFrame(kPastBoot, headerAir(), multiclient::kAdaptivePeriodUs));
        TEST_ASSERT_EQUAL_INT16(limit < bound ? radio_status::txAirtimeRefused : 0,
                               f.d.transmit(f.packet, kHeaderSize, kPastBoot));
        if (limit < bound) { order(f.h, {}); continue; }
        TEST_ASSERT_EQUAL_UINT64(bound, f.d.airtime().usedUs(0, kPastBoot));
        f.h.signal(radio_irq::txDone);
        f.h.irqTimeValid = true;
        f.h.irqTimeUs = kPastBoot + headerAir();
        // A delayed service loop retains the later standby time for billing,
        // while the link still receives the captured completion timestamp.
        const auto event = f.d.poll(f.h.irqTimeUs + 1);
        eventIs(event, RadioEventType::TX_DONE, 0);
        TEST_ASSERT_EQUAL_UINT64(f.h.irqTimeUs, event.completionUs);
        TEST_ASSERT_EQUAL_UINT64(headerAir() + 1, f.d.airtime().usedUs(0, f.h.irqTimeUs + 1));
    }
}

void test_failed_stop_and_reinit_preserve_unresolved_charge() {
    Fixture f; f.init();
    const uint32_t bound = headerAir() + kTxTimeoutUs;
    f.d.configureAirtime(dutyRules(100, 2 * bound), 0);
    const uint64_t startReturned = kPastBoot + headerAir() + 1;
    host_clock::set(startReturned);
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, kPastBoot));
    f.h.standbyCode = injected;
    TEST_ASSERT_EQUAL_INT16(injected, f.d.stop());
    f.h.standbyCode = 0;
    f.init();
    const auto possibleEnd = startReturned + kTxTimeoutUs;
    TEST_ASSERT_EQUAL_INT16(radio_status::txAirtimeRefused,
                           f.d.transmit(f.packet, kHeaderSize, possibleEnd - 1));
    order(f.h, {});
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, possibleEnd));
    TEST_ASSERT_EQUAL_UINT64(2 * bound, f.d.airtime().usedUs(0, possibleEnd));
}

void test_unusable_tx_timestamp_settles_the_charge_at_poll_time() {
    Fixture f; f.init();
    const auto air = headerAir();
    f.d.configureAirtime(dutyRules(100, air + kTxTimeoutUs), 0);
    constexpr uint64_t bucket = 100000000 / AirtimeAccountant::kBucketsPerWindow;
    constexpr uint64_t boundary = 70 * bucket;
    const uint64_t started = boundary - air;
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, started));
    f.h.signal(radio_irq::txDone); f.h.irqTimeValid = true; f.h.irqTimeUs = started - 1;
    eventIs(f.d.poll(boundary + 1), RadioEventType::TX_DONE, 0);
    TEST_ASSERT_EQUAL_UINT64(air + 1, f.d.airtime().usedUs(0, boundary + 1));
    TEST_ASSERT_EQUAL_UINT64(air + 1, f.d.airtime().totals().txUs);
}

void test_early_timeout_irq_charges_the_hardware_deadline() {
    Fixture f; f.init();
    f.d.configureAirtime(dutyRules(100, headerAir() + kTxTimeoutUs), 0);
    constexpr uint64_t started = 110000000;
    TEST_ASSERT_EQUAL_INT16(0, f.d.transmit(f.packet, kHeaderSize, started));
    f.h.signal(radio_irq::timeout);
    eventIs(f.d.poll(started + 1), RadioEventType::ERROR, radio_status::txTimeout);
    TEST_ASSERT_EQUAL_UINT64(headerAir() + kTxTimeoutUs, f.d.airtime().usedUs(0, started + 1));
    TEST_ASSERT_EQUAL_UINT64(headerAir() + kTxTimeoutUs, f.d.airtime().totals().txUs);
}
}  // namespace

void setUp() { host_clock::set(0); }
void tearDown() {}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_init_success_and_order);
    RUN_TEST(test_init_radio_failure_short_circuits);
    RUN_TEST(test_init_header_failure_short_circuits);
    RUN_TEST(test_init_crc_failure_does_not_enable_irq);
    RUN_TEST(test_failed_init_rejects_operations_and_poll);
    RUN_TEST(test_init_retry_after_failure);
    RUN_TEST(test_failed_reinitialization_requires_a_successful_begin);
    RUN_TEST(test_uninitialized_poll_ignores_irq);
    RUN_TEST(test_receive_before_init);
    RUN_TEST(test_receive_while_transmitting_preserves_tx);
    RUN_TEST(test_receive_start_clears_latch_and_enters_rx);
    RUN_TEST(test_receive_start_failure_and_recovery);
    RUN_TEST(test_receive_restart_while_receiving);
    RUN_TEST(test_transmit_null_buffer);
    RUN_TEST(test_transmit_every_short_length);
    RUN_TEST(test_transmit_oversize_lengths);
    RUN_TEST(test_transmit_maximum_valid_packet_and_order);
    RUN_TEST(test_transmit_before_init);
    RUN_TEST(test_transmit_while_transmitting_preserves_packet_and_deadline);
    RUN_TEST(test_transmit_standby_failure);
    RUN_TEST(test_transmit_start_failure_then_receive_recovery);
    RUN_TEST(test_transmit_from_rx_and_fault);
    RUN_TEST(test_airtime_forwards_length_and_result);
    RUN_TEST(test_idle_poll_does_not_touch_hardware);
    RUN_TEST(test_tx_poll_no_pending_irq);
    RUN_TEST(test_rx_poll_no_pending_irq);
    RUN_TEST(test_latched_irq_with_low_gpio_is_consumed);
    RUN_TEST(test_high_gpio_without_latched_irq_is_consumed);
    RUN_TEST(test_tx_ignores_unrelated_and_zero_flags);
    RUN_TEST(test_tx_done_and_completion_order);
    RUN_TEST(test_tx_hardware_timeout_keeps_idle_after_successful_finish);
    RUN_TEST(test_tx_done_and_timeout_prefers_timeout);
    RUN_TEST(test_tx_finish_failure_and_stop_recovery);
    RUN_TEST(test_tx_finish_failure_overrides_timeout_flag);
    RUN_TEST(test_tx_deadline_immediately_before_expiration);
    RUN_TEST(test_tx_deadline_at_expiration);
    RUN_TEST(test_tx_deadline_immediately_after_expiration);
    RUN_TEST(test_tx_deadline_precedes_pending_tx_done);
    RUN_TEST(test_late_poll_preserves_tx_done_captured_before_deadline);
    RUN_TEST(test_late_poll_rejects_stale_late_and_ambiguous_irq);
    RUN_TEST(test_tx_deadline_standby_failure_and_receive_recovery);
    RUN_TEST(test_tx_deadline_across_uint32_wrap);
    RUN_TEST(test_tx_deadline_after_uint32_wrap);
    RUN_TEST(test_two_failed_transmissions_in_a_row_stall_the_transmitter);
    RUN_TEST(test_irrelevant_irq_does_not_extend_tx_deadline);
    RUN_TEST(test_rx_minimum_packet_and_call_order);
    RUN_TEST(test_rx_maximum_packet_no_buffer_overrun);
    RUN_TEST(test_rx_timeout_no_payload_or_metrics);
    RUN_TEST(test_rx_crc_error_without_rx_done);
    RUN_TEST(test_rx_header_error_without_valid_header);
    RUN_TEST(test_rx_header_error_with_valid_header_and_rx_done_is_accepted);
    RUN_TEST(test_rx_header_error_with_valid_header_alone_waits);
    RUN_TEST(test_rx_crc_overrides_valid_header_and_rx_done);
    RUN_TEST(test_rx_timeout_precedes_crc_and_data);
    RUN_TEST(test_rx_ignores_nonterminal_flags);
    RUN_TEST(test_rx_every_short_packet_length);
    RUN_TEST(test_rx_oversize_lengths_never_read_buffer);
    RUN_TEST(test_rx_read_failure_propagates_without_metrics);
    RUN_TEST(test_rx_read_crc_failure_is_classified);
    RUN_TEST(test_rx_read_timeout_retains_generic_error_classification);
    RUN_TEST(test_rx_standby_failure_skips_payload_and_finish);
    RUN_TEST(test_rx_finish_failure_retains_successful_read_metrics);
    RUN_TEST(test_rx_finish_failure_overrides_timeout_or_crc);
    RUN_TEST(test_rx_finish_failure_overrides_length_error);
    RUN_TEST(test_rx_finish_failure_overrides_read_error);
    RUN_TEST(test_rx_recovery_after_cleanup_failure);
    RUN_TEST(test_metrics_not_reused_after_previous_success);
    RUN_TEST(test_stop_before_initialization);
    RUN_TEST(test_stop_success_from_rx);
    RUN_TEST(test_stop_success_from_tx_cancels_deadline);
    RUN_TEST(test_stop_success_from_idle);
    RUN_TEST(test_stop_failure_from_rx_and_successful_stop_recovery);
    RUN_TEST(test_stop_failure_from_tx);
    RUN_TEST(test_repeated_rx_tx_transactions_reset_events_and_deadlines);
    RUN_TEST(test_airtime_refusal_never_touches_the_radio);
    RUN_TEST(test_airtime_budget_exhausts_and_rolls_over);
    RUN_TEST(test_airtime_charges_the_current_spreading_factor);
    RUN_TEST(test_airtime_refunds_an_expired_launch_only);
    RUN_TEST(test_standby_failure_refunds_only_the_unlaunched_packet);
    RUN_TEST(test_uncertain_tx_start_retains_a_full_timeout_charge);
    RUN_TEST(test_airtime_charges_measured_overrun_and_tx_timeout);
    RUN_TEST(test_profile_packet_and_frame_budgets);
    RUN_TEST(test_profile_budget_exact_fill_and_window_boundary);
    RUN_TEST(test_actual_completion_bucket_retains_the_full_packet);
    RUN_TEST(test_refund_across_bucket_boundary_keeps_prior_airtime);
    RUN_TEST(test_packet_charge_is_visible_immediately_after_early_completion);
    RUN_TEST(test_unusable_tx_timestamp_settles_the_charge_at_poll_time);
    RUN_TEST(test_early_timeout_irq_charges_the_hardware_deadline);
    RUN_TEST(test_nominal_credit_alone_cannot_launch);
    RUN_TEST(test_admission_and_frame_headroom_boundaries);
    RUN_TEST(test_failed_stop_and_reinit_preserve_unresolved_charge);
    RUN_TEST(test_without_rules_every_transmission_is_admitted);
    RUN_TEST(test_one_percent_reusable_headroom_across_the_rolling_window);
    return UNITY_END();
}
