// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "app/adr_policy.h"
#include "app/payload_queue.h"
#include "common/protocol/multiclient_protocol.h"
#include "common/protocol/span_schedule.h"
#include "common/radio/radio_transport.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace experiment {
using namespace adaptive_lora;
using namespace adaptive_lora::multiclient;

constexpr uint16_t kGateway = 1;
constexpr double kUsPerSecond = 1000000;
constexpr double kSecondsPerHour = 3600;
constexpr double kFrameSeconds = kAdaptivePeriodUs / kUsPerSecond;
constexpr double kNever = std::numeric_limits<double>::infinity();

double seconds(uint64_t us) { return us / kUsPerSecond; }
uint64_t micros(double s) { return uint64_t(std::llround(s * kUsPerSecond)); }

struct SfPolicy {
    const char* name = nullptr;
    const char* implementation = nullptr;
    uint8_t fixedSf = 0;  // 0: derive the initial SF from the link or run ADR.
    bool adaptive = false;
    AdrRule rule = AdrRule::LEGACY;
    bool outerLoop = false;  // Wire v8 only: SNR of DATA with an outer loop on confirmed losses.
};
constexpr SfPolicy kSfPolicies[] = {
    {"FIXED_SF7", "adapted", 7, false}, {"FIXED_SF8", "adapted", 8, false},
    {"FIXED_SF9", "adapted", 9, false}, {"FIXED_SF10", "adapted", 10, false},
    {"FIXED_LINK", "adapted", 0, false}, {"LEGACY", "production", 0, true},
    {"MARGIN_EWMA", "production", 0, true, AdrRule::MARGIN_EWMA},
    {"MARGIN_KALMAN", "production", 0, true, AdrRule::MARGIN_KALMAN},
    {"OUTER_LOOP", "production", 0, true, AdrRule::LEGACY, true},
};

enum class Access {
    ROTATION, FRESHNESS, FR_COST, FR_NO_LEARN, FR_UNIFORM, FR_NO_REVISIT, FR_NO_GUARD,
    FR_GW_DUTY_RATIO, FR_GW_DUTY_LINEAR,
    ROTATION_IDLE_EXEMPT, FRESHNESS_IDLE_EXEMPT,
    MAX_AGE, EDF_DEADLINE, MAX_NORM_AGE, ALOHA, DUTY_WINDOW, DUTY_CALENDAR, DUTY_ADR_CALENDAR,
    LRP_SKIP, MW_PERIOD, QUEUE_GREEDY, FRESHNESS_SILENT_LIMIT, WF_SILENT_LOSS,
    ADAPTIVE, FIXED_TDMA
};
struct AccessPolicy { const char* name; const char* implementation; Access id; };
constexpr AccessPolicy kAccessPolicies[] = {
    {"ROTATION", "production", Access::ROTATION}, {"FRESHNESS", "production", Access::FRESHNESS},
    {"ROTATION_IDLE_EXEMPT", "adapted", Access::ROTATION_IDLE_EXEMPT},
    {"FRESHNESS_IDLE_EXEMPT", "adapted", Access::FRESHNESS_IDLE_EXEMPT},
    {"FR_GW_DUTY_RATIO", "production", Access::FR_GW_DUTY_RATIO},
    {"FR_GW_DUTY_LINEAR", "production", Access::FR_GW_DUTY_LINEAR},
    {"FR_COST", "production", Access::FR_COST}, {"FR_NO_LEARN", "production", Access::FR_NO_LEARN},
    {"FR_UNIFORM", "production", Access::FR_UNIFORM}, {"FR_NO_REVISIT", "production", Access::FR_NO_REVISIT},
    {"FR_NO_GUARD", "production", Access::FR_NO_GUARD}, {"MAX_AGE", "adapted", Access::MAX_AGE},
    {"EDF_DEADLINE", "adapted", Access::EDF_DEADLINE}, {"MAX_NORM_AGE", "adapted", Access::MAX_NORM_AGE},
    {"ALOHA", "adapted", Access::ALOHA},
    {"DUTY_WINDOW", "inspired", Access::DUTY_WINDOW},
    {"DUTY_CALENDAR", "inspired", Access::DUTY_CALENDAR},
    {"DUTY_ADR_CALENDAR", "inspired", Access::DUTY_ADR_CALENDAR},
    // Iteration 088 reference arms and one candidate, for the model only.
    {"LRP_SKIP", "inspired", Access::LRP_SKIP}, {"MW_PERIOD", "adapted", Access::MW_PERIOD},
    {"QUEUE_GREEDY", "inspired", Access::QUEUE_GREEDY},
    {"FRESHNESS_SILENT_LIMIT", "inspired", Access::FRESHNESS_SILENT_LIMIT},
    {"WF_SILENT_LOSS", "adapted", Access::WF_SILENT_LOSS},
    {"FIXED_TDMA", "inspired", Access::FIXED_TDMA},
    {"ADAPTIVE", "production", Access::ADAPTIVE},
};

template <typename Policy, size_t N>
const Policy& findPolicy(const Policy (&policies)[N], const std::string& name, const char* option) {
    for (const auto& policy : policies)
        if (name == policy.name) return policy;
    throw std::invalid_argument(std::string(option) + ": unknown policy");
}

enum class Traffic { PERIODIC, POISSON, BURSTY };
enum class PeriodMix { FIXED, TWO_CLASS, LOG_UNIFORM };
enum class Rf { HOMOGENEOUS, SF_MIX };
enum class Blockage { NONE, TEMPORARY, PROLONGED };
// Red team of iteration 089: other ways in which machines lose power.
enum class PowerPattern { RANDOM, FIXED, SHIFT, FLAP, COINCIDE };

struct Scenario {
    std::string id;
    // Every field starts at zero; parseScenario() assigns each from its key.
    uint16_t clients{};
    uint8_t ceiling{}, payloadMin{}, payloadMax{}, alohaSf{}, fixedLinkStep{}, alohaSends = 1, fixedRepeats{};
    double hours{}, warmup{}, deadlineFactor{}, deadlineF1{}, deadlineF2{}, deadlineShare{};
    bool deadlineMix{}, trace{}, requestBoostMetrics{}, dutyMetrics{}, liveMetrics{}, silenceMetrics{};
    bool v8{};
    bool v8Hint = true, v8Pace = true, v8FixedGated = false;
    bool wireV9 = false, v9Open = true;
    span_schedule::Rules v9Rules{};
    float v9Certain = 1;
    bool v9Interval = false;
    bool v9Irregular = false;  // The Gateway marks Clients that announce no next sample.
    float v8ThresholdError = 0;
    float linkWidth = 0, linkStep = 0.5f, linkFloor = 0.2f, linkNeed = 2;  // Weighed steps of the SF rule, off at width 0.
    bool v8OuterLoop = true;
    uint16_t absentClients{};
    double absentFromS{}, absentUntilS = kNever;  // Until kNever: the Client does not return.
    uint32_t txReserveUs{};
    bool pacedDuty = false;
    uint16_t machineGroups{};  // Groups of Clients that lose power with their machine.
    double machineShare{}, machineUpS{}, machineDownS{}, bootSpreadS{};
    PowerPattern powerPattern{};
    double shiftOnS{}, shiftOffS{}, machineSpreadS{};  // Second of the day; spread between machines.
    unsigned startDay{};                                // 0: the run starts on a Monday at 00:00.
    double flapsPerDay{}, flapMinS{}, flapMaxS{};
    uint16_t ghosts{};                                  // Registered Clients that never had power.
    bool powerDetail{};
    bool countRefused{};                                // The record number counts samples that a full queue refused.
    unsigned queueDepth{};                              // 0: only the newest sample waits.
    bool newestFirst{};                                 // Arms without ACK send the newest record first.
    bool alohaSlotted{};
    uint8_t fixedPhase{};                               // 2: each slot also has the airtime that it needs.
    bool keepSample{};                                  // The waiting sample survives a loss of power.
    double bootDelayMinS{}, bootDelayMaxS{};            // From power-on until a Beacon can be used.
    double jumpsPerDay{};
    uint64_t jumpSize{};                                // Numbers skipped within one boot.
    std::vector<double> rateChangesS;                   // Empty with rateChangeAtReturn.
    bool rateChangeAtReturn{};
    double rateFactor = 1, rateShare{};                 // The report period is multiplied by rateFactor.
    regulatory::AccessRules gatewayRules{}, clientRules{};
    Traffic traffic{};
    PeriodMix periodMix{};
    double periodA{}, periodB{}, fastShare{};
    double burstRateFactor{}, burstOnS{}, burstOffS{};
    Rf rf{};
    double margin{}, sfWeights[4]{};
    double walkSigma{}, gilbertEnter{}, gilbertExit{}, gilbertDepth{};
    Blockage blockage{};
    double blockStartS{}, blockRate{}, blockMeanS{}, blockShare{}, blockDepth{};
    double controlLoss{}, clockDrift{}, jitter{}, restartsPerDay{}, captureDb{}, alohaDelayMaxS = kNever, alohaGapS = 60, fixedWeight{};
    // Sensitivity of the channel and of the sampling times.
    double fadingDb = 1, decodeWidthDb = 0.75, thresholdShiftDb{}, dataLoss{}, jamShare{}, jamBurstS = 0.5, jamCaptureDb{}, jamFloorDb = -20, jamExponent = 3.5;
    bool v9DeadSpanUndo = false;
    bool v9DeadSpanResend = false;
    bool v9MissOncePerBeacon = false;
    bool v9BeaconListen = false;
    uint8_t jamWhere{};
    // Optional SF10 slot in the reserved room for Clients that missed a Beacon.
    int rescue = 0, rescueSf = 10, rescueWindow = 1, rescueAfter = 0, rescueRepeat = 0, rescueSync = 0, rescueBit = 0;
    bool rescueKeep = false, rescueHear = false, rescueNew = false, rescueAll = false;
    double rescueS = 2400, rescueSnr = -99, rescueStale = 480, rescueSyncAge = 900, rescueOnS = 7200;
    bool lengthLoss{}, evenPhases{};
    // The dense calendar and its clock guard, and ALOHA with carrier sense.
    bool fixedDense{}, fixedManySlots = true;
    double fixedSyncS{}, fixedSlotWeight{}, fixedHoldS = 3600, alohaSense{};
    uint32_t fixedGuardUs{}, fixedTailUs{}, fixedPlanPpm{};
    std::vector<double> gatewayRestarts;
    double energyTxMa{}, energyRxMa{}, energyV{};
    bool energy{};
};

std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> fields;
    size_t from = 0;
    for (;;) {
        const auto end = text.find(separator, from);
        fields.push_back(trim(text.substr(from, end == std::string::npos ? end : end - from)));
        if (end == std::string::npos) return fields;
        from = end + 1;
    }
}

[[noreturn]] void invalid(const std::string& key, const char* description = "invalid value") {
    throw std::invalid_argument((key.empty() ? "key" : key) + ": " + description);
}

uint64_t integer(const std::string& value, const char* key, uint64_t lo, uint64_t hi) {
    if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos) invalid(key);
    errno = 0;
    const auto n = std::strtoull(value.c_str(), nullptr, 10);
    if (errno == ERANGE || n < lo || n > hi) invalid(key);
    return n;
}

constexpr double kMaxReal = std::numeric_limits<double>::max();
constexpr double kMaxDb = std::numeric_limits<float>::max();
constexpr double kMinSeconds = 1 / kUsPerSecond;

double real(const std::string& value, const char* key, double lo = 0, double hi = kMaxReal) {
    if (value.empty() || value.find_first_not_of("0123456789.eE+-") != std::string::npos) invalid(key);
    errno = 0;
    char* end = nullptr;
    const double n = std::strtod(value.c_str(), &end);
    if (end != value.c_str() + value.size() || errno == ERANGE || !std::isfinite(n) || n < lo || n > hi) invalid(key);
    return n;
}

class ScenarioFile {
public:
    explicit ScenarioFile(const std::string& path) {
        std::ifstream file(path, std::ios::binary);
        if (!file) invalid("--scenario", "cannot read file");
        std::ostringstream contents;
        contents << file.rdbuf();
        if (file.bad()) invalid("--scenario", "cannot read file");
        const auto raw = contents.str();
        uint64_t hash = 14695981039346656037ull;
        for (const unsigned char byte : raw) hash = (hash ^ byte) * 1099511628211ull;
        std::ostringstream hex;
        hex << std::hex << std::setfill('0') << std::setw(16) << hash;
        id = hex.str();

        std::istringstream lines(raw);
        std::string line;
        while (std::getline(lines, line)) {
            line = trim(line.substr(0, line.find('#')));
            if (line.empty()) continue;
            const auto pos = line.find('=');
            const auto key = trim(line.substr(0, pos));
            if (pos == std::string::npos || key.empty()) invalid(key, "expected key=value");
            if (!values_.emplace(key, trim(line.substr(pos + 1))).second) invalid(key, "duplicate key");
        }
    }

    bool has(const char* key) const { return values_.count(key) != 0; }

    // Names of the first version of these keys, until no program of the present iteration uses them.
    void rename(const char* old, const char* key) {
        const auto it = values_.find(old);
        if (it == values_.end()) return;
        if (!values_.emplace(key, it->second).second) invalid(key, "duplicate key");
        values_.erase(it);
    }

    std::string take(const char* key, const char* fallback = nullptr) {
        const auto it = values_.find(key);
        if (it == values_.end()) {
            if (!fallback) invalid(key, "value required");
            return fallback;
        }
        const auto value = it->second;
        values_.erase(it);
        return value;
    }

    void finish() const {
        if (!values_.empty()) invalid(values_.begin()->first, "unknown key");
    }

    std::string id;

private:
    std::map<std::string, std::string> values_;
};

void parseTraffic(ScenarioFile& file, Scenario& s) {
    const auto traffic = file.take("traffic", "periodic");
    if (traffic == "periodic") s.traffic = Traffic::PERIODIC;
    else if (traffic == "poisson") s.traffic = Traffic::POISSON;
    else if (traffic == "bursty") s.traffic = Traffic::BURSTY;
    else invalid("traffic");

    const bool bursty = s.traffic == Traffic::BURSTY;
    if (bursty || file.has("burst_rate_factor")) s.burstRateFactor = real(file.take("burst_rate_factor"), "burst_rate_factor", 1);
    if (bursty || file.has("burst_on_s")) s.burstOnS = real(file.take("burst_on_s"), "burst_on_s", kMinSeconds);
    if (bursty || file.has("burst_off_s")) s.burstOffS = real(file.take("burst_off_s"), "burst_off_s", kMinSeconds);

    const auto periods = split(file.take("period_mix", "fixed:300"), ':');
    if (periods.size() == 2 && periods[0] == "fixed") {
        s.periodMix = PeriodMix::FIXED;
        s.periodA = s.periodB = real(periods[1], "period_mix", kMinSeconds);
    } else if ((periods.size() == 4 && periods[0] == "two_class") ||
               (periods.size() == 3 && periods[0] == "log_uniform")) {
        s.periodMix = periods.size() == 4 ? PeriodMix::TWO_CLASS : PeriodMix::LOG_UNIFORM;
        s.periodA = real(periods[1], "period_mix", kMinSeconds);
        s.periodB = real(periods[2], "period_mix", s.periodA);
        if (s.periodMix == PeriodMix::TWO_CLASS) s.fastShare = real(periods[3], "period_mix", 0, 1);
    } else invalid("period_mix");

    const double positive = std::numeric_limits<double>::min();
    s.deadlineFactor = real(file.take("deadline_factor", "2.0"), "deadline_factor", positive);
    if (!std::isfinite(s.periodB * s.deadlineFactor)) invalid("deadline_factor");
    const auto mix = file.take("deadline_mix", "");
    if (!mix.empty()) {
        const auto classes = split(mix, ':');
        if (classes.size() != 4 || classes[0] != "classes") invalid("deadline_mix");
        s.deadlineMix = true;
        s.deadlineF1 = real(classes[1], "deadline_mix", positive);
        s.deadlineF2 = real(classes[2], "deadline_mix", positive);
        s.deadlineShare = real(classes[3], "deadline_mix", 0, 1);
        if (!std::isfinite(s.periodB * std::max(s.deadlineF1, s.deadlineF2))) invalid("deadline_mix");
    }

    const auto lengths = split(file.take("payload", "fixed:32"), ':');
    if ((lengths.size() != 2 || lengths[0] != "fixed") &&
        (lengths.size() != 3 || lengths[0] != "uniform")) invalid("payload");
    s.payloadMin = uint8_t(integer(lengths[1], "payload", 1, s.ceiling));
    s.payloadMax = lengths.size() == 3 ? uint8_t(integer(lengths[2], "payload", s.payloadMin, s.ceiling)) : s.payloadMin;
}

void parseChannel(ScenarioFile& file, Scenario& s) {
    const auto rf = split(file.take("rf", "sf_mix:0.4:0.3:0.2:0.1"), ':');
    if (rf.size() == 2 && rf[0] == "homogeneous") {
        s.rf = Rf::HOMOGENEOUS;
        s.margin = real(rf[1], "rf", -kMaxDb, kMaxDb);
    } else if (rf.size() == 5 && rf[0] == "sf_mix") {
        s.rf = Rf::SF_MIX;
        double sum = 0;
        for (unsigned i = 0; i < 4; ++i) sum += s.sfWeights[i] = real(rf[i + 1], "rf", 0, 1);
        if (std::abs(sum - 1) > 1e-9) invalid("rf", "SF shares must sum to one");
        for (auto& weight : s.sfWeights) weight /= sum;
    } else invalid("rf");

    const auto dynamics = split(file.take("link_dynamics", "static"), ':');
    if (dynamics.size() == 2 && dynamics[0] == "random_walk") s.walkSigma = real(dynamics[1], "link_dynamics", 0, kMaxDb);
    else if (dynamics.size() != 1 || dynamics[0] != "static") invalid("link_dynamics");

    const auto loss = split(file.take("loss", "independent"), ':');
    if (loss.size() == 4 && loss[0] == "gilbert") {
        s.gilbertEnter = real(loss[1], "loss", 0, 1);
        s.gilbertExit = real(loss[2], "loss", 0, 1);
        s.gilbertDepth = real(loss[3], "loss", 0, kMaxDb);
    } else if (loss.size() != 1 || loss[0] != "independent") invalid("loss");

    const auto b = split(file.take("blockage", "none"), ':');
    if (b.size() == 4 && b[0] == "temporary") {
        s.blockage = Blockage::TEMPORARY;
        s.blockRate = real(b[1], "blockage");
        s.blockMeanS = real(b[2], "blockage", kMinSeconds);
        s.blockDepth = real(b[3], "blockage", 0, kMaxDb);
    } else if (b.size() == 5 && b[0] == "prolonged") {
        s.blockage = Blockage::PROLONGED;
        s.blockStartS = real(b[1], "blockage", 0, kMaxReal / kSecondsPerHour) * kSecondsPerHour;
        s.blockMeanS = real(b[2], "blockage", kMinSeconds / kSecondsPerHour, kMaxReal / kSecondsPerHour) * kSecondsPerHour;
        s.blockShare = real(b[3], "blockage", 0, 1);
        s.blockDepth = real(b[4], "blockage", 0, kMaxDb);
    } else if (b.size() != 1 || b[0] != "none") invalid("blockage");
}

// power_pattern, groups and share as in machine_power:
//   fixed:G:SHARE:ON_H:OFF_H:BOOT_S                 exact times, random phase for each machine
//   shift:G:SHARE:ON_CLOCK_H:OFF_CLOCK_H:BOOT_S:MACHINE_S:START_DAY   weekend off
//   flap:G:SHARE:PER_DAY:MIN_S:MAX_S                short losses at random times
//   coincide:G:SHARE:ON_H:OFF_H:BOOT_S:MACHINE_S    all off together, each back at its own time
// ghost_clients: N Clients without power from start to end.
// queue_depth=N: the durable FIFO of the firmware, oldest first, a full queue rejects the new sample.
// Record numbers restart at each boot. Firmware uses count_refused=1: count all samples,
// including samples that a full queue refused. With 0, only accepted samples count.
// keep_sample=1, boot_delay=MIN_S:MAX_S, sequence_jump=PER_DAY:SIZE (one draw for each sample).
// rate_change: return:FACTOR:SHARE or at:H1,H2:FACTOR:SHARE, each change toggles the factor.
void parsePower(ScenarioFile& file, Scenario& s) {
    const auto f = split(file.take("power_pattern", "none"), ':');
    if (f[0] != "none") {
        if (s.machineGroups || s.absentClients || s.restartsPerDay > 0)
            invalid("power_pattern", "needs machine_power, absent_clients and client_restarts none");
        if (f.size() < 6) invalid("power_pattern");
        s.machineGroups = uint16_t(integer(f[1], "power_pattern", 1, s.clients));
        s.machineShare = real(f[2], "power_pattern", 0, 1);
        const double a = real(f[3], "power_pattern", 0.01, 720), b = real(f[4], "power_pattern", 0.01, 720);
        const double c = real(f[5], "power_pattern", 0, 3600);
        if (f[0] == "flap" && f.size() == 6) {
            s.powerPattern = PowerPattern::FLAP;
            s.flapsPerDay = a, s.flapMinS = b, s.flapMaxS = c;
            if (c < b) invalid("power_pattern");
        } else {
            s.bootSpreadS = c;
            s.machineUpS = a * kSecondsPerHour, s.machineDownS = b * kSecondsPerHour;
            if (f.size() >= 7) s.machineSpreadS = real(f[6], "power_pattern", 0, 7200);
            if (f[0] == "fixed" && f.size() == 6) s.powerPattern = PowerPattern::FIXED;
            else if (f[0] == "coincide" && f.size() == 7) s.powerPattern = PowerPattern::COINCIDE;
            else if (f[0] == "shift" && f.size() == 8 && a < b && b <= 24) {
                s.powerPattern = PowerPattern::SHIFT;
                s.shiftOnS = s.machineUpS, s.shiftOffS = s.machineDownS;
                s.startDay = unsigned(integer(f[7], "power_pattern", 0, 6));
            } else invalid("power_pattern");
        }
    }
    s.ghosts = uint16_t(integer(file.take("ghost_clients", "0"), "ghost_clients", 0, s.clients - 1));
    if (s.ghosts && !s.machineGroups) invalid("ghost_clients", "needs machine_power or power_pattern");
    s.powerDetail = integer(file.take("power_detail", "0"), "power_detail", 0, 1) != 0;
    s.keepSample = integer(file.take("keep_sample", "0"), "keep_sample", 0, 1) != 0;
    s.queueDepth = unsigned(integer(file.take("queue_depth", "0"), "queue_depth", 0, 64));
    s.newestFirst = integer(file.take("newest_first", "0"), "newest_first", 0, 1) != 0;
    if (s.newestFirst && !s.queueDepth) invalid("newest_first", "needs a queue_depth above 0");
    s.countRefused = integer(file.take("count_refused", "0"), "count_refused", 0, 1) != 0;
    const auto d = split(file.take("boot_delay", "0:0"), ':');
    if (d.size() != 2) invalid("boot_delay");
    s.bootDelayMinS = real(d[0], "boot_delay", 0, 3600);
    s.bootDelayMaxS = real(d[1], "boot_delay", s.bootDelayMinS, 3600);
    const auto j = split(file.take("sequence_jump", "0:0"), ':');
    if (j.size() != 2) invalid("sequence_jump");
    s.jumpsPerDay = real(j[0], "sequence_jump", 0, 1000);
    s.jumpSize = integer(j[1], "sequence_jump", 0, 30000);
    const auto r = split(file.take("rate_change", "none"), ':');
    if (r[0] == "return" && r.size() == 3) s.rateChangeAtReturn = true;
    else if (r[0] == "at" && r.size() == 4)
        for (const auto& value : split(r[1], ',')) s.rateChangesS.push_back(real(value, "rate_change", 0, 720) * kSecondsPerHour);
    else if (r[0] != "none") invalid("rate_change");
    if (r[0] != "none") {
        s.rateFactor = real(r[r.size() - 2], "rate_change", 0.001, 1000);
        s.rateShare = real(r.back(), "rate_change", 0, 1);
        if (s.traffic == Traffic::BURSTY) invalid("rate_change", "not with bursty traffic");
    }
}

Scenario parseScenario(const std::string& path) {
    ScenarioFile file(path);
    Scenario s{};
    s.id = file.id;
    constexpr const char* kOldNames[][2] = {
        {"x_fade", "fading_db"}, {"x_width", "decode_width_db"}, {"x_thr", "threshold_shift_db"}, {"x_len_per", "length_loss"},
        {"x_data_loss", "data_loss"}, {"x_jam", "interference_share"}, {"x_jam_burst", "interference_burst_s"},
        {"x_jam_where", "interference_where"}, {"x_jam_capture", "interference_capture_db"}, {"x_jam_floor", "interference_floor_db"},
        {"x_jam_exponent", "interference_exponent"},
        {"x_stagger", "even_phases"}, {"x_csma", "aloha_sense"}, {"x_cal", "fixed_dense"}, {"x_multi", "fixed_many_slots"},
        {"x_sync_s", "fixed_sync_s"}, {"x_sf_exp", "fixed_slot_weight"}, {"x_guard_us", "fixed_guard_us"},
        {"x_anchor_s", "fixed_hold_s"}, {"x_tail_us", "fixed_tail_us"}};
    for (const auto& name : kOldNames) file.rename(name[0], name[1]);
    s.clients = uint16_t(integer(file.take("clients", "16"), "clients", 1, kPopulationLimit));
    s.hours = real(file.take("hours", "24"), "hours", 1, 720);
    s.warmup = real(file.take("warmup_fraction", "0.2"), "warmup_fraction", 0, 0.5);
    s.ceiling = uint8_t(integer(file.take("payload_ceiling", "32"), "payload_ceiling", 1, 64));

    const auto profile = file.take("profile", "US_FCC_15_249");
    if (profile == "MODEL_DUTY") {
        const auto ppm = integer(file.take("model_duty_ppm", "10000"), "model_duty_ppm", 1, 1000000);
        constexpr uint64_t windowUs = 3600ull * 1000000u;
        s.clientRules.duty = s.gatewayRules.duty = {windowUs, windowUs * ppm / 1000000u};
    } else {
        if (file.has("model_duty_ppm")) invalid("model_duty_ppm", "requires MODEL_DUTY");
        regulatory::ProfileId id;
        if (profile == "US_FCC_15_249") id = regulatory::ProfileId::US_FCC_15_249;
        else if (profile == "ID_920_923") id = regulatory::ProfileId::ID_920_923;
        else invalid("profile");
        s.gatewayRules = regulatory::accessRules(*regulatory::find(id), true);
        s.clientRules = regulatory::accessRules(*regulatory::find(id), false);
    }

    parseTraffic(file, s);
    parseChannel(file, s);
    s.controlLoss = real(file.take("control_loss", "0"), "control_loss", 0, 0.9);
    s.dataLoss = real(file.take("data_loss", "0"), "data_loss", 0, 0.9);
    s.fadingDb = real(file.take("fading_db", "1"), "fading_db", 0, 20);
    s.decodeWidthDb = real(file.take("decode_width_db", "0.75"), "decode_width_db", 0.01, 20);
    s.thresholdShiftDb = real(file.take("threshold_shift_db", "0"), "threshold_shift_db", -20, 20);
    s.lengthLoss = integer(file.take("length_loss", "0"), "length_loss", 0, 1) != 0;
    s.jamShare = real(file.take("interference_share", "0"), "interference_share", 0, 0.9);
    s.jamBurstS = real(file.take("interference_burst_s", "0.5"), "interference_burst_s", 0.001, 3600);
    s.jamWhere = uint8_t(integer(file.take("interference_where", "0"), "interference_where", 0, 3));
    s.jamCaptureDb = real(file.take("interference_capture_db", "0"), "interference_capture_db", 0, 60);
    s.jamFloorDb = real(file.take("interference_floor_db", "-20"), "interference_floor_db", -60, 60);
    s.jamExponent = real(file.take("interference_exponent", "3.5"), "interference_exponent", 1, 10);
    s.evenPhases = integer(file.take("even_phases", "0"), "even_phases", 0, 1) != 0;
    if (s.evenPhases && s.traffic != Traffic::PERIODIC) invalid("even_phases", "requires periodic traffic");
    s.clockDrift = real(file.take("clock_drift_ppm", "0"), "clock_drift_ppm", 0, 500);
    s.jitter = real(file.take("timing_jitter_us", "0"), "timing_jitter_us", 0, 100000);

    const auto g = split(file.take("gateway_restarts", "none"), ':');
    if (g.size() == 2 && g[0] == "at") {
        for (const auto& value : split(g[1], ','))
            s.gatewayRestarts.push_back(real(value, "gateway_restarts", 0, kMaxReal / kSecondsPerHour) * kSecondsPerHour);
        std::sort(s.gatewayRestarts.begin(), s.gatewayRestarts.end());
        s.gatewayRestarts.erase(std::unique(s.gatewayRestarts.begin(), s.gatewayRestarts.end()), s.gatewayRestarts.end());
    } else if (g.size() != 1 || g[0] != "none") invalid("gateway_restarts");
    const auto c = split(file.take("client_restarts", "none"), ':');
    if (c.size() == 2 && c[0] == "rate") s.restartsPerDay = real(c[1], "client_restarts");
    else if (c.size() != 1 || c[0] != "none") invalid("client_restarts");

    const auto gone = split(file.take("absent_clients", "none"), ':');
    if (gone.size() == 2 || gone.size() == 3) {
        s.absentClients = uint16_t(integer(gone[0], "absent_clients", 1, s.clients));
        s.absentFromS = real(gone[1], "absent_clients", 0, 720) * kSecondsPerHour;
        if (gone.size() == 3) {
            s.absentUntilS = real(gone[2], "absent_clients", 0, 720) * kSecondsPerHour;
            if (s.absentUntilS <= s.absentFromS) invalid("absent_clients", "the return must follow the start");
            if (s.restartsPerDay > 0) invalid("absent_clients", "a return needs client_restarts none");
        }
        if (s.absentClients == s.clients) invalid("absent_clients", "one Client must stay");
    } else if (gone.size() != 1 || gone[0] != "none") invalid("absent_clients");
    const auto m = split(file.take("machine_power", "none"), ':');
    if (m.size() == 5) {
        s.machineGroups = uint16_t(integer(m[0], "machine_power", 1, s.clients));
        s.machineShare = real(m[1], "machine_power", 0, 1);
        s.machineUpS = real(m[2], "machine_power", 0.1, 720) * kSecondsPerHour;
        s.machineDownS = real(m[3], "machine_power", 0.1, 720) * kSecondsPerHour;
        s.bootSpreadS = real(m[4], "machine_power", 0, 600);
        if (s.absentClients || s.restartsPerDay > 0) invalid("machine_power", "needs absent_clients and client_restarts none");
    } else if (m.size() != 1 || m[0] != "none") invalid("machine_power");
    parsePower(file, s);
    if (file.has("aloha_sf")) s.alohaSf = uint8_t(integer(file.take("aloha_sf"), "aloha_sf", kBaseSf, phy::maxDataSf));
    s.fixedLinkStep = uint8_t(integer(file.take("fixed_link_step", "0"), "fixed_link_step", 0, phy::maxDataSf - kBaseSf));
    s.captureDb = real(file.take("capture_db", "6"), "capture_db", 0, kMaxDb);
    const auto alohaDelay = file.take("aloha_delay_max_s", "period");
    if (alohaDelay != "period") s.alohaDelayMaxS = real(alohaDelay, "aloha_delay_max_s");
    s.alohaSends = uint8_t(integer(file.take("aloha_sends", "1"), "aloha_sends", 1, 16));
    s.alohaGapS = real(file.take("aloha_gap_s", "60"), "aloha_gap_s", 1, 86400);
    s.alohaSlotted = integer(file.take("aloha_slotted", "0"), "aloha_slotted", 0, 1) != 0;
    s.fixedRepeats = uint8_t(integer(file.take("fixed_repeats", "0"), "fixed_repeats", 0, 15));
    s.fixedWeight = real(file.take("fixed_weight", "0"), "fixed_weight", 0, 1);
    s.fixedPhase = uint8_t(integer(file.take("fixed_phase", "0"), "fixed_phase", 0, 2));
    s.fixedPlanPpm = uint32_t(integer(file.take("fixed_plan_ppm", "0"), "fixed_plan_ppm", 0, 1000000));
    if (s.fixedPlanPpm && s.fixedPhase != 2) invalid("fixed_plan_ppm", "requires fixed_phase=2");
    s.fixedDense = integer(file.take("fixed_dense", "0"), "fixed_dense", 0, 1) != 0;
    for (const char* key : {"fixed_sync_s", "fixed_slot_weight", "fixed_many_slots", "fixed_tail_us"})
        if (!s.fixedDense && file.has(key)) invalid(key, "requires fixed_dense");
    s.fixedSyncS = real(file.take("fixed_sync_s", "0"), "fixed_sync_s", 0, 3600);
    s.fixedSlotWeight = real(file.take("fixed_slot_weight", "0"), "fixed_slot_weight", 0, 1);
    s.fixedManySlots = integer(file.take("fixed_many_slots", "1"), "fixed_many_slots", 0, 1) != 0;
    s.fixedTailUs = uint32_t(integer(file.take("fixed_tail_us", "0"), "fixed_tail_us", 0, 1000000));
    s.fixedGuardUs = uint32_t(integer(file.take("fixed_guard_us", "0"), "fixed_guard_us", 0, 2000000));
    s.fixedHoldS = real(file.take("fixed_hold_s", "3600"), "fixed_hold_s", 1, 7200);
    s.alohaSense = real(file.take("aloha_sense", "0"), "aloha_sense", 0, 1);
    s.trace = integer(file.take("trace", "0"), "trace", 0, 1) != 0;
    s.requestBoostMetrics = integer(file.take("request_boost_metrics", "0"), "request_boost_metrics", 0, 1) != 0;
    if (integer(file.take("tx_watchdog_reserve", "0"), "tx_watchdog_reserve", 0, 1)) s.txReserveUs = kTxTimeoutUs;
    s.pacedDuty = integer(file.take("paced_duty", "0"), "paced_duty", 0, 1) != 0;
    s.silenceMetrics = integer(file.take("silence_metrics", "0"), "silence_metrics", 0, 1) != 0;
    const auto format = file.take("frame_format", "handshake");
    if (format != "handshake" && format != "v8" && format != "v9") invalid("frame_format");
    s.wireV9 = format == "v9";
    s.v8 = format == "v8" || s.wireV9;
    if (s.v8) {
        if (s.payloadMin < kRecordHeaderBytes) invalid("payload", "wire v8 records need at least 6 bytes");
        s.v8Hint = integer(file.take("v8_next_hint", "1"), "v8_next_hint", 0, 1) != 0;
        s.v8FixedGated = integer(file.take("v8_fixed_gated", "0"), "v8_fixed_gated", 0, 1) != 0;
        s.v8Pace = integer(file.take("v8_pacing", "1"), "v8_pacing", 0, 1) != 0;
        s.v8OuterLoop = integer(file.take("v8_outer_loop", "1"), "v8_outer_loop", 0, 1) != 0;
        s.linkWidth = float(real(file.take("link_width", "0"), "link_width", 0, 10));
        s.linkStep = float(real(file.take("link_step", "0.5"), "link_step", 0, 10));
        s.linkFloor = float(real(file.take("link_floor", "0.2"), "link_floor", 0.001, 0.9));
        s.linkNeed = float(real(file.take("link_need", "2"), "link_need", 0, 10));
        s.v8ThresholdError = float(real(file.take("v8_threshold_error", "0"), "v8_threshold_error", -kMaxDb, kMaxDb));
    }
    if (s.wireV9) {
        const auto order = file.take("v9_order", "index");
        if (order != "index" && order != "request") invalid("v9_order");
        s.v9Rules.order = order == "index" ? span_schedule::Order::INDEX : span_schedule::Order::REQUEST;
        s.v9Rules.minFrames = uint8_t(integer(file.take("v9_frames_min", "2"), "v9_frames_min", 1, span_schedule::kMaxFrames));
        s.v9Rules.maxFrames = uint8_t(integer(file.take("v9_frames_max", "32"), "v9_frames_max", s.v9Rules.minFrames, span_schedule::kMaxFrames));
        s.v9Rules.repeat = integer(file.take("v9_repeat", "1"), "v9_repeat", 0, 1) != 0;
        s.v9Rules.group = uint8_t(integer(file.take("v9_group", "0"), "v9_group", 0, 3));
        s.v9Rules.turnMax = uint8_t(integer(file.take("v9_turn_max", "32"), "v9_turn_max", 0, 250));
        s.v9Rules.turnMin = uint8_t(integer(file.take("v9_turn_min", "4"), "v9_turn_min", 1, 32));
        s.v9Rules.ahead = uint8_t(integer(file.take("v9_turn_ahead", "16"), "v9_turn_ahead", 0, 128));
        s.v9Rules.quiet = uint8_t(integer(file.take("v9_turn_quiet", "6"), "v9_turn_quiet", 0, 200));
        s.v9Rules.load = float(real(file.take("v9_turn_load", "0.8"), "v9_turn_load"));
        s.v9Certain = float(real(file.take("v9_certain", "1"), "v9_certain"));
        s.v9Interval = integer(file.take("v9_interval", "0"), "v9_interval", 0, 1) != 0;
        s.v9Rules.margin = float(real(file.take("v9_turn_margin", "1.2"), "v9_turn_margin"));
        s.v9Rules.tight = integer(file.take("v9_tight", "0"), "v9_tight", 0, 1) != 0;
        // Iteration 093: steady slots for fast Clients that cannot announce, and no early poll of the slow ones.
        s.v9Rules.steady = float(real(file.take("v9_steady", "0"), "v9_steady", 0, 4));
        s.v9Rules.steadyMax = float(real(file.take("v9_steady_max", "32"), "v9_steady_max", 0, 1000));
        s.v9Rules.defer = float(real(file.take("v9_defer", "0"), "v9_defer", 0, 100));
        s.v9Irregular = integer(file.take("v9_irregular", "0"), "v9_irregular", 0, 1) != 0;
        s.v9Rules.open = float(real(file.take("v9_open_load", "0"), "v9_open_load", 0, 100));
        s.v9Rules.time = float(real(file.take("v9_time", "0"), "v9_time", 0, 1));
        s.v9Rules.fill = float(real(file.take("v9_fill", "0"), "v9_fill", 0, 1));
        s.v9Open = integer(file.take("v9_open", "1"), "v9_open", 0, 1) != 0;
        s.v9DeadSpanUndo = integer(file.take("v9_dead_span_undo", "0"), "v9_dead_span_undo", 0, 1) != 0;
        s.v9DeadSpanResend = integer(file.take("v9_dead_span_resend", "0"), "v9_dead_span_resend", 0, 1) != 0;
        s.v9MissOncePerBeacon = integer(file.take("v9_miss_once_per_beacon", "0"), "v9_miss_once_per_beacon", 0, 1) != 0;
        s.v9BeaconListen = integer(file.take("v9_beacon_listen", "0"), "v9_beacon_listen", 0, 1) != 0;
        if (s.queueDepth) s.newestFirst = true;  // The only order of the wire v9 queue.
    }
    s.rescue = int(integer(file.take("x_rescue", "0"), "x_rescue", 0, 64));
    s.rescueS = real(file.take("x_rescue_s", "2400"), "x_rescue_s");
    s.rescueSf = int(integer(file.take("x_rescue_sf", "10"), "x_rescue_sf", 7, 10));
    s.rescueWindow = int(integer(file.take("x_rescue_window", "1"), "x_rescue_window", 1, 64));
    s.rescueAfter = int(integer(file.take("x_rescue_after", "0"), "x_rescue_after", 0, 320));
    s.rescueKeep = integer(file.take("x_rescue_keep", "0"), "x_rescue_keep", 0, 1) != 0;
    s.rescueRepeat = int(integer(file.take("x_rescue_repeat", "0"), "x_rescue_repeat", 0, 15));
    s.rescueSnr = real(file.take("x_rescue_snr", "-99"), "x_rescue_snr", -99, 20);
    s.rescueHear = integer(file.take("x_rescue_hear", "0"), "x_rescue_hear", 0, 1) != 0;
    s.rescueNew = integer(file.take("x_rescue_new", "0"), "x_rescue_new", 0, 1) != 0;
    s.rescueAll = integer(file.take("x_rescue_all", "0"), "x_rescue_all", 0, 1) != 0;
    s.rescueSync = int(integer(file.take("x_rescue_sync", "0"), "x_rescue_sync", 0, 256));
    s.rescueBit = int(integer(file.take("x_rescue_bit", "0"), "x_rescue_bit", 0, 2));
    s.rescueOnS = real(file.take("x_rescue_on_s", "7200"), "x_rescue_on_s");
    s.rescueStale = real(file.take("x_rescue_stale", "480"), "x_rescue_stale");
    s.rescueSyncAge = real(file.take("x_rescue_sync_age", "900"), "x_rescue_sync_age");
    s.liveMetrics = integer(file.take("live_metrics", "0"), "live_metrics", 0, 1) != 0;
    s.dutyMetrics = integer(file.take("duty_metrics", "0"), "duty_metrics", 0, 1) != 0;

    s.energy = file.has("energy_tx_ma") && file.has("energy_rx_ma") && file.has("energy_v") && file.has("energy_source");
    if (file.has("energy_tx_ma")) s.energyTxMa = real(file.take("energy_tx_ma"), "energy_tx_ma");
    if (file.has("energy_rx_ma")) s.energyRxMa = real(file.take("energy_rx_ma"), "energy_rx_ma");
    if (file.has("energy_v")) s.energyV = real(file.take("energy_v"), "energy_v", std::numeric_limits<double>::min());
    if (file.has("energy_source") && file.take("energy_source").empty()) invalid("energy_source");
    if (!std::isfinite(std::max(s.energyTxMa, s.energyRxMa) * s.energyV * kSecondsPerHour)) invalid("energy_v");
    file.finish();
    return s;
}
}  // namespace experiment
