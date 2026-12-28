// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "scenario.h"

#include <cstdio>

namespace experiment {
constexpr const char* kEngineVersion = "059.1";
constexpr const char* kEvidence = "MODEL";
constexpr const char* kRunHeader =
    "evidence,engine_version,scenario_hash,seed,sf_policy,access,clients,hours,generated,offered_samples_per_h,"
    "offered_bytes_per_h,delivered_distinct,app_delivery_ratio,data_tx,data_rx_ok,pdr,goodput_bytes_per_h,"
    "first_attempt_success,retx_per_delivery,retx_airtime_share,gap_p50_s,gap_p95_s,gap_p99_s,gap_max_s,"
    "aoi_mean_s,aoi_norm_mean,peak_aoi_mean_s,aoi_max_s,deadline_miss_ratio,time_over_deadline,jain_delivery,"
    "jain_norm_aoi,starved_clients,first_delivery_mean_s,first_delivery_max_s,restart_recovery_mean_s,"
    "restart_recovery_max_s,sf_changes_per_client_h,sf_settle_mean_s,gw_tx_s_per_h,client_tx_s_per_h_mean,"
    "client_tx_s_per_h_max,reserved_unused_s_per_h,frames_sent_per_h,frames_deferred_per_h,energy_client_mj_per_h,"
    "select_us_mean,select_us_max,state_bytes,wall_s,feasible";
constexpr const char* kClientHeader =
    "seed,sf_policy,access,client,period_s,deadline_s,final_sf,generated,delivered_distinct,app_delivery_ratio,"
    "aoi_mean_s,aoi_norm_mean,peak_aoi_mean_s,deadline_miss_ratio,gap_max_s,first_delivery_s,sf_changes,tx_s_per_h";
constexpr const char* kFrameHeader =
    "evidence,frame,time_s,roster,beacon_tx,requests,granted,data_tx,data_rx_ok,delivered_distinct,"
    "launch_misses,airtime_deferred";
constexpr const char* kRequestBoostHeader =
    "evidence,idle_boost_s_per_h,positions_lost_to_idle_boost_per_beacon,positions_per_beacon";
constexpr const char* kLiveHeader =
    "evidence,live_aoi_norm_mean,live_age_p95_norm,live_gap_max_s,live_delivery_ratio,absent_position_share";
constexpr const char* kSilenceHeader =
    "evidence,others_age_during_norm,others_age_after_norm,return_delay_mean_s,return_delay_max_s,"
    "clients_not_returned,live_silent_share";
constexpr const char* kDutyHeader =
    "evidence,worst_client_norm_age,duplicates,beacon_s_per_h,grant_s_per_h,feedback_s_per_h,"
    "request_s_per_h_mean,first_data_s_per_h_mean,retry_data_s_per_h_mean";

struct DutyStats {
    double beacon = 0, grant = 0, feedback = 0, request = 0, firstData = 0, retryData = 0;
    uint64_t duplicates = 0;
};

class CsvFile {
public:
    CsvFile(const std::string& directory, const char* name, const char* header, bool enabled = true) : name_(name) {
        if (!enabled) return;
        file_ = std::fopen((directory + '/' + name).c_str(), "wb");
        if (!file_) throw std::runtime_error(std::string(name_) + ": cannot open in output directory");
        std::fputs(header, file_);
        std::fputc('\n', file_);
    }
    CsvFile(const CsvFile&) = delete;
    CsvFile& operator=(const CsvFile&) = delete;
    ~CsvFile() { if (file_) std::fclose(file_); }

    bool enabled() const { return file_ != nullptr; }
    void line(const std::string& row) { std::fputs(row.c_str(), file_); }
    void finish() {
        if (!file_) return;
        const bool failed = std::ferror(file_) != 0;
        const int result = std::fclose(file_);
        file_ = nullptr;
        if (failed || result != 0) throw std::runtime_error(std::string(name_) + ": write failed");
    }

private:
    const char* name_;
    std::FILE* file_ = nullptr;
};

class Row {
public:
    explicit Row(CsvFile& file) : file_(file) { stream_ << std::setprecision(12); }

    template <typename T>
    Row& put(const T& value, bool present = true) {
        if (!first_) stream_ << ',';
        first_ = false;
        if (present) stream_ << value;
        return *this;
    }

    Row& ratio(double numerator, double denominator) {
        return put(denominator ? numerator / denominator : 0, denominator != 0);
    }

    void finish() { file_.line(stream_.str() + '\n'); }

private:
    CsvFile& file_;
    std::ostringstream stream_;
    bool first_ = true;
};

struct Measure {
    double from, end;
    bool contains(double t) const { return t >= from && t < end; }
    double span() const { return end - from; }
    double hours() const { return span() / kSecondsPerHour; }
    double overlap(double a, double b) const { return std::max(0.0, std::min(b, end) - std::max(a, from)); }
};

struct Moments {
    uint64_t count = 0;
    double total = 0, high = 0;
    void add(double value) {
        ++count;
        total += value;
        high = std::max(high, value);
    }
};

// The absence and the equally long time after the return.
struct Absence {
    double from = kNever, until = kNever;
    double length() const { return until - from; }
};

struct V9Diagnostics {
    double newestGenerated = 0, sourceArea = 0, acceptedAt = 0, resetArea = 0;
    double beaconAt = 0, beaconTime = 0, missTime = 0;
    uint64_t beacons = 0, misses = 0, sf10Misses = 0, sf10Beacons = 0;
    uint64_t polls = 0, unheardPolls = 0, emptyPolls = 0, tableTx = 0;
    uint64_t openTx = 0, openCollisions = 0, openWithoutTable = 0, openRx = 0, fastOpenTx = 0;
    Moments deliveredDelay;
    struct Attempt { double taken, at; bool openCollision; };
    struct Delivery { double taken, at; };
    std::vector<double> generated;
    std::vector<Attempt> attempts;
    std::vector<Delivery> deliveries;

    struct Gap { double beforeTx = 0, afterOpenCollision = 0, afterOtherTx = 0; };

    // Each generation advances the source timestamp by a positive increment.
    // That increment stays missing until any sample at least as new arrives.
    Gap splitGap(const Measure& measure) const {
        Gap gap;
        size_t tx = 0, rx = 0;
        double previous = 0;
        for (const auto taken : generated) {
            const auto increment = taken - previous;
            previous = taken;
            while (tx < attempts.size() && attempts[tx].taken < taken) ++tx;
            while (rx < deliveries.size() && deliveries[rx].taken < taken) ++rx;
            const auto end = rx < deliveries.size() ? deliveries[rx].at : measure.end;
            const auto split = tx < attempts.size() ? std::min(end, attempts[tx].at) : end;
            gap.beforeTx += increment * measure.overlap(taken, split);
            const auto remainder = increment * measure.overlap(split, end);
            if (tx < attempts.size() && attempts[tx].openCollision) gap.afterOpenCollision += remainder;
            else gap.afterOtherTx += remainder;
        }
        return gap;
    }

    void advanceSource(const Measure& measure, double at) {
        const auto from = std::max(measure.from, newestGenerated);
        const auto to = std::min(measure.end, at);
        if (to > from) sourceArea += (to - from) * (from + to - 2 * newestGenerated) / 2;
        newestGenerated = at;
    }

    void advanceBeacon(const Measure& measure, double at) {
        const auto elapsed = measure.overlap(beaconAt, at);
        if (beaconAt > 0) {
            beaconTime += elapsed;
            if (lastMissed) missTime += elapsed;
        }
        beaconAt = at;
    }

    bool lastMissed = false;

    void beacon(const Measure& measure, double at, bool decoded, bool decodedSf10, uint8_t sf) {
        advanceBeacon(measure, at);
        if (measure.contains(at)) {
            ++beacons;
            misses += !decoded;
            sf10Misses += !decodedSf10;
            sf10Beacons += sf == phy::maxDataSf;
        }
        lastMissed = !decoded;
    }
};

struct ClientStats {
    bool diagnoseV9 = false;
    V9Diagnostics v9;
    uint64_t generated = 0, offeredBytes = 0, distinct = 0, deliveredBytes = 0, onTime = 0, sfChanges = 0;
    double area = 0, over = 0, ageMax = 0, txSeconds = 0;
    double first = -1, measuredFirst = -1, measuredLast = -1, gapMax = 0, lastSfChange = 0;
    double freshest = 0, integratedTo = 0, pendingRestart = -1;
    uint8_t finalSf = kBaseSf;
    Absence absence;
    double absenceArea[2]{}, firstBack = -1;
    // Age while the Client has power, counted from the last sample or the last power-on.
    const std::vector<std::pair<double, double>>* off = nullptr;
    double poweredArea = 0, longestWait = 0, lastPoll = 0;
    double rawArea = 0, overTwo = 0, period = 1;  // Age not reset at power-on; time with an age above two periods.
    double longestSilence = 0;  // As longestWait, but it includes waits that end with a loss of power or the run.
    void waited(double from, double to, double floor) {
        double on = 0;
        for (size_t k = 0; k <= off->size(); ++k) {
            const double stop = k < off->size() ? (*off)[k].first : kNever;
            const double b = std::min(to, stop);
            if (b > floor) longestSilence = std::max(longestSilence, b - std::max(from, on));
            if (k < off->size()) on = (*off)[k].second;
        }
    }
    std::vector<double> back;  // First delivery after each power-on.

    void powered(const Measure& measure, double from, double to) {
        from = std::max(from, measure.from);
        to = std::min(to, measure.end);
        double on = 0;
        for (size_t k = 0; k <= off->size(); ++k) {
            const double stop = k < off->size() ? (*off)[k].first : kNever;
            const double a = std::max(from, on), b = std::min(to, stop), base = std::max(freshest, on);
            if (b > a) {
                rawArea += (a + b - 2 * freshest) * (b - a) / 2;
                overTwo += std::max(0.0, b - std::max(a, base + 2 * period));
            }
            if (b > a && b > base) poweredArea += (std::max(a, base) + b - 2 * base) * (b - std::max(a, base)) / 2;
            if (k < off->size()) on = (*off)[k].second;
        }
    }
    bool keepAges = false;
    std::vector<std::pair<double, double>> ages;  // Age at both ends of each linear piece.
    Moments peaks;

    void offer(const Measure& measure, double at, uint8_t bytes) {
        if (!measure.contains(at)) return;
        ++generated;
        offeredBytes += bytes;
    }

    void advance(const Measure& measure, double at, double deadline) {
        const double from = std::max(measure.from, integratedTo);
        const double to = std::min(measure.end, at);
        if (to > from) {
            const double ageFrom = from - freshest, ageTo = to - freshest;
            area += (ageFrom + ageTo) * (to - from) / 2;
            if (diagnoseV9) v9.resetArea += (to - from) * (v9.acceptedAt - freshest);
            over += std::max(0.0, to - std::max(from, freshest + deadline));
            ageMax = std::max(ageMax, ageTo);
            if (keepAges) ages.emplace_back(ageFrom, ageTo);
        }
        if (off) powered(measure, integratedTo, at);
        if (absence.until < kNever)
            for (unsigned w = 0; w < 2; ++w) {
                const double a = std::max(integratedTo, w ? absence.until : absence.from);
                const double b = std::min(at, absence.until + w * absence.length());
                if (b > a) absenceArea[w] += (a + b - 2 * freshest) * (b - a) / 2;
            }
        integratedTo = at;
    }

    void appliedSf(const Measure& measure, uint8_t sf, double at) {
        if (sf != finalSf) {
            if (measure.contains(at)) ++sfChanges;
            lastSfChange = at;
            finalSf = sf;
        }
    }

    bool starved(const Measure& measure, double period) const {
        if (measuredFirst < 0) return measure.span() >= 10 * period;
        return std::max(gapMax, std::max(measuredFirst - measure.from, measure.end - measuredLast)) >= 10 * period;
    }
};

struct RunStats {
    DutyStats duty;
    uint64_t dataTx = 0, dataRx = 0, retryTx = 0, grants = 0, firstRx = 0, sent = 0, deferred = 0;
    uint64_t reservedUs = 0;
    uint64_t idleBoostUs = 0, positions = 0, polled = 0, polledAbsent = 0;
    uint64_t liveDecisions = 0, liveSilent = 0;
    int64_t positionsLostToIdleBoost = 0;
    double dataSeconds = 0, retrySeconds = 0, usedFromReservations = 0, gatewayTx = 0;
    double pendingGatewayRestart = -1;
    Moments recovery, selections;
    std::vector<double> gaps;

    void deliver(const Measure& measure, ClientStats& node, double deadline, double taken, uint8_t bytes, double at) {
        node.advance(measure, at, deadline);
        if (node.first < 0) node.first = at;
        if (node.off)
            for (size_t k = 0; k < node.off->size(); ++k)
                if (node.back[k] < 0 && at >= (*node.off)[k].second &&
                    (k + 1 == node.off->size() || at < (*node.off)[k + 1].first)) node.back[k] = at;
        if (node.firstBack < 0 && at >= node.absence.until) node.firstBack = at;
        if (pendingGatewayRestart >= 0) {
            recovery.add(at - pendingGatewayRestart);
            pendingGatewayRestart = -1;
        }
        if (node.pendingRestart >= 0) {
            recovery.add(at - node.pendingRestart);
            node.pendingRestart = -1;
        }
        if (measure.contains(at)) {
            node.peaks.add(at - node.freshest);
            if (node.measuredFirst < 0) node.measuredFirst = at;
            if (node.measuredLast >= 0) {
                const double gap = at - node.measuredLast;
                node.gapMax = std::max(node.gapMax, gap);
                gaps.push_back(gap);
            }
            node.measuredLast = at;
            if (measure.contains(taken)) {
                ++node.distinct;
                node.deliveredBytes += bytes;
                if (at - taken <= deadline) ++node.onTime;
            }
        }
        if (node.diagnoseV9 && taken > node.freshest) {
            node.v9.acceptedAt = at;
            node.v9.deliveries.push_back({taken, at});
            if (measure.contains(at)) node.v9.deliveredDelay.add(at - taken);
        }
        node.freshest = std::max(node.freshest, taken);
    }
};

struct FrameStats {
    unsigned roster = 0, beaconTx = 0, requests = 0, granted = 0;
    uint64_t dataTx = 0, dataRx = 0, distinct = 0, launchMisses = 0;
    bool deferred = false;

    void write(CsvFile& file, uint32_t frame, double start, bool scheduled) const {
        if (file.enabled())
            Row(file).put(kEvidence).put(frame + 1).put(start).put(roster, scheduled).put(beaconTx, scheduled)
                .put(requests, scheduled).put(granted, scheduled).put(dataTx).put(dataRx).put(distinct)
                .put(launchMisses, scheduled).put(unsigned(deferred), scheduled).finish();
    }
};

// Clients that stay for the whole run. An absent Client enters none of the
// live values. It stays registered, so its polls still cost airtime.
template <typename Nodes>
void writeLiveReport(const Measure& m, const Nodes& nodes, const RunStats& totals, CsvFile& file) {
    double norm = 0, gapMax = 0, ageHigh = 0;
    uint64_t live = 0, generated = 0, delivered = 0;
    for (const auto& node : nodes) {
        if (node.absent) continue;
        const auto& c = node.stats;
        ++live;
        norm += c.area / m.span() / node.config.period;
        ageHigh = std::max(ageHigh, c.ageMax / node.config.period);
        generated += c.generated;
        delivered += c.distinct;
        // The open intervals at both edges of the window count as gaps.
        gapMax = std::max(gapMax, c.measuredFirst < 0 ? m.span()
            : std::max(c.gapMax, std::max(c.measuredFirst - m.from, m.end - c.measuredLast)));
    }
    // Smallest normalized age that is not exceeded in 95 % of the live Client time.
    double low = 0, high = ageHigh;
    for (unsigned i = 0; i < 50; ++i) {
        const double level = (low + high) / 2;
        double below = 0;
        for (const auto& node : nodes) {
            if (node.absent) continue;
            for (const auto& piece : node.stats.ages)
                below += std::max(0.0, std::min(piece.second, level * node.config.period) - piece.first);
        }
        (below < 0.95 * m.span() * live ? low : high) = level;
    }
    Row(file).put(kEvidence).put(norm / live).put(high).put(gapMax).ratio(delivered, generated)
        .ratio(totals.polledAbsent, totals.polled).finish();
}

// Effect of an absence that ends. The other Clients are those that stay.
template <typename Nodes>
void writeSilenceReport(const Measure& m, const Nodes& nodes, const RunStats& totals, CsvFile& file) {
    double area[2]{};
    uint64_t others = 0, missing = 0;
    Moments delay;
    bool returns = false;
    for (const auto& node : nodes) {
        const auto& c = node.stats;
        returns = c.absence.until < kNever;
        if (!node.absent) {
            ++others;
            for (unsigned w = 0; w < 2; ++w) area[w] += c.absenceArea[w] / c.absence.length() / node.config.period;
        } else if (returns) {
            // Without a delivery the delay is counted up to the end of the run.
            missing += c.firstBack < 0;
            delay.add((c.firstBack < 0 ? m.end : c.firstBack) - c.absence.until);
        }
    }
    Row(file).put(kEvidence).put(area[0] / others, returns).put(area[1] / others, returns)
        .ratio(delay.total, delay.count).put(delay.high, delay.count != 0).put(missing, returns)
        .ratio(totals.liveSilent, totals.liveDecisions).finish();
}

constexpr const char* kPowerHeader =
    "evidence,powered_age_norm,steady_age_norm,machine_age_norm,return_delay_mean_s,return_delay_p95_s,"
    "return_delay_max_s,returns,returns_missed,longest_poll_wait_s,off_poll_share,live_silent_share";
constexpr const char* kPowerClientHeader = "client,period_s,machine,powered_age_s,longest_silence_s,delivered";
constexpr const char* kPowerDetailHeader =
    ",powered_age_s,worst_age_norm,p95_age_norm,worst_age_s,p95_age_s,longest_silence_s,group_return_s,delivered,raw_age_norm,over_two_periods";

// Ages count only the time with power, from the last sample or the last power-on.
template <typename Nodes>
void writePowerClients(const Measure& m, const Nodes& nodes, CsvFile& file) {
    unsigned id = 0;
    for (const auto& node : nodes) {
        double on = m.span();
        for (const auto& o : *node.stats.off) on -= m.overlap(o.first, o.second);
        Row(file).put(++id).put(node.config.period).put(node.stats.off->empty() ? 0 : 1)
            .ratio(node.stats.poweredArea, on).put(node.stats.longestSilence).put(node.stats.distinct).finish();
    }
}

template <typename Nodes>
void writePowerReport(const Measure& m, const Nodes& nodes, const RunStats& totals, CsvFile& file, bool detail) {
    double sum[2]{}, wait = 0, ageSum = 0, silence = 0, raw = 0, over = 0;
    uint64_t delivered = 0;
    std::vector<double> norms, ages;
    unsigned count[2]{};
    uint64_t missed = 0;
    std::vector<double> delays;
    for (const auto& node : nodes) {
        const auto& c = node.stats;
        const auto& off = *c.off;
        double on = m.span();
        for (const auto& o : off) on -= m.overlap(o.first, o.second);
        if (on > 0) {
            sum[!off.empty()] += c.poweredArea / on / node.config.period;
            ++count[!off.empty()];
            ageSum += c.poweredArea / on;
            raw += c.rawArea / on / node.config.period;
            over += c.overTwo / on;
            ages.push_back(c.poweredArea / on);
            norms.push_back(c.poweredArea / on / node.config.period);
            delivered += c.distinct;
        }
        silence = std::max(silence, c.longestSilence);
        wait = std::max(wait, c.longestWait);
        for (size_t k = 0; k < off.size(); ++k) {
            if (!m.contains(off[k].second)) continue;
            const double until = k + 1 < off.size() ? std::min(m.end, off[k + 1].first) : m.end;
            missed += c.back[k] < 0;
            delays.push_back((c.back[k] < 0 ? until : c.back[k]) - off[k].second);
        }
    }
    std::sort(delays.begin(), delays.end());
    double total = 0;
    for (double d : delays) total += d;
    const bool any = !delays.empty();
    Row row(file);
    row.put(kEvidence).ratio(sum[0] + sum[1], count[0] + count[1]).ratio(sum[0], count[0]).ratio(sum[1], count[1])
        .ratio(total, delays.size()).put(any ? delays[size_t(0.95 * (delays.size() - 1) + 0.5)] : 0, any)
        .put(any ? delays.back() : 0, any).put(delays.size()).put(missed).put(wait)
        .ratio(totals.polledAbsent, totals.polled).ratio(totals.liveSilent, totals.liveDecisions);
    if (detail) {
        std::sort(norms.begin(), norms.end());
        std::sort(ages.begin(), ages.end());
        const auto high = [](const std::vector<double>& v) { return v[size_t(0.95 * (v.size() - 1) + 0.5)]; };
        // Mean over the power-on events (within one hour) of the time until the last Client has delivered.
        std::map<int64_t, double> events;
        for (const auto& node : nodes) {
            const auto& c = node.stats;
            const auto& off = *c.off;
            for (size_t k = 0; k < off.size(); ++k) {
                if (!m.contains(off[k].second)) continue;
                const double until = k + 1 < off.size() ? std::min(m.end, off[k + 1].first) : m.end;
                auto& last = events[int64_t(off[k].second / kSecondsPerHour)];
                last = std::max(last, (c.back[k] < 0 ? until : c.back[k]) - off[k].second);
            }
        }
        double last = 0;
        for (const auto& event : events) last += event.second;
        row.ratio(ageSum, ages.size()).put(norms.back()).put(high(norms)).put(ages.back()).put(high(ages)).put(silence)
            .ratio(last, events.size()).put(delivered).ratio(raw, ages.size()).ratio(over, ages.size());
    }
    row.finish();
}

struct Jain {
    double sum = 0, squareSum = 0;
    unsigned n = 0;
    void add(double value) { sum += value; squareSum += value * value; ++n; }
    double index() const { return squareSum > 0 ? std::min(1.0, sum * sum / (n * squareSum)) : 1; }
};

template <typename Nodes>
void writeReports(const Scenario& s, const SfPolicy& sf, const AccessPolicy& access, uint64_t seed,
                  const Measure& m, Nodes& nodes, RunStats& totals, size_t stateBytes, double wall,
                  bool feasible, CsvFile& run, CsvFile& clients) {
    const bool scheduled = access.id != Access::ALOHA;
    const double n = s.clients, hours = m.hours();
    uint64_t generated = 0, offeredBytes = 0, delivered = 0, goodBytes = 0, misses = 0, starved = 0, changes = 0;
    double meanAge = 0, meanNorm = 0, ageMax = 0, over = 0, tx = 0, txMax = 0;
    Jain deliveryFairness, ageFairness;
    Moments first, settle, peak;
    for (uint16_t p = 0; p < s.clients; ++p) {
        const auto& c = nodes[p].config;
        auto& stats = nodes[p].stats;
        stats.advance(m, m.end, c.deadline);
        const auto age = stats.area / m.span();
        const auto norm = age / c.period;
        generated += stats.generated;
        offeredBytes += stats.offeredBytes;
        delivered += stats.distinct;
        goodBytes += stats.deliveredBytes;
        misses += stats.generated - stats.onTime;
        changes += stats.sfChanges;
        meanAge += age / n;
        meanNorm += norm / n;
        peak.total += stats.peaks.total;
        peak.count += stats.peaks.count;
        ageMax = std::max(ageMax, stats.ageMax);
        over += stats.over / m.span() / n;
        if (stats.generated) deliveryFairness.add(double(stats.distinct) / stats.generated);
        ageFairness.add(norm);
        starved += stats.starved(m, c.period);
        if (stats.first >= 0) {
            first.add(stats.first);
            if (sf.adaptive) settle.add(stats.lastSfChange);
        }
        tx += stats.txSeconds;
        txMax = std::max(txMax, stats.txSeconds);
        const auto deadlineMisses = stats.generated - stats.onTime;
        Row(clients).put(seed).put(sf.name).put(access.name).put(registeredId(p, kGateway)).put(c.period)
            .put(c.deadline).put(unsigned(stats.finalSf)).put(stats.generated).put(stats.distinct)
            .ratio(stats.distinct, stats.generated).put(age).put(norm).ratio(stats.peaks.total, stats.peaks.count)
            .ratio(deadlineMisses, stats.generated).put(stats.gapMax, stats.peaks.count > 1)
            .put(stats.first, stats.first >= 0).put(stats.sfChanges).put(stats.txSeconds / hours).finish();
    }
    std::sort(totals.gaps.begin(), totals.gaps.end());
    const auto quantile = [&](size_t percent) {
        return totals.gaps.empty() ? 0 : totals.gaps[(totals.gaps.size() * percent + 99) / 100 - 1];
    };
    const bool hasGaps = !totals.gaps.empty();
    const auto meanTx = tx / n;
    const auto meanRx = scheduled ? std::max(0.0, m.span() - meanTx) : 0;
    const auto energyPerHour = (s.energyTxMa * s.energyV) * (meanTx / hours) +
        (s.energyRxMa * s.energyV) * (meanRx / hours);
    Row(run).put(kEvidence).put(kEngineVersion).put(s.id).put(seed).put(sf.name).put(access.name).put(s.clients)
        .put(s.hours).put(generated).put(generated / hours).put(offeredBytes / hours)
        .put(delivered).ratio(delivered, generated).put(totals.dataTx).put(totals.dataRx).ratio(totals.dataRx, totals.dataTx)
        .put(goodBytes / hours).ratio(totals.firstRx, scheduled ? totals.grants : totals.dataTx)
        .ratio(totals.retryTx, scheduled ? delivered : 0).ratio(totals.retrySeconds, scheduled ? totals.dataSeconds : 0)
        .put(quantile(50), hasGaps).put(quantile(95), hasGaps).put(quantile(99), hasGaps).put(quantile(100), hasGaps)
        .put(meanAge).put(meanNorm).ratio(peak.total, peak.count).put(ageMax).ratio(misses, generated).put(std::min(1.0, over))
        .put(deliveryFairness.index(), deliveryFairness.n != 0).put(ageFairness.index()).put(starved)
        .ratio(first.total, first.count).put(first.high, first.count != 0).ratio(totals.recovery.total, totals.recovery.count)
        .put(totals.recovery.high, totals.recovery.count != 0).put(changes / n / hours).ratio(settle.total, settle.count)
        .put(totals.gatewayTx / hours).put(meanTx / hours).put(txMax / hours)
        .put(std::max(0.0, seconds(totals.reservedUs) - totals.usedFromReservations) / hours, scheduled)
        .put(totals.sent / hours, scheduled).put(totals.deferred / hours, scheduled).put(energyPerHour, s.energy)
        .ratio(totals.selections.total, totals.selections.count).put(totals.selections.high, scheduled)
        .put(stateBytes, scheduled).put(wall).put(feasible ? 1 : 0).finish();
}
}  // namespace experiment
