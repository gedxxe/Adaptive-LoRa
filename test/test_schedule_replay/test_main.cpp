// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Replays a Gateway log through the schedule and compares every slot table.
// The default is the example capture. For a board set
// ADAPTIVE_LORA_REPLAY_LOG to gateway.log of a run that includes the session
// start and first Beacon. Wire v11 replays from the last session start and
// uses the scheduler named by the Gateway.
#include <cstdlib>
#include <fstream>
#include <initializer_list>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <Arduino.h>
#include <esp_random.h>
#include <unity.h>
#include "../support/link_pair.h"
#include "../support/schedule_replay.h"

using namespace adaptive_lora;
using namespace adaptive_lora::test;

namespace {
using Fields = std::map<std::string, std::string>;
uint32_t number(const Fields& fields, const char* name);

Fields parse(const std::string& line) {
    Fields fields;
    const auto prefix = line.rfind("LOG ", 0) == 0 ? line.find("event=") : 0;
    for (size_t at = prefix; at < line.size();) {
        const auto end = std::min(line.find(',', at), line.size());
        const auto split = line.find('=', at);
        if (split < end) fields[line.substr(at, split - at)] = line.substr(split + 1, end - split - 1);
        at = end + 1;
    }
    return fields;
}

void requireReplayStart(bool hasStart) {
    if (!hasStart) throw std::runtime_error("Capture must include the Gateway session-start event and first Beacon");
}

struct SpanReplayConfig {
    Fields rf, schedule;

    void read(const std::string& event, const Fields& fields, bool pinned = false) {
        const auto load = [&](Fields& target, std::initializer_list<const char*> names) {
            if (pinned) {
                for (const auto* name : names) {
                    const auto old = target.find(name);
                    const auto next = fields.find(name);
                    if (old != target.end() && (next == fields.end() || old->second != next->second))
                        throw std::runtime_error(std::string("Replay configuration changed within the session: ") + name);
                }
            }
            target = fields;
        };
        if (event == "RF_PROFILE") load(rf, {"profile", "revision", "table_version", "duty_ppm", "duty_window_s"});
        if (event == "SCHEDULE_CONFIG")
            load(schedule, {"scheduler", "registered_count", "sf_policy", "payload_ceiling_bytes", "period_us"});
    }
};

struct CaptureInput {
    std::set<unsigned> versions;
    size_t startLine = 0, lastBootLine = 0;
    SpanReplayConfig config;
};

CaptureInput inspectCapture(std::istream& log) {
    CaptureInput capture;
    SpanReplayConfig config;
    size_t lineNumber = 0;
    for (std::string line; std::getline(log, line);) {
        ++lineNumber;
        const auto fields = parse(line);
        const auto event = fields.find("event");
        if (event == fields.end()) continue;
        const auto& name = event->second;
        if (name == "BOOT") {
            config = {};
            capture.lastBootLine = lineNumber;
        }
        config.read(name, fields);
        const auto result = fields.find("result");
        if (name == "V11_SESSION" && result != fields.end() && result->second == "started") {
            // Startup configuration can precede the session marker after a reset.
            capture.config = config;
            capture.startLine = lineNumber;
            capture.versions.clear();
        }
        for (const unsigned wire : {8, 9, 10, 11})
            if (name.rfind("V" + std::to_string(wire) + "_", 0) == 0) capture.versions.insert(wire);
    }
    return capture;
}

unsigned replaySpans(std::istream& log, uint16_t gateway, unsigned wire, unsigned* firstFrames = nullptr,
                     SpanReplayConfig config = {}, bool* partialTail = nullptr) {
    const auto prefix = "V" + std::to_string(wire) + "_";
    std::unique_ptr<SpanScheduleReplay> rule;
    uint32_t begun = 0, session = 0, beacon = 0;
    bool rotation = false;
    uint32_t ceiling = 0;
    unsigned spans = 0, sessionSpans = 0, lines = 0;  // Spans of this session, and slot lines of the last span.
    for (std::string line; std::getline(log, line);) {
        const auto fields = parse(line);
        const auto event = fields.find("event");
        if (event == fields.end()) continue;
        const auto& name = event->second;
        config.read(name, fields, wire == 11 && rule && session == begun);
        if (name == prefix + "SESSION" && fields.at("result") == "started") {
            begun = number(fields, "session");
        } else if (name == prefix + "BEACON_TX" && fields.at("result") == "sent") {
            const auto next = number(fields, "session");
            requireReplayStart(next && next == begun);
            const auto frame = number(fields, "frame_id");
            const auto advertisedCeiling = number(fields, "ceiling");
            const bool sameSession = next == session;
            if (wire == 11) {
                const auto ackBack = number(fields, "ack_back");
                if (!sameSession) requireReplayStart(!ackBack);
                else {
                    TEST_ASSERT_GREATER_THAN_UINT(beacon, frame);
                    const auto distance = frame - beacon;
                    TEST_ASSERT_EQUAL_UINT_MESSAGE(distance <= UINT8_MAX ? distance : 0u, ackBack,
                                                   "Capture is missing a sent Beacon in the selected session");
                }
            }
            if (!rotation && sameSession && session > 1 && sessionSpans == 1 && !lines) rule->listenedOnly();
            else if (rule && rule->tableCompared()) ++spans;
            if (!sameSession) {
                sessionSpans = 0;
                TEST_ASSERT_TRUE_MESSAGE(config.schedule.count("scheduler"), "Capture must include SCHEDULE_CONFIG");
                const auto& scheduler = config.schedule.at("scheduler");
                rotation = wire == 11 && scheduler == "rotation";
                TEST_ASSERT_TRUE_MESSAGE(rotation || scheduler == "adaptive", "Unsupported capture scheduler");
                const auto population = uint16_t(number(config.schedule, "registered_count"));
                const bool adaptiveSf = !config.schedule.count("sf_policy") || config.schedule.at("sf_policy") == "DATA_SNR";
                TEST_ASSERT_TRUE(population && population <= multiclient::kPopulationLimit);
                TEST_ASSERT_TRUE_MESSAGE(config.rf.count("profile"), "Capture must include RF_PROFILE");
                const regulatory::Profile* profile = nullptr;
                for (const auto& candidate : regulatory::kProfiles)
                    if (candidate.name == config.rf.at("profile")) profile = &candidate;
                TEST_ASSERT_NOT_NULL_MESSAGE(profile, "Unsupported capture RF profile");
                if (config.rf.count("revision")) TEST_ASSERT_EQUAL_UINT(profile->revision, number(config.rf, "revision"));
                if (config.rf.count("table_version"))
                    TEST_ASSERT_EQUAL_UINT(regulatory::kTableVersion, number(config.rf, "table_version"));
                if (config.rf.count("duty_ppm"))
                    TEST_ASSERT_EQUAL_UINT(regulatory::dutyPpm(*profile, true), number(config.rf, "duty_ppm"));
                if (config.rf.count("duty_window_s"))
                    TEST_ASSERT_EQUAL_UINT(profile->dutyWindowS, number(config.rf, "duty_window_s"));
                TEST_ASSERT_GREATER_THAN_UINT(0, advertisedCeiling);
                TEST_ASSERT_LESS_OR_EQUAL_UINT(64, advertisedCeiling);
                ceiling = advertisedCeiling;
                if (config.schedule.count("payload_ceiling_bytes"))
                    TEST_ASSERT_EQUAL_UINT(number(config.schedule, "payload_ceiling_bytes"), ceiling);
                rule.reset(new SpanScheduleReplay(population, uint8_t(ceiling), adaptiveSf,
                    regulatory::accessRules(*profile, true), regulatory::accessRules(*profile, false), wire, rotation));
                session = next;
            }
            TEST_ASSERT_EQUAL_UINT_MESSAGE(ceiling, advertisedCeiling, "Beacon payload ceiling changed within the session");
            beacon = frame;
            rule->start(beacon, number(fields, "frames"), number(fields, "entries"), number(fields, "slots"));
            ++sessionSpans;
            lines = 0;
        } else if (name == prefix + "OPEN") {
            requireReplayStart(bool(rule));
            ++lines;
        } else if (name == prefix + "SLOT" || name == prefix + "DATA_RX") {
            requireReplayStart(bool(rule));
            ++lines;
            TEST_ASSERT_EQUAL_UINT(session, number(fields, "session"));
            TEST_ASSERT_EQUAL_UINT(beacon, number(fields, "beacon_frame"));
            SlotResult r;
            r.valid = name == prefix + "DATA_RX";
            const auto& result = fields.at("result");
            bool spare = false, accepts = false, backlog = false;
            if (r.valid) {
                r.confirmed = number(fields, "confirmed");
                r.fresh = number(fields, "fresh");
                r.boot = number(fields, "client_boot");
                r.stream = number(fields, "stream");
                r.record = uint16_t(number(fields, "record"));
                r.next = uint8_t(number(fields, "next"));
                r.snr = std::strtof(fields.at("snr_db").c_str(), nullptr);
                accepts = result == "accepted" || result == "persisted" || result == "record_duplicate" ||
                          result == "application_discarded";
                backlog = number(fields, "backlog");
            } else {
                TEST_ASSERT_TRUE(result == "unanswered" || result == "not_heard");
                r.heard = result == "unanswered";
                spare = number(fields, "spare");
            }
            const auto position = multiclient::registryPosition(uint16_t(number(fields, "source_id")), gateway);
            rule->observe(number(fields, "frame_id"), number(fields, "slot"), position, number(fields, "sf"), spare,
                          r, accepts, backlog);
        }
    }
    if (rule && rule->tableCompared()) ++spans;
    if (partialTail) *partialTail = rule && !rule->tableCompared();
    if (firstFrames && rule) *firstFrames = rule->firstFrames;
    return spans;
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

unsigned replayCapture(std::istream& log) {
    const auto capture = inspectCapture(log);
    const auto& versions = capture.versions;
    TEST_ASSERT_FALSE_MESSAGE(versions.empty(), "Capture contains no supported wire events");
    TEST_ASSERT_EQUAL_UINT_MESSAGE(1, versions.size(), "Capture contains more than one wire version");
    const auto wire = *versions.begin();
    log.clear();
    log.seekg(0);
    // Skip whole lines to avoid seeking to a text-mode offset.
    for (size_t lineNumber = 1; lineNumber < capture.startLine; ++lineNumber) {
        std::string skipped;
        std::getline(log, skipped);
    }
    if (wire >= 10) {
        unsigned spans = 0;
        bool partialTail = false;
        try {
            if (wire == 11) {
                requireReplayStart(capture.startLine && capture.startLine > capture.lastBootLine);
                std::printf("REPLAY_SESSION,start_line=%zu\n", capture.startLine);
            }
            spans = replaySpans(log, 1, wire, nullptr, capture.config, &partialTail);
        } catch (const std::runtime_error& error) {
            TEST_FAIL_MESSAGE(error.what());
        }
        TEST_ASSERT_GREATER_THAN_UINT(3, spans);
        std::printf("REPLAY,spans=%u,differences=0,partial_tail=%u\n", spans, unsigned(partialTail));
        return spans;
    }
    TEST_ASSERT_EQUAL_UINT_MESSAGE(8, wire, "Schedule replay supports wire v8, v10 and v11");
    const auto frames = replay(log, 1);
    std::printf("REPLAY,frames=%u,differences=0\n", frames);
    TEST_ASSERT_GREATER_THAN_UINT(3, frames);
    return frames;
}

void logged_slot_tables_follow_the_schedule() {
    auto log = open();
    replayCapture(log);
}

void answers_build_the_same_span_tables(bool restarted) {
    LinkPair net(3, [](void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }, nullptr,
                 0, nullptr, ScheduleMode::ADAPTIVE);
    net.snrDb = -8;
    std::stringstream recording;
    recording << "event=RF_PROFILE,profile=US_FCC_15_249\n"
                 "event=SCHEDULE_CONFIG,registered_count=3,scheduler=adaptive,sf_policy=DATA_SNR\n";
    net.serialCapture = [&](size_t node, const std::string& bytes) { if (!node) recording << bytes; };
    if (restarted) {
        while (net.now < 4 * uint64_t(span_schedule::kFrameUs)) net.tick();
        net.restart(0);
    }
    const auto end = net.now + 24 * uint64_t(span_schedule::kFrameUs);
    uint16_t records = 0;
    while (net.now < end) {
        for (unsigned p = 0; p < 3; ++p) {
            auto& port = *net.client(p).port;
            if (port.pending()) continue;
            uint8_t sample[8]{};
            put32(sample, p + 1);
            put16(sample + 4, ++records);
            port.setNextSampleAt(net.now + span_schedule::kFrameUs * (p + 1));
            TEST_ASSERT_TRUE(port.submit(sample, sizeof(sample)) == SubmitResult::QUEUED);
        }
        net.tick();
    }
    TEST_ASSERT_GREATER_THAN_UINT(5, net.clientDataTx);
    TEST_ASSERT_GREATER_THAN_UINT(3, replaySpans(recording, 1, 11));
}

void recorded_v11_answers_build_the_same_span_tables() { answers_build_the_same_span_tables(false); }

void rotation_polls_build_the_same_tables(regulatory::ProfileId profile, uint16_t registered, unsigned frames) {
    auto site = attenuatedSite();
    site.profile = profile;
    const auto* rf = regulatory::find(profile);
    site.revision = rf->revision;
    LinkPair net(1, [](void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }, nullptr,
                 registered, nullptr, ScheduleMode::ROTATION, site);
    net.snrDb = -12;
    std::stringstream recording;
    recording << "event=RF_PROFILE,profile=" << rf->name << '\n'
              << "event=SCHEDULE_CONFIG,registered_count=" << registered << ",scheduler=rotation,sf_policy=DATA_SNR\n";
    net.serialCapture = [&](size_t node, const std::string& bytes) { if (!node) recording << bytes; };
    auto& port = *net.client().port;
    uint16_t record = 0;
    while (net.now < frames * uint64_t(span_schedule::kFrameUs)) {
        if (!port.pending()) {
            uint8_t sample[8]{};
            put32(sample, 1);
            put16(sample + 4, ++record);
            TEST_ASSERT_TRUE(port.submit(sample, sizeof(sample)) == SubmitResult::QUEUED);
        }
        net.tick();
    }
    TEST_ASSERT_GREATER_THAN_UINT(3, net.clientDataTx);
    const auto spans = replaySpans(recording, 1, 11);
    TEST_ASSERT_GREATER_THAN_UINT(3, spans);
    std::printf("REPLAY_ROTATION,spans=%u,differences=0\n", spans);
}

void recorded_rotation_polls_build_the_same_span_tables() {
    rotation_polls_build_the_same_tables(regulatory::ProfileId::US_FCC_15_249, 24, 72);
}

void recorded_duty_limited_rotation_polls_build_the_same_span_tables() {
    rotation_polls_build_the_same_tables(regulatory::ProfileId::ID_920_923, 96, 250);
}

// From its second session on, an Adaptive Gateway listens for the old frame grid in the first span and writes no slot line.
void the_span_that_only_listens_does_not_stop_the_replay() { answers_build_the_same_span_tables(true); }

// One Client hears no Beacon any more and sends in the rescue slot. The Gateway goes on counting its misses in the table, and so must the replay.
void recorded_rescue_data_is_no_answer_to_a_slot() {
    LinkPair net(3, [](void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }, nullptr,
                 0, nullptr, ScheduleMode::ADAPTIVE);
    net.snrDb = -8;
    std::stringstream recording;
    recording << "event=RF_PROFILE,profile=US_FCC_15_249\n"
                 "event=SCHEDULE_CONFIG,registered_count=3,scheduler=adaptive,sf_policy=DATA_SNR\n";
    unsigned rescued = 0;
    net.serialCapture = [&](size_t node, const std::string& bytes) {
        if (node) return;
        recording << bytes;
        std::stringstream lines(bytes);
        for (std::string line; std::getline(lines, line);) {
            const auto fields = parse(line);
            const auto event = fields.find("event");
            rescued += event != fields.end() && event->second == "V11_DATA_RX" && number(fields, "slot") == beacon_frame::v10::kRescueSlot &&
                number(fields, "sf") == beacon_frame::v10::kRescueSf;
        }
    };
    net.drop = [&](MessageType type, size_t, size_t to, uint64_t now) {
        return type == MessageType::BEACON && to == 3 && now > 20 * uint64_t(span_schedule::kFrameUs);
    };
    PayloadQueue queue;  // Without a queue the Client has one sample in flight until the next Beacon, and none for the rescue slot.
    QueueSettings newest;
    newest.policy = QueuePolicy::LATEST_VALUE;
    TEST_ASSERT_TRUE(queue.begin(newest, 32, 4));
    net.client(2).queue = &queue;
    uint64_t next[3]{};
    while (rescued < 3 && net.now < 600 * uint64_t(span_schedule::kFrameUs)) {
        for (unsigned p = 0; p < 3; ++p) {
            if (net.now < next[p]) continue;
            const uint8_t sample[4]{1};
            next[p] += 60000000;
            if (p == 2) queue.submit(sample, sizeof(sample));
            else net.client(p).port->submit(sample, sizeof(sample));
            net.client(p).port->setNextSampleAt(next[p]);
        }
        net.tick();
    }
    for (const auto end = net.now + 24 * uint64_t(span_schedule::kFrameUs); net.now < end;) net.tick();
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(3, rescued);
    TEST_ASSERT_GREATER_THAN_UINT(30, replaySpans(recording, 1, 11));
}

// At a limit of 1 % many Clients with a short period share a list of first frames. The log counts only the entries beside it.
// Such a list depends on the random open slots. With 24 Clients each of ten random starts gave at least two.
void recorded_lists_of_first_frames_build_the_same_span_tables() {
    constexpr unsigned kClients = 24;
    constexpr uint64_t kPeriodUs = 45000000;
    hostRandom() = HostRandom{};  // The same run in any order of the tests.
    auto site = attenuatedSite();
    site.profile = regulatory::ProfileId::ID_920_923;
    site.revision = regulatory::find(site.profile)->revision;
    LinkPair net(kClients, [](void*, const PayloadDelivery&) { return SinkResult::ACCEPTED; }, nullptr,
                 0, nullptr, ScheduleMode::ADAPTIVE, site);
    net.snrDb = 12;
    std::stringstream recording;
    recording << "event=RF_PROFILE,profile=ID_920_923\n"
                 "event=SCHEDULE_CONFIG,registered_count=24,scheduler=adaptive,sf_policy=DATA_SNR\n";
    net.serialCapture = [&](size_t node, const std::string& bytes) { if (!node) recording << bytes; };
    PayloadQueue queues[kClients];
    QueueSettings newest;
    newest.policy = QueuePolicy::LATEST_VALUE;
    uint64_t next[kClients];
    for (unsigned p = 0; p < kClients; ++p) {
        TEST_ASSERT_TRUE(queues[p].begin(newest, 32, p + 1));
        net.client(p).queue = &queues[p];
        next[p] = p * kPeriodUs / kClients;
    }
    while (net.now < 240 * uint64_t(span_schedule::kFrameUs)) {
        for (unsigned p = 0; p < kClients; ++p) {
            if (net.now < next[p]) continue;
            const uint8_t sample[4]{1};
            queues[p].submit(sample, sizeof(sample), net.now);
            next[p] += kPeriodUs;
            net.client(p).port->setNextSampleAt(next[p]);
        }
        net.tick();
    }
    unsigned lists = 0;
    TEST_ASSERT_GREATER_THAN_UINT(5, replaySpans(recording, 1, 11, &lists));
    TEST_ASSERT_GREATER_THAN_UINT(0, lists);
}

void wire_detection_reads_the_entire_log() {
    std::stringstream mixed("event=V11_BEACON_TX,result=sent\n"
                            "LOG INFO event=V10_SLOT,result=unanswered\n");
    const auto versions = inspectCapture(mixed).versions;
    TEST_ASSERT_EQUAL_UINT(2, versions.size());
    TEST_ASSERT_EQUAL_UINT(10, *versions.begin());
    TEST_ASSERT_EQUAL_UINT(11, *versions.rbegin());
}

void replay_requires_a_gateway_session_start() {
    for (const char* first : {
             "event=V11_OPEN,session=1,beacon_frame=1\n",
             "event=V11_DATA_RX,session=1,beacon_frame=1\n",
             "event=V11_BEACON_TX,result=sent,session=1\n",
         }) {
        std::stringstream log(first);
        try {
            replaySpans(log, 1, 11);
            TEST_FAIL_MESSAGE("A capture starting mid-session must be refused");
        } catch (const std::runtime_error& error) {
            TEST_ASSERT_EQUAL_STRING("Capture must include the Gateway session-start event and first Beacon", error.what());
        }
    }
}

void capture_replays_the_latest_gateway_session_after_a_reset() {
    std::stringstream log;
    log << "event=V11_DATA_RX,session=1,beacon_frame=20\n"
           "event=V11_SESSION,result=started,session=2\n"
           "event=V11_BEACON_TX,result=sent,session=2\n"
           "event=BOOT\n"
           "event=RF_PROFILE,profile=US_FCC_15_249\n"
           "event=SCHEDULE_CONFIG,registered_count=1,scheduler=rotation,sf_policy=FIXED_SF\n"
           "LOG INFO event=V11_SESSION,result=started,session=3\n";
    for (unsigned frame : {1, 3, 5, 7}) {
        log << "event=V11_BEACON_TX,result=sent,session=3,frame_id=" << frame
            << ",frames=2,entries=1,slots=1,ceiling=32,ack_back=" << (frame == 1 ? 0 : 2) << '\n';
        log << "event=V11_SLOT,result=not_heard,session=3,beacon_frame=" << frame
            << ",frame_id=" << frame << ",slot=0,source_id=2,sf=7,spare=0\n";
    }
    TEST_ASSERT_EQUAL_UINT(4, replayCapture(log));
}

constexpr char kOneClientRotation[] =
    "event=BOOT\n"
    "event=RF_PROFILE,profile=US_FCC_15_249\n"
    "event=SCHEDULE_CONFIG,registered_count=1,scheduler=rotation,sf_policy=FIXED_SF\n"
    "event=V11_SESSION,result=started,session=3\n";

std::string rotationSpan(unsigned frame, bool slot = true) {
    std::ostringstream log;
    log << "event=V11_BEACON_TX,result=sent,session=3,frame_id=" << frame
        << ",frames=2,entries=1,slots=1,ceiling=32,ack_back=" << (frame == 1 ? 0 : 2) << '\n';
    if (slot) log << "event=V11_SLOT,result=not_heard,session=3,beacon_frame=" << frame
                  << ",frame_id=" << frame << ",slot=0,source_id=2,sf=7,spare=0\n";
    return log.str();
}

void replay_counts_only_tables_with_every_slot() {
    std::stringstream log(kOneClientRotation + rotationSpan(1) + rotationSpan(3) + rotationSpan(5) +
                          rotationSpan(7, false));
    bool partialTail = false;
    TEST_ASSERT_EQUAL_UINT(3, replaySpans(log, 1, 11, nullptr, {}, &partialTail));
    TEST_ASSERT_TRUE(partialTail);
}

void replay_refuses_a_lost_first_beacon_and_changed_settings() {
    const std::string start = kOneClientRotation;
    for (const auto& input : {
             start + rotationSpan(3) + rotationSpan(5),
             start + rotationSpan(1) + "event=RF_PROFILE,profile=ID_920_923\n" + rotationSpan(3),
         }) {
        std::stringstream log(input);
        bool refused = false;
        try {
            replaySpans(log, 1, 11);
        } catch (const std::runtime_error&) {
            refused = true;
        }
        TEST_ASSERT_TRUE(refused);
    }
}

void a_boot_after_the_last_session_start_is_seen() {
    std::stringstream log(kOneClientRotation + rotationSpan(1) + "event=BOOT\n");
    const auto capture = inspectCapture(log);
    TEST_ASSERT_GREATER_THAN_UINT(capture.startLine, capture.lastBootLine);
}
}  // namespace

void setUp() {}
void tearDown() {}
int main() {
    UNITY_BEGIN();
    RUN_TEST(logged_slot_tables_follow_the_schedule);
    RUN_TEST(recorded_v11_answers_build_the_same_span_tables);
    RUN_TEST(recorded_rotation_polls_build_the_same_span_tables);
    RUN_TEST(recorded_duty_limited_rotation_polls_build_the_same_span_tables);
    RUN_TEST(the_span_that_only_listens_does_not_stop_the_replay);
    RUN_TEST(recorded_rescue_data_is_no_answer_to_a_slot);
    RUN_TEST(recorded_lists_of_first_frames_build_the_same_span_tables);
    RUN_TEST(wire_detection_reads_the_entire_log);
    RUN_TEST(replay_requires_a_gateway_session_start);
    RUN_TEST(capture_replays_the_latest_gateway_session_after_a_reset);
    RUN_TEST(replay_counts_only_tables_with_every_slot);
    RUN_TEST(replay_refuses_a_lost_first_beacon_and_changed_settings);
    RUN_TEST(a_boot_after_the_last_session_start_is_seen);
    return UNITY_END();
}
