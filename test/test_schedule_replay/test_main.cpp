// SPDX-License-Identifier: GPL-3.0-only
// Replays a Gateway log through the schedule and compares every slot table.
// The default is the example capture. For a board set
// ADAPTIVE_LORA_REPLAY_LOG to gateway.log of an Adaptive Mode run that starts
// with the first Beacon of a session.
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <Arduino.h>
#include <unity.h>
#include "../support/schedule_replay.h"

using namespace adaptive_lora;
using namespace adaptive_lora::test;

namespace {
using Fields = std::map<std::string, std::string>;

Fields parse(const std::string& line) {
    Fields fields;
    for (size_t at = 0; at < line.size();) {
        const auto end = std::min(line.find(',', at), line.size());
        const auto split = line.find('=', at);
        if (split < end) fields[line.substr(at, split - at)] = line.substr(split + 1, end - split - 1);
        at = end + 1;
    }
    return fields;
}
uint32_t number(const Fields& fields, const char* name) {
    const auto found = fields.find(name);
    TEST_ASSERT_TRUE_MESSAGE(found != fields.end(), name);
    return uint32_t(std::strtoul(found->second.c_str(), nullptr, 10));
}

// Returns the number of compared frames.
unsigned replay(std::istream& log, uint16_t gateway) {
    std::unique_ptr<ScheduleReplay> rule;
    uint32_t session = 0;
    uint16_t population = 0;
    uint8_t ceiling = kDefaultPayloadCeiling;
    beacon_frame::Beacon body;
    SlotResult results[beacon_frame::kMaxSlots]{};
    unsigned frames = 0;
    for (std::string line; std::getline(log, line);) {
        const auto fields = parse(line);
        const auto event = fields.find("event");
        if (event == fields.end()) continue;
        if (event->second == "SCHEDULE_CONFIG") {
            TEST_ASSERT_EQUAL_STRING("adaptive", fields.at("scheduler").c_str());
            population = uint16_t(number(fields, "registered_count"));
            if (fields.count("payload_ceiling_bytes")) ceiling = uint8_t(number(fields, "payload_ceiling_bytes"));
        }
        if (event->second != "V8_SLOT") continue;
        if (number(fields, "session") != session) {
            session = number(fields, "session");
            TEST_ASSERT_GREATER_THAN_UINT(0, population);
            rule.reset(new ScheduleReplay(population, ceiling));
        }
        const auto slot = number(fields, "slot"), slots = number(fields, "slots");
        TEST_ASSERT_LESS_OR_EQUAL_UINT(beacon_frame::kMaxSlots, slots);
        if (!slot) body.n = 0;
        TEST_ASSERT_EQUAL_UINT_MESSAGE(body.n, slot, "A slot line is missing");
        const auto position = multiclient::registryPosition(uint16_t(number(fields, "source_id")), gateway);
        body.entries[body.n++] = {uint8_t(position), uint8_t(number(fields, "sf")), ceiling};
        auto& r = results[slot] = {};
        const auto& outcome = fields.at("outcome");
        r.heard = outcome != "not_heard";
        r.valid = outcome == "received";
        r.confirmed = number(fields, "confirmed");
        r.fresh = number(fields, "fresh");
        r.boot = number(fields, "client_boot");
        r.stream = number(fields, "stream");
        r.record = uint16_t(number(fields, "record"));
        r.next = uint8_t(number(fields, "next"));
        r.snr = std::strtof(fields.at("snr").c_str(), nullptr);
        if (slot + 1 != slots) continue;
        rule->check(number(fields, "frame_id"), body);
        TEST_ASSERT_EQUAL_UINT(rule->sweep, number(fields, "sweep"));
        TEST_ASSERT_EQUAL_UINT(rule->spare, number(fields, "spare"));
        std::copy(results, results + slots, rule->results);
        ++frames;
    }
    return frames;
}

std::ifstream open() {
    const char* path = std::getenv("ADAPTIVE_LORA_REPLAY_LOG");
    std::ifstream log(path ? path : "tools/fixtures/bench/host-adaptive/gateway.log");
    TEST_ASSERT_TRUE_MESSAGE(log.good(), "Cannot open the Gateway log");
    return log;
}

void logged_slot_tables_follow_the_schedule() {
    auto log = open();
    const auto frames = replay(log, 1);
    std::printf("REPLAY,frames=%u,differences=0\n", frames);
    TEST_ASSERT_GREATER_THAN_UINT(3, frames);
}
}  // namespace

void setUp() {}
void tearDown() {}
int main() {
    UNITY_BEGIN();
    RUN_TEST(logged_slot_tables_follow_the_schedule);
    return UNITY_END();
}
