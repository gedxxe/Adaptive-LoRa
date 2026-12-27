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
    // The path without a power loss since the last Request: P(sample waits) and
    // the expected number of silent polls that met it, as mass on that state.
    float waitingOn = 0.5f, missed = 0;
    float samples = 0, span = 0;           // Report rate: samples counted, frames.
    float answered = 0, asked = 0;         // Request link: answers, polls with a waiting sample.
    float delivered = 0, requests = 0;     // DATA link.
    uint32_t boot = 0, bootFrame = 0, heard = 0, lastPoll = 0, doubt = 0;
    uint32_t serialFrame = 0;
    uint16_t serial = 0;
    bool counted = false;

    float rate() const { return std::max(1e-5f, (samples + 0.5f) / (span + 2.0f)); }
    float link() const { return std::min(0.98f, (answered + 1.8f) / (asked + 2.0f)); }
    float data() const { return (delivered + 1.8f) / (requests + 2.0f); }

    struct Branch { float mass, waiting, up; };  // Stayed on, or came back since the last poll.
    struct Forecast { Branch stay, back; float on; };

    Forecast forecast(uint32_t frame, const FilterParams& p) const {
        const float g = float(frame - lastPoll), a = 1 / p.meanUp, b = 1 / p.meanDown;
        const float s = b / (a + b), all = s + (on - s) * std::exp(-(a + b) * g), stay = on * std::exp(-a * g);
        const float v = std::min(g, p.meanUp), x = rate() * v;
        const float fresh = x < 1e-2f ? x / 2 : 1 + std::expm1(-x) / x;
        return {{stay, waiting - (1 - waiting) * std::expm1(-rate() * g), up + g}, {std::max(0.0f, all - stay), fresh, v}, all};
    }

    // With `replies` a powered Client answers every poll that it hears, also without a
    // sample; `empty` marks such an answer.
    void poll(uint32_t frame, uint32_t bootSeen, const FilterParams& p, bool replies = false, bool empty = false) {
        const auto f = forecast(frame, p);
        const float g = float(frame - lastPoll), q = link();
        waitingOn -= (1 - waitingOn) * std::expm1(-rate() * g);
        lastPoll = frame;
        const float asks = replies ? 1 : waitingOn;  // Share of the powered states that answer.
        if (bootSeen) {
            const bool same = boot == bootSeen;
            if (same) {
                // The sample of this Request waited since an unknown poll: the
                // expected count over all arrival times that end in this answer.
                const float met = missed / std::max(1e-6f, asks) + 1;
                const float keep = std::exp(-met / p.forget);
                answered = answered * keep + 1;
                asked = asked * keep + met;
            } else {
                bootFrame = frame - uint32_t(boot ? std::min(g, f.back.up) / 2 : 0);
                counted = false;
            }
            boot = bootSeen;
            heard = frame;
            doubt = 0;
            on = 1;
            waiting = waitingOn = empty ? 0 : 1;
            up = float(frame - bootFrame);
            missed = 0;
            if (empty) return;
            const float keep = 1 - 1 / p.forget;
            requests = requests * keep + 1;
            delivered *= keep;
            return;
        }
        if (replies) {
            missed += 1;
            const float ls = f.stay.mass * (1 - q), lb = f.back.mass * (1 - q), sum = std::max(1e-9f, ls + lb);
            waiting = (ls * f.stay.waiting + lb * f.back.waiting) / sum;
            up = (ls * f.stay.up + lb * f.back.up / 2) / sum;
            on = sum / (sum + 1 - f.on);
            if (!doubt && on < 0.5f) doubt = frame;
            return;
        }
        const float silent = 1 - waitingOn * q;
        missed = (missed + waitingOn) * (1 - q) / silent;
        waitingOn *= (1 - q) / silent;
        const float ls = f.stay.mass * (1 - q * f.stay.waiting), lb = f.back.mass * (1 - q * f.back.waiting);
        const float sum = std::max(1e-9f, ls + lb);
        waiting = (f.stay.mass * f.stay.waiting + f.back.mass * f.back.waiting) * (1 - q) / sum;
        up = (ls * f.stay.up + lb * f.back.up / 2) / sum;
        on = sum / (sum + 1 - f.on);
        if (!doubt && on < 0.5f) doubt = frame;
    }

    void delivery(uint32_t frame, uint16_t number, const FilterParams& p) {
        delivered = std::min(requests, delivered + 1);
        waiting = waitingOn = missed = 0;
        if (counted) {
            const uint16_t more = uint16_t(number - serial);
            if (!more || more >= 32768) return;  // A repeated or older record tells nothing new.
            const float keep = std::exp(-float(more) / p.forget);
            samples = samples * keep + float(more);
            span = span * keep + float(frame - serialFrame);
        }
        counted = true;
        serial = number;
        serialFrame = frame;
    }

    // Another Client came back with a new boot ID. Its loss lies in the window
    // [otherHeard, otherDoubt], the loss of this one in [heard, doubt]. One
    // common loss falls into both with probability overlap / other window, an
    // independent one into this window with probability window / meanUp.
    void supplyReturned(uint32_t otherHeard, uint32_t otherDoubt, uint32_t frame, float backFor, const FilterParams& p) {
        if (!doubt || !heard || heard >= otherDoubt || otherHeard >= doubt) return;
        const float overlap = float(std::min(doubt, otherDoubt) - std::max(heard, otherHeard));
        const float odds = p.shared / (1 - p.shared) * overlap * p.meanUp /
            (float(otherDoubt - otherHeard) * float(doubt - heard));
        const float same = odds / (1 + odds);
        const auto f = forecast(frame, p);
        const float moved = (1 - f.on) * same, total = f.on + moved;
        const float ready = -std::expm1(-rate() * backFor);
        waiting = (f.stay.mass * f.stay.waiting + f.back.mass * f.back.waiting + moved * ready) / total;
        up = (f.stay.mass * f.stay.up + f.back.mass * f.back.up / 2 + moved * backFor) / total;
        on = total;
        // The belief now holds for `frame`; the poll gap of the path without a loss goes on.
        waitingOn -= (1 - waitingOn) * std::expm1(-rate() * float(frame - lastPoll));
        lastPoll = frame;
    }

    static float freshest(float r, float g) {
        const float x = r * g;
        if (x < 1e-2f) return g / 2;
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
