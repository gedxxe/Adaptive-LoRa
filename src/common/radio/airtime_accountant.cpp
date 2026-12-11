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

void AirtimeAccountant::Rule::remove(uint64_t atUs, uint64_t amount) {
    const uint64_t bucket = atUs / bucketUs;
    const unsigned slot = static_cast<unsigned>(bucket % kSlots);
    if (valid[slot] && index[slot] == bucket) used[slot] -= amount < used[slot] ? amount : used[slot];
}

void AirtimeAccountant::configure(const regulatory::AccessRules& rules, uint64_t bootUs) {
    *this = AirtimeAccountant{};
    const regulatory::AccessRule source[2] = {rules.duty, rules.dwell};
    for (unsigned i = 0; i < 2; ++i) {
        auto& rule = rules_[i];
        rule.active = source[i].active();
        if (!rule.active) continue;
        rule.windowUs = source[i].windowUs;
        rule.limitUs = source[i].limitUs;
        rule.bucketUs = (rule.windowUs + kBucketsPerWindow - 1) / kBucketsPerWindow;
        // Conservative restart: the whole budget may have been used just before boot.
        rule.add(bootUs, rule.limitUs);
    }
}

uint64_t AirtimeAccountant::usedUs(unsigned rule, uint64_t nowUs) const {
    return rule < 2 && rules_[rule].active ? rules_[rule].sum(nowUs) : 0;
}

uint64_t AirtimeAccountant::availableUs(uint64_t nowUs) const {
    uint64_t available = UINT64_MAX;
    for (const auto& rule : rules_) {
        if (!rule.active) continue;
        const uint64_t used = rule.sum(nowUs);
        const uint64_t left = used >= rule.limitUs ? 0 : rule.limitUs - used;
        if (left < available) available = left;
    }
    return available;
}

bool AirtimeAccountant::admit(uint64_t nowUs, uint32_t airUs) {
    const uint64_t end = nowUs + airUs;
    for (const auto& rule : rules_) {
        // Keep the earlier charges that could count at any point in the
        // packet, including the full boot charge if it is still in scope.
        if (rule.active && (airUs > rule.limitUs || rule.sum(nowUs) + airUs > rule.limitUs)) {
            ++totals_.refused;
            return false;
        }
    }
    for (auto& rule : rules_)
        if (rule.active) rule.add(end, airUs);
    totals_.txUs += airUs;
    ++totals_.transmissions;
    return true;
}

void AirtimeAccountant::refund(uint64_t endUs, uint32_t airUs) {
    for (auto& rule : rules_)
        if (rule.active) rule.remove(endUs, airUs);
    totals_.txUs -= airUs < totals_.txUs ? airUs : totals_.txUs;
    if (totals_.transmissions) --totals_.transmissions;
}

void AirtimeAccountant::complete(uint64_t estimatedEndUs, uint64_t endUs, uint32_t airUs, uint32_t extraUs) {
    for (auto& rule : rules_) {
        if (!rule.active) continue;
        rule.remove(estimatedEndUs, airUs);
        rule.add(endUs, uint64_t(airUs) + extraUs);
    }
    totals_.txUs += extraUs;
}

bool AirtimeAccountant::reserveFrame(uint64_t nowUs, uint64_t txUs, uint64_t calendarUs) {
    // Charges only leave the window as time passes, so the budget left now
    // is the least the frame can find at any of its transmissions.
    if (availableUs(nowUs) < txUs) {
        ++totals_.framesDeferred;
        return false;
    }
    totals_.reservedTxUs += txUs;
    totals_.calendarUs += calendarUs;
    return true;
}
}  // namespace adaptive_lora
