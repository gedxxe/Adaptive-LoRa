// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Lower bound on the age of any schedule (Proposition 4 of the report): an exact dynamic program over the traces of the engine.
// It uses the engine only for the sample times, the power, the link margin and the airtime rules. One DATA of 32 B, periodic samples.
#define main engineMain
#include "../engine/lora_experiment.cpp"
#undef main
#include <thread>
#include <atomic>
using namespace experiment;
namespace bfr = adaptive_lora::beacon_frame;

constexpr double P = 7.5, OFFSET = 0.16;  // Frames of wire v9. Two of them share one draw of the fading.
constexpr int SFS = 4;
struct Quad { std::vector<double> x, w; };
// Gauss-Hermite nodes for N(0,1) by Newton iteration.
Quad hermite(int n) {
    Quad q;
    for (int i = 0; i < n; ++i) {
        // Bisection on sign changes of the probabilists' polynomial is robust enough here.
        q.x.push_back(0), q.w.push_back(0);
    }
    const auto he = [&](double x, int m) { double a = 1, b = x; if (!m) return a; for (int k = 1; k < m; ++k) { const double c = x * b - k * a; a = b; b = c; } return b; };
    int found = 0;
    const double lim = std::sqrt(4.0 * n + 2), h = 1e-3;
    for (double x = -lim; x < lim && found < n; x += h)
        if (he(x, n) * he(x + h, n) <= 0) {
            double lo = x, hi = x + h;
            for (int i = 0; i < 60; ++i) { const double mid = (lo + hi) / 2; (he(lo, n) * he(mid, n) <= 0 ? hi : lo) = mid; }
            const double r = (lo + hi) / 2, d = he(r, n - 1);
            double f = 1; for (int k = 2; k <= n; ++k) f *= k;
            q.x[found] = r; q.w[found++] = f / (n * n * d * d) ;
        }
    if (found != n) throw std::runtime_error("nodes");
    double s = 0; for (double w : q.w) s += w; for (double& w : q.w) w /= s;
    return q;
}

struct ClientTrace {
    double period = 0;
    std::vector<double> samples;
    std::vector<float> margin;                          // One value for each 15 s frame, without the shadow term.
    std::vector<std::pair<double, double>> on;          // Intervals with power.
    double base = 0;
    uint8_t sf = 7;
};
struct Trace { double from, end; bool limited; double rate, burst, reserve; std::vector<ClientTrace> clients; };

Trace load(const Scenario& s, uint64_t seed) {
    const auto& sf = findPolicy(kSfPolicies, "FIXED_LINK", "sf");
    CsvFile none("/tmp", "x", kFrameHeader, false);
    Environment e(s, sf, seed, none);
    Trace t{e.measure.from, e.measure.end, s.clientRules.duty.active(), 0, 0, 0, {}};
    if (s.clientRules.dwell.active()) throw std::runtime_error("dwell rule not covered");
    if (t.limited) {
        const double longest = seconds(bfr::dataAir(s.ceiling, phy::maxDataSf)), limit = seconds(s.clientRules.duty.limitUs);
        if (!s.pacedDuty) throw std::runtime_error("needs paced_duty=1");
        t.reserve = seconds(s.txReserveUs), t.burst = longest + t.reserve, t.rate = (limit - t.burst) / seconds(s.clientRules.duty.windowUs);
    }
    t.clients.resize(s.clients);
    for (uint16_t p = 0; p < s.clients; ++p) {
        auto& c = t.clients[p];
        auto& n = e.nodes[p];
        c.period = n.config.period, c.base = n.config.startSnr, c.sf = n.config.sf;
        while (n.source.next() < t.end) c.samples.push_back(n.source.take().generatedAt);
        double on = 0;
        for (const auto& o : n.link.off()) { if (o.first > on) c.on.emplace_back(on, std::min(o.first, t.end)); on = o.second; }
        if (on < t.end) c.on.emplace_back(on, t.end);
    }
    for (uint32_t k = 0; k * kFrameSeconds < t.end; ++k) {
        e.advanceLinks(k * kFrameSeconds);
        for (uint16_t p = 0; p < s.clients; ++p)
            t.clients[p].margin.push_back(float(e.nodes[p].link.channelSnr(seed, p, k) - frameStream(seed, SHADOW, p, k).normal()));
    }
    return t;
}

// Mode 0: no loss, no blockage. 1: blockage only. 2: true link. grid: a sample leaves only from the start of the next frame.
struct Options { int mode = 2; bool grid = false; };
double air(int sf) { return seconds(bfr::dataAir(32, uint8_t(7 + sf))); }

struct Solver {
    const Trace& t; const ClientTrace& c; const Options o; const Quad& q;
    const int J;
    double tau[SFS], powered = 0, budget = 0;
    Solver(const Trace& t, const ClientTrace& c, Options o, const Quad& q) : t(t), c(c), o(o), q(q), J(c.period < 100 ? 64 : 14) {
        for (int i = 0; i < SFS; ++i) tau[i] = air(i);
        for (const auto& [on, off] : c.on) {
            powered += std::max(0.0, std::min(off, t.end) - std::max(on, t.from));
            // The bucket is empty at power-on and holds at least the reserve after a packet.
            if (t.limited && off > t.from)
                budget += std::max(0.0, (on >= t.from ? t.rate * (off - on) : std::min(t.burst, t.rate * (t.from - on)) + t.rate * (off - t.from)) - t.reserve);
        }
    }
    double open(double on, int i) const { return t.limited ? on + (tau[i] + t.reserve) / t.rate : on; }

    double value(double mu) const {
        const int Z = o.mode == 2 ? int(q.x.size()) : 1, n1 = J + 1;
        std::vector<double> U(Z * n1), N(Z * n1), base(n1), stay(n1), save(n1), gain(n1);
        double prob[SFS][64], total = 0;
        float last = 1e9f;
        const double inv = 1 / c.period;
        for (const auto& [on, off] : c.on) {
            const auto rest = [&](double x, double hi) {
                const double lo = std::max({x, on, t.from}); hi = std::min({hi, off, t.end});
                return hi > lo ? inv * (hi - lo) : 0.0;
            };
            const auto middle = [&](double lo, double hi) { return (std::max({lo, on, t.from}) + std::min({hi, off, t.end})) / 2; };
            const long first = std::max(0L, long(std::floor((on - OFFSET) / P))), end = long(std::ceil((off - OFFSET) / P));
            std::fill(U.begin(), U.end(), 0);
            long n = std::lower_bound(c.samples.begin(), c.samples.end(), off) - c.samples.begin();
            const long origin = std::lower_bound(c.samples.begin(), c.samples.end(), on) - c.samples.begin();
            for (long k = end - 1; k >= first; --k) {
                const double s0 = k * P + OFFSET, s1 = s0 + P, price = s0 < t.from ? 0 : mu;
                long before = n;
                while (before > origin && c.samples[before - 1] >= s0) --before;
                const int fresh = int(n - before);
                if (fresh > 1) throw std::runtime_error("two samples in a frame");
                const auto block = std::min<size_t>(size_t(k / 2), c.margin.size() - 1);
                const float m = o.mode == 0 || (o.mode == 1 && c.margin[block] > c.base - 20) ? 100.0f : c.margin[block];
                if (m != last) {
                    last = m;
                    for (int i = 0; i < SFS; ++i) for (int z = 0; z < Z; ++z)
                        prob[i][z] = 1 / (1 + std::exp((kDecodeThreshold[i] - m - (Z == 1 ? 0 : q.x[z])) / kDecodeWidth));
                }
                const double gNew = fresh ? c.samples[n - 1] : -1, gOld = before > origin ? c.samples[before - 1] : -1;
                const double all = rest(s0, s1), mid = middle(s0, s1);
                for (int j = 0; j < n1; ++j) base[j] = j < J && before - 1 - j >= origin ? c.samples[before - 1 - j] : on;
                double restNew[SFS], restOld[SFS]; bool okNew[SFS], okOld[SFS];
                for (int i = 0; i < SFS; ++i) {
                    const double free = open(on, i), xNew = std::max({gNew, s0, free}), xOld = std::max(s0, free);
                    okNew[i] = !o.grid && fresh && xNew < s1 && xNew + tau[i] < off;
                    okOld[i] = gOld >= 0 && xOld < s1 && xOld + tau[i] < off;
                    restNew[i] = rest(xNew + tau[i], s1), restOld[i] = rest(xOld + tau[i], s1);
                }
                for (int z = 0; z < Z; ++z) {
                    const double* u = &U[z * n1];
                    for (int j = 0; j < J; ++j) stay[j] = u[std::min(J - 1, j + fresh)];
                    stay[J] = u[J];
                    std::fill(save.begin(), save.end(), 0);
                    for (int i = 0; i < SFS; ++i) {
                        const double p = prob[i][z], fee = price * tau[i];
                        if (okNew[i]) for (int j = 0; j < n1; ++j) save[j] = std::max(save[j], p * ((gNew - base[j]) * restNew[i] + stay[j] - u[0]) - fee);
                        if (okOld[i]) for (int j = 1; j < n1; ++j) save[j] = std::max(save[j], p * ((gOld - base[j]) * restOld[i] + stay[j] - u[fresh]) - fee);
                    }
                    for (int j = 0; j < n1; ++j) N[z * n1 + j] = all * (mid - base[j]) + stay[j] - save[j];
                }
                if (k % 2 == 0 && Z > 1)                    // The start of a block of 15 s: mean over its fading.
                    for (int j = 0; j < n1; ++j) {
                        double x = 0;
                        for (int z = 0; z < Z; ++z) x += q.w[z] * N[z * n1 + j];
                        for (int z = 0; z < Z; ++z) N[z * n1 + j] = x;
                    }
                std::swap(U, N);
                n = before;
            }
            double x = 0;
            for (int z = 0; z < Z; ++z) x += (Z == 1 ? 1 : q.w[z]) * U[z * n1 + J];
            total += x;
        }
        return total;
    }
    // Weak duality: every price gives a valid bound. The best one is searched only where the limit can bind.
    double bound(double& at) const {
        const auto f = [&](double mu) { return (value(mu) - mu * budget) / powered; };
        double best = f(at);
        if (!t.limited || o.mode < 2 || o.grid || c.period > 600) return best;
        const auto test = [&](double mu) { const double x = f(mu); if (x > best) best = x, at = mu; return x; };
        if (c.sf < 9) { for (double mu : {3.0, 10.0}) test(mu); return best; }
        for (double mu : {3.0, 10.0, 30.0, 90.0}) test(mu);
        double a = std::log(std::max(at, 1.0) / 3), b = std::log(std::max(at, 1.0) * 3);
        for (int i = 0; i < 5; ++i) {
            const double x = a + (b - a) / 3, y = b - (b - a) / 3;
            if (test(std::exp(x)) > test(std::exp(y))) b = y; else a = x;
        }
        return best;
    }
};

// No Beacon, no collision, result known at once, newest sample in each frame, lowest SF with 3 dB. Same draws as the engine for the fading.
double greedy(const Scenario& s, const Trace& t, const ClientTrace& c, uint64_t seed, uint16_t p) {
    double area = 0, powered = 0;
    const int sf = c.sf - 7;
    for (const auto& [on, off] : c.on) {
        double base = on, at = on, level = 0, since = on, waiting = -1;
        const auto to = [&](double x) { const double lo = std::max(at, t.from), hi = std::min(x, t.end); if (hi > lo) area += ((lo + hi) / 2 - base) * (hi - lo); at = std::max(at, x); };
        long next = std::lower_bound(c.samples.begin(), c.samples.end(), on) - c.samples.begin();
        for (long k = std::max(0L, long(std::floor((on - OFFSET) / P))); k * P + OFFSET < off; ++k) {
            const double s0 = k * P + OFFSET, s1 = s0 + P;
            double x = std::max(s0, on);
            while (next < long(c.samples.size()) && c.samples[next] < std::min(s1, off)) waiting = c.samples[next++], x = std::max(x, waiting);
            if (waiting < 0 || x + air(sf) >= off || size_t(k / 2) >= c.margin.size()) continue;
            if (t.limited) {
                level = std::min(t.burst, level + t.rate * (x - since)), since = x;
                if (level < air(sf) + t.reserve) continue;
                level -= air(sf);
            }
            const double snr = c.margin[k / 2] + frameStream(seed, SHADOW, p, uint32_t(k / 2)).normal();
            if (!heard(s, seed, uint32_t(k), p, DATA_RX, uint8_t(7 + sf), snr)) continue;
            to(x + air(sf));
            base = std::max(base, waiting), waiting = -1;
        }
        to(off);
        powered += std::max(0.0, std::min(off, t.end) - std::max(on, t.from));
    }
    return area / powered / c.period;
}

int main(int argc, char** argv) {
    // SCENARIO SEED JOBS NODES [verbose] -> no loss, blockage, bound, bound with a 7.5 s grid, greedy.
    const auto s = parseScenario(argv[1]);
    // The recursion uses the plain reception curve.
    if (s.thresholdShiftDb != 0 || s.lengthLoss || s.dataLoss > 0 || s.decodeWidthDb != kDecodeWidth) throw std::runtime_error("reception curve not covered");
    const uint64_t seed = std::strtoull(argv[2], nullptr, 10);
    const auto q = hermite(std::atoi(argv[4]));
    const auto t = load(s, seed);
    std::vector<std::array<double, 6>> out(t.clients.size());
    std::atomic<size_t> next{0};
    std::vector<std::thread> pool;
    for (int j = 0; j < std::atoi(argv[3]); ++j) pool.emplace_back([&] {
        for (size_t p; (p = next++) < t.clients.size();) {
            double zero = 0, mu = 0;
            const auto run = [&](Options o, double& at) { return Solver(t, t.clients[p], o, q).bound(at); };
            out[p][0] = run({0, false}, zero), out[p][1] = run({1, false}, zero), out[p][2] = run({2, false}, mu), out[p][5] = mu;
            out[p][3] = run({2, true}, mu), out[p][4] = greedy(s, t, t.clients[p], seed, uint16_t(p));
        }
    });
    for (auto& x : pool) x.join();
    std::array<double, 5> sum{};
    unsigned count = 0;
    for (size_t p = 0; p < out.size(); ++p) {
        if (!(Solver(t, t.clients[p], {}, q).powered > 0)) continue;
        ++count;
        for (int i = 0; i < 5; ++i) sum[i] += out[p][i];
        if (argc > 5) std::fprintf(stderr, "%zu T=%.0f SF%d %.4f %.4f %.4f %.4f %.4f price %.1f\n", p, t.clients[p].period, t.clients[p].sf, out[p][0], out[p][1], out[p][2], out[p][3], out[p][4], out[p][5]);
    }
    std::printf("%llu", (unsigned long long)seed);
    for (double x : sum) std::printf(" %.6f", x / count);
    std::printf("\n");
}
