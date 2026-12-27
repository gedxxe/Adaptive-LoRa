// SPDX-License-Identifier: GPL-3.0-only
#include "airtime_accountant.h"

namespace adaptive_lora {
uint64_t AirtimeAccountant::Rule::sum(uint64_t atUs) const {
    const uint64_t now = atUs / bucketUs;
    uint64_t total = 0;
    for (unsigned i = 0; i < kSlots; ++i)
        if (valid[i] && index[i] <= now && now - index[i] < kSlots) total += used[i];
    return total;
}

void AirtimeAccountant::Rule::add(uint64_t atUs, uint64_t amount) {
    const uint64_t bucket = atUs / bucketUs;
    const unsigned slot = static_cast<unsigned>(bucket % kSlots);
    if (!valid[slot] || index[slot] != bucket) {
        valid[slot] = true;
        index[slot] = bucket;
        used[slot] = 0;
    }
    used[slot] += amount;
}

uint64_t AirtimeAccountant::Rule::creditAt(uint64_t nowUs) const {
    if (nowUs <= creditAtUs) return credit;
    const auto maxCredit = burstUs * refillWindowUs;
    const auto room = maxCredit - credit;
    const auto refill = limitUs - burstUs;
    const auto elapsed = nowUs - creditAtUs;
    // Test for saturation before multiplying. Below saturation the product
    // cannot exceed the representable capacity checked in configure().
    if (elapsed > room / refill) return maxCredit;
    return credit + elapsed * refill;
}

void AirtimeAccountant::Rule::giveBack(uint32_t airUs) {
    if (refillWindowUs) credit += uint64_t(airUs) * refillWindowUs;
}

void AirtimeAccountant::configure(const regulatory::AccessRules& rules, uint64_t bootUs, uint32_t burstUs) {
    *this = AirtimeAccountant{};
    const regulatory::AccessRule source[2] = {rules.duty, rules.dwell};
    for (unsigned i = 0; i < 2; ++i) {
        auto& rule = rules_[i];
        rule.active = source[i].active();
        if (!rule.active) continue;
        rule.windowUs = source[i].windowUs;
        rule.limitUs = source[i].limitUs;
        rule.bucketUs = regulatory::airtimeBucketUs(rule.windowUs);
        // Leave out the short dwell rules. Their established worst-case
        // boot hold is small, and the packet reserve can exceed the limit.
        constexpr uint64_t kShortWindowUs = 60000000;
        if (rule.windowUs > kShortWindowUs && burstUs && burstUs < rule.limitUs) {
            // Allow a local clock to run 100 ppm fast. Round the added
            // interval up and carry fractional credit without drift.
            const auto margin = 1 + (rule.windowUs - 1) / 10000;
            if (margin <= UINT64_MAX - rule.windowUs && rule.windowUs + margin <= UINT64_MAX / burstUs) {
                rule.burstUs = burstUs;
                rule.refillWindowUs = rule.windowUs + margin;
                rule.creditAtUs = bootUs;
                continue;
            }
        }
        rule.add(bootUs, rule.limitUs);
    }
}

uint64_t AirtimeAccountant::usedUs(unsigned rule, uint64_t nowUs) const {
    if (rule >= 2 || !rules_[rule].active) return 0;
    const auto& entry = rules_[rule];
    const uint64_t now = nowUs / entry.bucketUs;
    const uint64_t end = pendingEndUs_ / entry.bucketUs;
    const uint64_t pending = (end >= now || now - end < kSlots) ? pendingAirUs_ : 0;
    return entry.sum(nowUs) + pending;
}

uint64_t AirtimeAccountant::availableUs(uint64_t nowUs) const {
    uint64_t available = UINT64_MAX;
    for (unsigned i = 0; i < 2; ++i) {
        const auto& rule = rules_[i];
        if (!rule.active) continue;
        if (rule.refillWindowUs) {
            available = std::min(available, rule.creditAt(nowUs) / rule.refillWindowUs);
        } else {
            const auto used = usedUs(i, nowUs);
            available = std::min(available, used >= rule.limitUs ? 0 : rule.limitUs - used);
        }
    }
    return available;
}

bool AirtimeAccountant::admit(uint64_t nowUs, uint32_t airUs) {
    // Keep every earlier charge that could count at any point in the packet.
    if (limited() && ((pendingAirUs_ && pendingEndUs_ > nowUs) || airUs > availableUs(nowUs))) {
        ++totals_.refused;
        return false;
    }
    if (pendingAirUs_) complete(pendingEndUs_);
    pendingEndUs_ = nowUs + airUs;
    pendingAirUs_ = airUs;
    for (auto& rule : rules_) {
        if (!rule.refillWindowUs) continue;
        rule.credit = rule.creditAt(nowUs) - uint64_t(airUs) * rule.refillWindowUs;
        rule.creditAtUs = std::max(rule.creditAtUs, nowUs);
    }
    totals_.txUs += airUs;
    ++totals_.transmissions;
    return true;
}

void AirtimeAccountant::refund() {
    if (!pendingAirUs_) return;
    for (auto& rule : rules_) rule.giveBack(pendingAirUs_);
    totals_.txUs -= pendingAirUs_;
    pendingAirUs_ = 0;
    --totals_.transmissions;
}

void AirtimeAccountant::deferCompletion(uint64_t endUs) {
    if (endUs > pendingEndUs_) pendingEndUs_ = endUs;
}

void AirtimeAccountant::settle(uint64_t endUs, uint32_t airUs) {
    if (airUs < pendingAirUs_) {
        for (auto& rule : rules_) rule.giveBack(pendingAirUs_ - airUs);
        totals_.txUs -= pendingAirUs_ - airUs;
        pendingAirUs_ = airUs;
    }
    complete(endUs);
}

void AirtimeAccountant::complete(uint64_t endUs) {
    for (auto& rule : rules_)
        if (rule.active) rule.add(endUs, pendingAirUs_);
    pendingAirUs_ = 0;
}

bool AirtimeAccountant::reserveFrame(uint64_t nowUs, uint64_t txUs, uint64_t calendarUs, uint32_t headroomUs) {
    const auto available = availableUs(nowUs);
    // This check is advisory. Every packet still needs independent admission.
    if (limited() && !regulatory::frameAdmissionFits(available, txUs, headroomUs)) {
        ++totals_.framesDeferred;
        return false;
    }
    totals_.reservedTxUs += txUs;
    totals_.calendarUs += calendarUs;
    return true;
}
}  // namespace adaptive_lora
