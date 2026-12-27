// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// What the silence of one Client means: no power, nothing to send, or a lost
// packet. A Bayes filter with three states (off, on and empty, on with a
// waiting sample). Single precision only, as the FPU of the ESP32-S3.
//
// Three facts that a frame already carries make the states separable:
//  - the record sequence counts every sample, so its difference between two
//    deliveries gives the report rate without the losses,
//  - the boot ID of the next Request tells afterwards whether the silent polls
//    before it met a powered Client; only then they count for the link,
//  - a new boot ID also dates the return of the Clients on the same supply.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace experiment {
struct FilterParams {
    float meanUp = 2880, meanDown = 2880;  // Frames (12 h): prior of the power process.
    float shared = 0.1f;                   // Prior probability that two Clients share a supply.
    float forget = 16;                     // Effective number of observations kept.
};

struct ClientFilter {
    float on = 0.5f;       // P(powered) after the last poll.
    float waiting = 0.5f;  // P(sample waits | powered).
    float up = 0;          // Mean time since power-on given powered, frames.
    float waitingOn = 0.5f, exposure = 0;  // The same on the path without a power loss, and its open exposure.
    float samples = 0, span = 0;           // Report rate: samples counted, frames.
    float answered = 0, asked = 0;         // Request link: answers, polls with a waiting sample.
    float delivered = 0, requests = 0;     // DATA link.
    uint32_t boot = 0, bootFrame = 0, heard = 0, lastPoll = 0, doubt = 0;
    uint32_t serialFrame = 0;
    uint16_t serial = 0;
    bool counted = false;

    float rate() const { return std::max(1e-5f, (samples + 0.5f) / (span + 2.0f)); }
    float link() const { return (answered + 1.8f) / (asked + 2.0f); }
    float data() const { return (delivered + 1.8f) / (requests + 2.0f); }

    struct Branch { float mass, waiting, up; };  // Stayed on, or came back since the last poll.
    struct Forecast { Branch stay, back; float on; };

    Forecast forecast(uint32_t frame, const FilterParams& p) const {
        const float g = float(frame - lastPoll), a = 1 / p.meanUp, b = 1 / p.meanDown;
        const float s = b / (a + b), all = s + (on - s) * std::exp(-(a + b) * g), stay = on * std::exp(-a * g);
        const float v = std::min(g, p.meanUp), x = rate() * v;
        const float fresh = x < 1e-3f ? x / 2 : 1 - (1 - std::exp(-x)) / x;
        return {{stay, 1 - (1 - waiting) * std::exp(-rate() * g), up + g}, {std::max(0.0f, all - stay), fresh, v}, all};
    }

    void poll(uint32_t frame, uint32_t bootSeen, const FilterParams& p) {
        const auto f = forecast(frame, p);
        const float g = float(frame - lastPoll), q = link();
        waitingOn = 1 - (1 - waitingOn) * std::exp(-rate() * g);
        lastPoll = frame;
        if (bootSeen) {
            const bool same = boot == bootSeen;
            if (same) {
                const float keep = std::exp(-(exposure + 1) / p.forget);
                answered = answered * keep + 1;
                asked = asked * keep + exposure + 1;
            } else {
                bootFrame = frame - uint32_t(boot ? std::min(g, f.back.up) / 2 : 0);
                counted = false;
            }
            boot = bootSeen;
            heard = frame;
            doubt = 0;
            on = waiting = waitingOn = 1;
            up = float(frame - bootFrame);
            exposure = 0;
            const float keep = 1 - 1 / p.forget;
            requests = requests * keep + 1;
            delivered *= keep;
            return;
        }
        const float still = waitingOn * (1 - q) / (1 - waitingOn * q);
        exposure += still;
        waitingOn = still;
        const float ls = f.stay.mass * (1 - q * f.stay.waiting), lb = f.back.mass * (1 - q * f.back.waiting);
        const float sum = std::max(1e-9f, ls + lb);
        waiting = (f.stay.mass * f.stay.waiting + f.back.mass * f.back.waiting) * (1 - q) / sum;
        up = (ls * f.stay.up + lb * f.back.up / 2) / sum;
        on = sum / (sum + 1 - f.on);
        if (!doubt && on < 0.5f) doubt = frame;
    }

    void delivery(uint32_t frame, uint16_t number, const FilterParams& p) {
        delivered = std::min(requests, delivered + 1);
        waiting = waitingOn = 0;
        if (counted) {
            const float more = float(uint16_t(number - serial));
            if (more > 0 && more < 32768) {
                const float keep = std::exp(-more / p.forget);
                samples = samples * keep + more;
                span = span * keep + float(frame - serialFrame);
            }
        }
        counted = true;
        serial = number;
        serialFrame = frame;
    }

    // `other` came back with a new boot ID at `frame`. Both were lost in the
    // windows [heard, doubt]. The joint window is wide or narrow: a chance
    // meeting of two independent losses has probability joint / meanUp.
    void supplyReturned(uint32_t otherHeard, uint32_t otherDoubt, uint32_t frame, float backFor, const FilterParams& p) {
        if (!doubt || !heard || !otherDoubt || heard > otherDoubt || otherHeard > doubt) return;
        const float joint = float(std::max(doubt, otherDoubt) - std::min(heard, otherHeard));
        const float chance = std::min(1.0f, joint / p.meanUp);
        const float same = p.shared / (p.shared + (1 - p.shared) * chance);
        const auto f = forecast(frame, p);
        const float moved = (1 - f.on) * same, total = f.on + moved;
        const float ready = 1 - std::exp(-rate() * backFor);
        waiting = (f.stay.mass * f.stay.waiting + f.back.mass * f.back.waiting + moved * ready) / total;
        up = (f.stay.mass * f.stay.up + f.back.mass * f.back.up / 2 + moved * backFor) / total;
        on = total;
        // The belief now holds for `frame`; the poll gap of the path without a loss goes on.
        waitingOn = 1 - (1 - waitingOn) * std::exp(-rate() * float(frame - lastPoll));
        lastPoll = frame;
    }

    static float freshest(float r, float g) {
        const float x = r * g;
        if (x < 1e-3f) return g / 2;
        const float e = std::exp(-x);
        return std::max(0.0f, 1 / r - g * e / (1 - e));
    }

    // Expected decrease of rate * age^2 by one poll. The age of a Client counts from its power-on.
    float index(uint32_t frame, float age, const FilterParams& p) const {
        const auto f = forecast(frame, p);
        const float r = rate();
        const auto part = [&](const Branch& b, float x) {
            const float w = freshest(r, x);
            return b.mass * b.waiting * std::max(0.0f, x * x - w * w);
        };
        return r * link() * data() * (part(f.stay, std::min(age, f.stay.up)) + part(f.back, std::min(age, f.back.up * 0.577f)));
    }
};
}  // namespace experiment
