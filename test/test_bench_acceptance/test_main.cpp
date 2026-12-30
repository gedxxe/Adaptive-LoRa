// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// HOST fixture only. The real link, security and SerialLogger run over LinkPair.
#include <cstdlib>
#include <fstream>
#include <Arduino.h>
#include <unity.h>
#include "app/record_filter.h"
#include "support/link_pair.h"

using namespace adaptive_lora;
using namespace adaptive_lora::test;
using namespace adaptive_lora::multiclient;

namespace {
constexpr uint8_t sample[] = "ID=0002|SEQ=0001|MSG=HELLO WORLD";

struct Fixture {
    size_t deliveries = 0;
    uint16_t records = 0;
    LinkPair net;
    std::vector<std::string> logs;
    std::vector<unsigned> starts;
    RecordSink filter{1, receive, this};  // Used only by the run with repeats.
    uint8_t kept[sizeof(sample) - 1]{};    // The record that the Client keeps until its ACK, also over a reset.
    bool keeping = false;
    std::string timing = "stream,tx_index,event,frame_id,sequence,slot_us,edge_us,end_us\n";

    explicit Fixture(uint16_t clients, ScheduleMode rule, bool repeats = false)
        : net(clients, repeats ? RecordSink::deliver : receive, repeats ? static_cast<void*>(&filter) : this, 0, nullptr, rule), logs(net.size()), starts(net.size()) {
        net.snrDb = 5;
        const std::string profile = "event=RF_PROFILE,profile=US_FCC_15_249,revision=1,duty_ppm=1000000,duty_window_s=0\n";
        for (auto& log : logs) log = profile;
        logs[0] += "event=SCHEDULE_CONFIG,period_us=" + std::to_string(beacon_frame::v10::kFrameUs) +
                   ",registered_count=" + std::to_string(clients) +
                   ",payload_ceiling_bytes=" + std::to_string(kDefaultPayloadCeiling) + ",scheduler=" + scheduleModeName(rule) + "\n";
        net.serialCapture = [&](size_t node, const std::string& bytes) { logs[node] += bytes; };
    }

    void tick() {
        const auto at = net.now;
        net.tick();
        for (size_t node = 0; node < net.size(); ++node) {
            auto& radio = net.node(node).radio;
            if (!radio.transmitting() || radio.lastTxStartedAt != at) continue;
            const auto* wire = radio.lastTx.bytes;
            const auto type = MessageType(wire[3]);
            const char* event = nullptr;
            uint32_t window = kLaunchUs;
            switch (type) {
                case MessageType::BEACON: event = "V11_BEACON_TX"; window = kBeaconLaunchUs; break;
                case MessageType::DATA: event = "V11_DATA_TX"; break;
                default: TEST_FAIL_MESSAGE("Unexpected scheduled TX");
            }
            char row[192];
            std::snprintf(row, sizeof(row), "%s,%u,%s,%lu,%u,%lu,%lu,%lu\n", streamName(node).c_str(),
                          ++starts[node], event, static_cast<unsigned long>(get32(wire + 16)),
                          unsigned(wire[20]), static_cast<unsigned long>(radio.lastTxDeadline - window),
                          static_cast<unsigned long>(at),
                          static_cast<unsigned long>(at + airAtSf(radio.lastTx.length, radio.sf)));
            timing += row;
        }
    }

    static SinkResult receive(void* context, const PayloadDelivery& packet) {
        auto& self = *static_cast<Fixture*>(context);
        ++self.deliveries;
        // This fixture application follows FirmwareRuntime's metadata-only sink.
        char line[128];
        std::snprintf(line, sizeof(line), "event=APP_PAYLOAD,source_id=%u,boot_id=%lu,frame_id=%lu,bytes=%u",
                      unsigned(packet.source), static_cast<unsigned long>(packet.clientBoot),
                      static_cast<unsigned long>(packet.frame), unsigned(packet.size));
        self.net.gateway().log.text(line);
        return SinkResult::ACCEPTED;
    }

    void run(uint64_t duration) {
        const uint64_t until = net.now + duration;
        while (net.now < until) {
            for (size_t i = 1; i < net.size(); ++i) {
                auto& port = *net.node(i).port;
                if (port.pending()) continue;
                uint8_t record[sizeof(sample) - 1];
                std::memcpy(record, sample, sizeof(record));
                put32(record, uint32_t(100 + i));  // The record header that PayloadQueue writes.
                put16(record + 4, ++records);
                TEST_ASSERT_TRUE(port.submit(record, sizeof(record)) == SubmitResult::QUEUED);
            }
            tick();
        }
    }

    // One Client that offers a record until the Gateway acknowledged it, as the default firmware does.
    void runUntilAcknowledged(uint64_t duration) {
        const uint64_t until = net.now + duration;
        while (net.now < until) {
            auto& port = *net.client().port;
            if (!port.pending()) {
                if (!keeping || port.result() == PayloadResult::ACCEPTED) {
                    std::memcpy(kept, sample, sizeof(kept));
                    put32(kept, 101);
                    put16(kept + 4, ++records);
                    keeping = true;
                }
                TEST_ASSERT_TRUE(port.submit(kept, sizeof(kept)) == SubmitResult::QUEUED);
            }
            tick();
        }
    }

    void restart(size_t index) {
        net.restart(index);
        host_clock::set(net.now);
        net.node(index).log.event("BOOT", "host_fixture");
    }

    static std::string streamName(size_t index) {
        if (!index) return "gateway";
        return index == 1 ? "client" : "client-" + std::to_string(index);
    }

    void save(const char* scenario) const {
        const char* output = std::getenv("ADAPTIVE_LORA_BENCH_FIXTURE_DIR");
        if (!output) return;
        const std::string directory = std::string(output) + "/" + scenario;
        for (size_t index = 0; index < logs.size(); ++index) {
            std::ofstream file(directory + "/" + streamName(index) + ".log", std::ios::binary);
            file << logs[index];
            file.close();
            TEST_ASSERT_TRUE(file.good());
        }
        std::ofstream file(directory + "/timing.csv", std::ios::binary);
        file << timing;
        file.close();
        TEST_ASSERT_TRUE(file.good());
    }
};

void rotating_group_produces_joinable_serial() {
    Fixture fixture(4, ScheduleMode::ROTATION);
    fixture.run(7 * uint64_t(kAdaptivePeriodUs));
    TEST_ASSERT_GREATER_THAN(8, fixture.deliveries);
    fixture.save("host-rotation");
}

void adaptive_group_produces_joinable_serial() {
    Fixture fixture(4, ScheduleMode::ADAPTIVE);
    fixture.run(7 * uint64_t(kAdaptivePeriodUs));
    TEST_ASSERT_GREATER_THAN(8, fixture.deliveries);
    fixture.save("host-adaptive");
}

void pair_recovers_from_both_resets() {
    Fixture fixture(1, ScheduleMode::ROTATION);
    fixture.run(4 * uint64_t(kAdaptivePeriodUs));
    const auto before = fixture.deliveries;
    fixture.restart(0);
    fixture.restart(1);
    fixture.run(5 * uint64_t(kAdaptivePeriodUs));
    TEST_ASSERT_GREATER_THAN(before, fixture.deliveries);
    fixture.save("host-reset");
}
// The Client sends one record again after a lost Beacon, and one after its own reset.
void repeated_records_are_acknowledged_without_a_second_delivery() {
    Fixture fixture(1, ScheduleMode::ADAPTIVE, true);
    bool lose = false;
    fixture.net.drop = [&](MessageType type, size_t, size_t, uint64_t) {
        return lose && type == MessageType::BEACON;
    };
    fixture.runUntilAcknowledged(4 * uint64_t(kAdaptivePeriodUs));
    lose = true;
    fixture.runUntilAcknowledged(kAdaptivePeriodUs);
    lose = false;
    fixture.runUntilAcknowledged(3 * uint64_t(kAdaptivePeriodUs));
    TEST_ASSERT_EQUAL_UINT32(1, fixture.filter.counters().duplicates);
    fixture.restart(1);
    fixture.runUntilAcknowledged(5 * uint64_t(kAdaptivePeriodUs));
    TEST_ASSERT_EQUAL_UINT32(2, fixture.filter.counters().duplicates);
    TEST_ASSERT_EQUAL_UINT32(fixture.filter.counters().delivered, fixture.deliveries);
    fixture.save("host-repeat");
}
}  // namespace

void setUp() { Serial.reset(); }
void tearDown() {}
int main() {
    UNITY_BEGIN();
    RUN_TEST(rotating_group_produces_joinable_serial);
    RUN_TEST(adaptive_group_produces_joinable_serial);
    RUN_TEST(pair_recovers_from_both_resets);
    RUN_TEST(repeated_records_are_acknowledged_without_a_second_delivery);
    return UNITY_END();
}
