// SPDX-License-Identifier: GPL-3.0-only
// HOST fixture only. The real link, security and SerialLogger run over LinkPair.
#include <cstdlib>
#include <fstream>
#include <Arduino.h>
#include <unity.h>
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
    std::string timing = "stream,tx_index,event,frame_id,sequence,slot_us,edge_us,end_us\n";

    explicit Fixture(uint16_t clients, ScheduleMode rule)
        : net(clients, receive, this, 0, nullptr, rule), logs(net.size()), starts(net.size()) {
        net.snrDb = 5;
        const std::string profile = "event=RF_PROFILE,profile=US_FCC_15_249,revision=1,duty_ppm=1000000,duty_window_s=0\n";
        for (auto& log : logs) log = profile;
        logs[0] += "event=SCHEDULE_CONFIG,period_us=15000000,registered_count=" + std::to_string(clients) +
                   ",payload_ceiling_bytes=" + std::to_string(kDefaultPayloadCeiling) + ",scheduler=" + scheduleModeName(rule) + "\n";
        net.serialCapture = [&](size_t node, const std::string& bytes) {
            logs[node] += bytes;
            auto& radio = net.node(node).radio;
            if (!radio.transmitting() || radio.lastTxStartedAt != net.now) return;
            const auto* wire = radio.lastTx.bytes;
            const auto type = MessageType(wire[3]);
            const char* event = nullptr;
            uint32_t window = kLaunchUs;
            switch (type) {
                case MessageType::BEACON: event = "V8_BEACON_TX"; window = kBeaconLaunchUs; break;
                case MessageType::DATA: event = "V8_DATA_TX"; break;
                default: TEST_FAIL_MESSAGE("Unexpected scheduled TX");
            }
            char row[192];
            std::snprintf(row, sizeof(row), "%s,%u,%s,%lu,%u,%lu,%lu,%lu\n", streamName(node).c_str(),
                          ++starts[node], event, static_cast<unsigned long>(get32(wire + 16)),
                          unsigned(wire[20]), static_cast<unsigned long>(radio.lastTxDeadline - window),
                          static_cast<unsigned long>(net.now),
                          static_cast<unsigned long>(net.now + airAtSf(radio.lastTx.length, radio.sf)));
            timing += row;
        };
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
            net.tick();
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
}  // namespace

void setUp() { Serial.reset(); }
void tearDown() {}
int main() {
    UNITY_BEGIN();
    RUN_TEST(rotating_group_produces_joinable_serial);
    RUN_TEST(adaptive_group_produces_joinable_serial);
    RUN_TEST(pair_recovers_from_both_resets);
    return UNITY_END();
}
