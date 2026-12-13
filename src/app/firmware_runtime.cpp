// SPDX-License-Identifier: GPL-3.0-only
#include "firmware_runtime.h"
#include "board_profile.h"
#include "common/config/rf_compliance.h"
#if !defined(ADAPTIVE_LORA_NATIVE_TEST)
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif
#include <Arduino.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <cstdio>
#include <cinttypes>

namespace adaptive_lora {
namespace {
#if defined(ADAPTIVE_LORA_FIXED_SF_COMPARISON)
constexpr bool adaptDataSf = false;  // Matched comparison: every DATA grant at SF7.
#else
constexpr bool adaptDataSf = true;
#endif
constexpr const char* profile = "secure";
constexpr uint32_t kClientDisplayStartupUs = 400000;
}
void FirmwareRuntime::showConfig(const DeviceConfig& c, const char* scope, const char* validity, uint16_t storedSchema) {
    char stored[8] = "N/A";
    if (storedSchema) std::snprintf(stored, sizeof(stored), "%u", unsigned(storedSchema));
    char line[384];
    std::snprintf(line, sizeof(line),
        "event=CONFIG,scope=%s,role=%s,network_id=%u,node_id=%u,gateway_id=%u,schema=%u,validity=%s,hello_interval_ms=%" PRIu32
        ",frequency_khz=%" PRIu32 ",tx_power_dbm=%d,payload_ceiling_bytes=%u,workload=%s,stored_schema=%s",
        scope, roleName(c.role), c.networkId, c.nodeId, c.gatewayId, c.schema, validity, c.helloIntervalMs,
        c.rf.frequencyKhz, int(c.rf.txPowerDbm), unsigned(c.payloadCeiling), workloadName(c.workload), stored);
    log_.text(line);
}
void FirmwareRuntime::showRfProfile(const DeviceConfig& c) {
    const auto* profile = regulatory::find(c.site.profile);
    const bool gateway = c.role == DeviceRole::GATEWAY;
    const char* reason = c.site.profile == regulatory::ProfileId::NONE ? kRfProfileMissing :
        checkRfCompliance(c.site, c.rf, gateway);
    char line[kLogLineBytes];
    std::snprintf(line, sizeof(line),
        "event=RF_PROFILE,profile=%s,revision=%u,table_version=%u,evidence=%s,antenna_gain_ddbi=%d"
        ",feeder_loss_ddb=%u,band_filter=%u,eirp_ddbm=%d,eirp_limit_ddbm=%d,duty_ppm=%" PRIu32
        ",duty_window_s=%" PRIu32 ",tx_allowed=%u,reason=%s",
        regionalProfileName(c.site.profile), unsigned(c.site.revision), unsigned(regulatory::kTableVersion),
        profile ? (profile->evidence == regulatory::Evidence::VERIFIED ? "verified" : "not_verified") : "none",
        int(c.site.antennaGainDdbi), unsigned(c.site.feederLossDdb), unsigned(c.site.bandFilter),
        int(eirpDdbm(c.site, c.rf)), profile ? int(regulatory::eirpLimit(*profile, gateway)) : 0,
        profile ? regulatory::dutyPpm(*profile, gateway) : 0u, profile ? profile->dutyWindowS : 0u,
        unsigned(!loadError_ && radio_.healthy()),
        reason ? reason : loadError_ ? loadError_ : radioDeferred_ ? "restart_hold" : radio_.healthy() ? "ok" : "radio_fault");
    log_.text(line);
}
void FirmwareRuntime::showAirtime() {
    const auto& airtime = radio_.airtime();
    const auto& totals = airtime.totals();
    const auto now = static_cast<uint64_t>(esp_timer_get_time());
    const auto available = airtime.availableUs(now);
    char availableText[24] = "unlimited";
    if (airtime.limited()) std::snprintf(availableText, sizeof(availableText), "%" PRIu64, available);
    char line[kLogLineBytes];
    // Actual transmit time is charged per packet; reserved time is the
    // worst case of the admitted frames; calendar time is how long they ran.
    std::snprintf(line, sizeof(line),
        "event=AIRTIME,limited=%u,tx_us=%" PRIu64 ",transmissions=%" PRIu32 ",refused=%" PRIu32
        ",reserved_tx_us=%" PRIu64 ",calendar_us=%" PRIu64 ",frames_deferred=%" PRIu32
        ",window_used_us=%" PRIu64 ",window_limit_us=%" PRIu64 ",window_s=%" PRIu64 ",available_us=%s,airtime_wait=%u",
        unsigned(airtime.limited()), totals.txUs, totals.transmissions, totals.refused, totals.reservedTxUs,
        totals.calendarUs, totals.framesDeferred, airtime.usedUs(0, now), airtime.limitUs(0),
        airtime.windowUs(0) / 1000000u, availableText, unsigned(link_ && link_->telemetry().airtimeWaiting));
    log_.text(line);
}
void FirmwareRuntime::status() {
    if (delivery_) log_.event("DELIVERY_MODE", loadError_ || !delivery_->healthy() ? "blocked" :
                             nextDeliveryMode_ ? "draining" : delivery_->enabled() ? "on" : "off");
    const bool migrated = loadError_ && rfProfileMissing(loadError_) && store_.storedSchema();
    showConfig(loaded_, loadError_ ? (migrated ? "needs_rf_profile" : "inactive_defaults") : "loaded",
               loadError_ ? loadError_ : "valid", loadError_ && !migrated ? 0 : store_.storedSchema());
    showRfProfile(loaded_);
    char line[kLogLineBytes];
    std::snprintf(line, sizeof(line),
        "event=STATUS,mode=%s,radio=%s,chip=%s,fw=%s,protocol=%u,build_id=%s,reset_reason=%d,log_dropped=%" PRIu32
        ",profile=%s,loop_watchdog=%u",
        loadError_ ? "PROVISIONING" : radioDeferred_ ? "RESTART_HOLD" :
            (radio_.healthy() ? roleName(loaded_.role) : "RADIO_FAULT"),
        radio_.initialized() ? (radio_.healthy() ? "ready" : "fault") : "disabled",
        radio_.initialized() ? radio_.chip() : "N/A", kFirmwareVersion, unsigned(multiclient::kWireVersion), kBuildId,
        static_cast<int>(esp_reset_reason()), log_.dropped(), profile, unsigned(kLoopWatchdog));
    log_.text(line);
    const bool legacyCredentials = security_.population() && !security_.profileBound();
    std::snprintf(line, sizeof(line),
        "event=SECURE_PROFILE,schedule_version=%u,payload_pending=%u,auto_sample=%u"
        ",generation=%08" PRIx32 ",session=%" PRIu32 ",session_floor=%" PRIu32 ",profile_binding=%s%s",
        unsigned(multiclient::kScheduleVersion), unsigned(payload_.pending()),
        unsigned(syntheticWorkload()), security_.generationTag(), link_ ? link_->telemetry().session : 0u,
        security_.sessionFloor(), security_.profileBound() ? "bound" : legacyCredentials ? "legacy" : "unavailable",
        legacyCredentials ? ",warning=legacy_unbound_profile" : "");
    log_.text(line);
    // The effective radio settings: provisioned RF values, fixed modulation
    // and the board profile that bounds them.
    std::snprintf(line, sizeof(line),
        "event=RF_CONFIG,board=%s,frequency_khz=%" PRIu32 ",tx_power_dbm=%d,bandwidth_khz=%.0f,coding_rate=4/%u"
        ",preamble_symbols=%u,sync_word=0x%02X,control_sf=%u,data_sf=%u-%u,ocp_ma=%.0f,band_khz=%" PRIu32 "-%" PRIu32
        ",sf_policy=%s",
        board::name, loaded_.rf.frequencyKhz, int(loaded_.rf.txPowerDbm), phy::bandwidthKhz,
        unsigned(phy::codingRateDenominator), unsigned(phy::preambleSymbols), unsigned(phy::privateSyncWord),
        unsigned(phy::controlSf), unsigned(phy::dataSf), unsigned(phy::maxDataSf), board::txCurrentLimitMa,
        board::bandLowKhz, board::bandHighKhz, loadError_ ? "inactive" :
            loaded_.role == DeviceRole::CLIENT ? "gateway_grant" : adaptDataSf ? adrRuleName(kFirmwareAdrRule) : "FIXED_SF");
    log_.text(line);
    if (!loadError_ && loaded_.role == DeviceRole::GATEWAY) {
        std::snprintf(line, sizeof(line), "event=SCHEDULE_CONFIG,period_us=%" PRIu32
                      ",registered_count=%u,max_group=%u,payload_ceiling_bytes=%u,adr_rule=%s,adr_options=%s"
                      ",scheduler=%s"
                      ",gateway_frame_tx_us=%" PRIu32 ",client_frame_tx_us=%" PRIu32 ",frames_per_window=%" PRIu32
                      ",min_frame_spacing_us=%" PRIu64 ",client_min_frame_spacing_us=%" PRIu64,
                      multiclient::kAdaptivePeriodUs, unsigned(security_.population()),
                      unsigned(multiclient::kMaxClients), unsigned(loaded_.payloadCeiling),
                      adaptDataSf ? adrRuleName(kFirmwareAdrRule) : "FIXED_SF", adrOptionsName(),
                      multiclient::schedulerRuleName(multiclient::kFirmwareSchedulerRule),
                      feasibility_.gatewayFrameTxUs, feasibility_.clientFrameTxUs,
                      feasibility_.gatewayFramesPerWindow, feasibility_.minFrameSpacingUs,
                      feasibility_.clientMinFrameSpacingUs);
        log_.text(line);
    }
    if (radio_.initialized()) showAirtime();
    reportHealth(static_cast<uint64_t>(esp_timer_get_time()), false);
    if (!display_) return;
    if (link_) {
        const auto snapshot = link_->telemetry();
        const auto now = static_cast<uint64_t>(esp_timer_get_time());
        const auto freshness = snapshot.freshness(now);
        std::snprintf(line, sizeof(line), "event=V3_LINK_STATUS,freshness=%s,frame=%" PRIu32 ",beacon=%s",
            freshness == LinkFreshness::WAIT ? "WAIT" : freshness == LinkFreshness::ONLINE ? "ONLINE" : "STALE",
            snapshot.frame, loaded_.role == DeviceRole::CLIENT ?
                (link_->searchingForBeacon(now) ? "search" : "synced") : "n/a");
        log_.text(line);
        std::snprintf(line, sizeof(line), "event=SECURITY_TIMING,auth_drops=%" PRIu32
            ",tx_us_max=%" PRIu32 ",rx_us_max=%" PRIu32 ",late_tx=%" PRIu32,
            snapshot.authDrops, snapshot.worstCryptoTxUs, snapshot.worstCryptoRxUs, snapshot.cryptoLate);
        log_.text(line);
#if !defined(ADAPTIVE_LORA_NATIVE_TEST)
        std::snprintf(line, sizeof(line), "event=SECURITY_MEMORY,heap_free_bytes=%lu"
            ",heap_min_bytes=%lu,loop_stack_min_free_bytes=%lu",
            static_cast<unsigned long>(heap_caps_get_free_size(MALLOC_CAP_8BIT)),
            static_cast<unsigned long>(heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT)),
            static_cast<unsigned long>(uxTaskGetStackHighWaterMark(nullptr)));
        log_.text(line);
#endif
        std::snprintf(line, sizeof(line), "event=ADR_TIMING,guard_us=%" PRIu32
            ",retune_lead_us=%" PRIu32 ",retunes=%" PRIu32 ",worst_phy_ready_us=%" PRIu32
            ",acked_data_sf=%u", multiclient::kSlotGuardUs, multiclient::kRetuneLeadUs,
            snapshot.retunes, snapshot.worstPhyReadyUs, unsigned(snapshot.confirmedDataSf));
        log_.text(line);
    }
    std::snprintf(line, sizeof(line),
        "event=OLED_STATUS,result=%s,worst_i2c_us=%" PRIu32 ",worst_refresh_io_us=%" PRIu32
        ",worst_step_us=%" PRIu32 ",step_budget_us=%" PRIu32,
        display_->error() ? display_->error() : (display_->ready() ? "ready" : "starting"),
        display_->worstIoUs(), display_->worstRefreshUs(), worstDisplayStepUs_, kOledStepBudgetUs);
    log_.text(line);
}
void FirmwareRuntime::setup() {
    Serial.begin(kSerialBaud);
    loadError_ = store_.load(loaded_);
    if (!loadError_) loadError_ = security_.load(storage_, loaded_, entropy_);
    if (!loadError_) {
        // validateConfig accepted the regional profile. The network must also
        // fit its access rules, and every transmission is then accounted.
        const auto& profile = *regulatory::find(loaded_.site.profile);
        const bool gateway = loaded_.role == DeviceRole::GATEWAY;
        const auto gatewayRules = regulatory::accessRules(profile, true);
        const auto clientRules = regulatory::accessRules(profile, false);
        feasibility_ = multiclient::scheduleFeasibility(gatewayRules, clientRules, security_.population(),
                                                        loaded_.payloadCeiling);
        if (feasibility_.reason) loadError_ = feasibility_.reason;
        else radio_.configureAirtime(gateway ? gatewayRules : clientRules,
                                     static_cast<uint64_t>(esp_timer_get_time()));
    }
    if (!loadError_ && delivery_) beginDelivery();
    log_.begin(loaded_);
    console_.begin(loaded_);
    if (display_) display_->start(static_cast<uint64_t>(esp_timer_get_time()));
    log_.event("BOOT", kFirmwareVersion);
    log_.event(loadError_ ? "CONFIG_INVALID" : "CONFIG_VALID", loadError_ ? loadError_ : "loaded");
    if (loadError_) {
        log_.event("PROVISIONING", "radio_disabled");
    } else {
        // Count this reset and defer the radio after repeated abnormal resets.
        const auto bootAt = static_cast<uint64_t>(esp_timer_get_time());
        restart_.boot(static_cast<int>(esp_reset_reason()), bootAt);
        radioDeferred_ = restart_.holding(bootAt);
        if (radioDeferred_) log_.event("RESTART_HOLD", "radio_deferred");
        else startRadio();
    }
    status();
    // A stalled loop restarts the board instead of leaving the node silent.
    // Every setup step is bounded, but a radio that does not answer keeps
    // RadioLib in its detection retries for longer than the 5 s timeout, so
    // the watchdog starts here and the console stays usable (ERR-098).
    if (kLoopWatchdog) enableLoopWDT();
}
void FirmwareRuntime::startRadio() {
    const int16_t code = radio_.begin(loaded_.rf);
    log_.event("RADIO_INIT", code ? "failed" : radio_.chip(), nullptr, nullptr, code);
    if (code) return;
    link_.emplace(loaded_, radio_, log_, payload_, security_.population(),
                  loaded_.payloadCeiling, security_, adaptDataSf);
    if (delivery_ && delivery_->enabled()) link_->enableRecordDelivery();
    if (loaded_.role == DeviceRole::CLIENT && display_ && !display_->error())
        clientDisplayUntil_ = static_cast<uint64_t>(esp_timer_get_time()) + kClientDisplayStartupUs;
}
HealthInputs FirmwareRuntime::healthInputs(uint64_t now) const {
    HealthInputs in;
    in.provisioning = loadError_ != nullptr;
    in.holding = radioDeferred_;
    in.gateway = loaded_.role == DeviceRole::GATEWAY;
    in.registered = security_.population();
    in.holdRemainingUs = radioDeferred_ && restart_.holdUntil() > now ? restart_.holdUntil() - now : 0;
    in.radio = supervisor_.health();
    in.restart = &restart_;
    in.supervisor = &supervisor_;
    in.hasLink = bool(link_);
    if (link_) in.link = link_->telemetry();
    return in;
}
NodeState FirmwareRuntime::nodeState() const {
    return adaptive_lora::nodeState(healthInputs(static_cast<uint64_t>(esp_timer_get_time())));
}
// Operational recovery, kept apart from the SF policy: the restart hold,
// bounded radio restarts and the stable-run clear of the reset history.
void FirmwareRuntime::superviseRadio(uint64_t now) {
    if (loadError_ || rebootPending_) return;
    if (radioDeferred_) {
        if (restart_.holding(now)) return;
        radioDeferred_ = false;
        log_.event("RESTART_HOLD", "radio_starting");
        if (kLoopWatchdog) disableLoopWDT();  // RadioLib detection can outlast 5 s (ERR-098).
        startRadio();
        if (kLoopWatchdog) enableLoopWDT();
        return;
    }
    const bool running = bool(link_) && radio_.healthy();
    const auto in = healthInputs(now);
    if (supervisor_.review(now, running, linkSilent(in))) {
        if (kLoopWatchdog) disableLoopWDT();
        const int16_t code = radio_.begin(loaded_.rf);
        if (kLoopWatchdog) enableLoopWDT();
        const auto after = static_cast<uint64_t>(esp_timer_get_time());
        supervisor_.restarted(after, code == 0);
        log_.event("RADIO_RESTART", code ? "failed" : radioHealthName(supervisor_.health()), nullptr, nullptr, code);
        if (!code) {
            if (link_) link_->radioRestarted();
            else {
                link_.emplace(loaded_, radio_, log_, payload_, security_.population(),
                              loaded_.payloadCeiling, security_, adaptDataSf);
                if (delivery_ && delivery_->enabled()) link_->enableRecordDelivery();
            }
        }
        return;
    }
    restart_.service(now, running,
        link_ && link_->safeToRefreshDisplay(now, kHistoryWriteBudgetUs) && !radio_.irqPending());
}
void FirmwareRuntime::reportHealth(uint64_t now, bool full) {
    char line[kLogLineBytes];
    const auto in = healthInputs(now);
    if (formatHealth(line, sizeof(line), in)) log_.text(line);
    if (!full) return;  // status keeps its line count; the health command adds the rest.
    if (link_ && formatDelivery(line, sizeof(line), in.link, in.gateway)) log_.text(line);
    if (queue_ && formatQueue(line, sizeof(line), *queue_, now)) log_.text(line);
}
void FirmwareRuntime::command(ConsoleAction action) {
    switch (action) {
        case ConsoleAction::HELP: {
            log_.text("command=help|status|health|config show|config save|reboot");
            log_.text("command=config set role gateway|client");
            char line[96];
            std::snprintf(line, sizeof(line), "command=config set network-id <1..%u>", unsigned(kMaxNetworkId));
            log_.text(line);
            std::snprintf(line, sizeof(line), "command=config set node-id <1..%u>", unsigned(kMaxNodeId));
            log_.text(line);
            std::snprintf(line, sizeof(line), "command=config set gateway-id <1..%u>", unsigned(kMaxNodeId));
            log_.text(line);
            std::snprintf(line, sizeof(line), "command=config set hello-interval-ms <%" PRIu32 "..%" PRIu32 ">",
                          kMinHelloIntervalMs, kMaxHelloIntervalMs);
            log_.text(line);
            std::snprintf(line, sizeof(line), "command=config set frequency-khz <%" PRIu32 "..%" PRIu32 ">",
                          board::minFrequencyKhz, board::maxFrequencyKhz);
            log_.text(line);
            std::snprintf(line, sizeof(line), "command=config set tx-power-dbm <%d..%d>",
                          int(board::minTxPowerDbm), int(board::maxTxPowerDbm));
            log_.text(line);
            std::snprintf(line, sizeof(line), "command=config set payload-bytes <1..%u>", unsigned(multiclient::kMaxData));
            log_.text(line);
            log_.text("command=config set workload application|synthetic");
            for (const auto& profile : regulatory::kProfiles) {
                std::snprintf(line, sizeof(line), "command=config set rf-profile %s", profile.name);
                log_.text(line);
            }
            log_.text("command=config set antenna-gain-dbi <-10.0..30.0>");
            log_.text("command=config set feeder-loss-db <0.0..30.0>");
            log_.text("command=config set band-filter none|fitted");
            log_.text("command=probe (queue one synthetic report on the Client)");
            if (delivery_) log_.text("command=delivery on|off (drains queued samples, then reboots)");
            break;
        }
        case ConsoleAction::STATUS: status(); break;
        case ConsoleAction::HEALTH: reportHealth(static_cast<uint64_t>(esp_timer_get_time()), true); break;
        case ConsoleAction::DELIVERY_ON: deliveryMode(true); break;
        case ConsoleAction::DELIVERY_OFF: deliveryMode(false); break;
        case ConsoleAction::PROBE: {
            constexpr char sample[] = "Adaptive-LoRa secure link probe!";
            static_assert(sizeof(sample) - 1 == kSyntheticSampleBytes,
                          "The link probe is one synthetic sample");
            const auto result = submitPayload(reinterpret_cast<const uint8_t*>(sample), syntheticBytes());
            log_.event("SECURE_PROBE", result == SubmitResult::QUEUED ? "queued" :
                result == SubmitResult::BUSY ? "busy" : result == SubmitResult::TOO_LARGE ? "too_large" :
                result == SubmitResult::STORE_FAILED ? "store_failed" :
                result == SubmitResult::QUEUE_FULL ? "queue_full" : "inactive");
            break;
        }
        case ConsoleAction::SHOW: {
            const char* error = validateConfig(console_.staging());
            showConfig(console_.staging(), "staged", error ? error : "valid");
            break;
        }
        case ConsoleAction::SAVE: {
            // A running node keeps its installed role. Provisioning writes it offline.
            const char* error = radio_.initialized() || radioDeferred_ ? "secure_config_install_offline" : nullptr;
            const auto& staging = console_.staging();
            if (!error && !validateConfig(staging) && staging.role == DeviceRole::CLIENT &&
                !multiclient::registeredClient(staging.nodeId, staging.gatewayId, multiclient::kPopulationLimit))
                error = "client_outside_registry";
            if (!error) error = store_.save(staging);
            log_.event(error ? "CONFIG_ERROR" : "CONFIG_SAVED", error ? error : "verified_reboot_required");
            break;
        }
        case ConsoleAction::REBOOT:
            rebootPending_ = true;
            log_.event("REBOOT", "waiting_for_tx_completion");
            break;
        case ConsoleAction::UPDATED: log_.event("CONFIG_STAGED", "reboot_required_after_save"); break;
        case ConsoleAction::ERROR: log_.event("CONFIG_ERROR", console_.error()); break;
        case ConsoleAction::NONE: break;
    }
}
void FirmwareRuntime::beginDelivery() {
    if (!delivery_->begin(loaded_.networkId, loaded_.nodeId, loaded_.gatewayId, security_.generationTag())) {
        loadError_ = "delivery_store_unavailable";
        return;
    }
    if (!delivery_->enabled()) {
        if (recordSink_ || queue_) loadError_ = "delivery_adapter_requires_on";
        return;
    }
    if (loaded_.payloadCeiling <= kRecordHeaderBytes) {
        loadError_ = "delivery_payload_ceiling";
        return;
    }
    if (loaded_.role == DeviceRole::GATEWAY) {
        if (!recordSink_) {
            deliverySink_.emplace(loaded_.gatewayId, acceptRecord, this);
            recordSink_ = &*deliverySink_;
        }
        return;
    }
    if (queue_) {
        loadError_ = "delivery_queue_conflict";
        return;
    }
    QueueSettings settings;
    settings.policy = QueuePolicy::STORE_AND_FORWARD;
    settings.attemptLimit = 0;
    settings.recordHeader = true;
    settings.retainNotAdmitted = true;
    deliveryQueue_.emplace();
    if (deliveryQueue_->begin(settings, loaded_.payloadCeiling, security_.newBoot(0), delivery_,
                             static_cast<uint64_t>(esp_timer_get_time()))) queue_ = &*deliveryQueue_;
    else loadError_ = "delivery_restore_failed";
}

void FirmwareRuntime::deliveryMode(bool enabled) {
    if (!delivery_ || !delivery_->healthy() || rebootPending_) {
        log_.event("DELIVERY_CHANGE", "unavailable");
        return;
    }
    if (enabled == delivery_->enabled()) {
        nextDeliveryMode_ = {};
        log_.event("DELIVERY_CHANGE", "unchanged");
        return;
    }
    if (enabled && loaded_.payloadCeiling <= kRecordHeaderBytes) {
        log_.event("DELIVERY_CHANGE", "payload_ceiling");
        return;
    }
    if (!enabled && recordSink_ && !deliverySink_) {
        log_.event("DELIVERY_CHANGE", "detach_application_sink_first");
        return;
    }
    nextDeliveryMode_ = enabled;
    log_.event("DELIVERY_CHANGE", "draining");
}

bool FirmwareRuntime::safeToWriteDelivery() const {
    return !rebootPending_ && (!radio_.initialized() ||
        (link_ && !radio_.irqPending() && link_->idleForDelivery()));
}

size_t FirmwareRuntime::syntheticBytes() const {
    if (!deliveryQueue_) return kSyntheticSampleBytes;
    if (loaded_.payloadCeiling <= kRecordHeaderBytes) return 0;
    const size_t room = loaded_.payloadCeiling - kRecordHeaderBytes;
    return room < kSyntheticSampleBytes ? room : kSyntheticSampleBytes;
}

SubmitResult FirmwareRuntime::submitPayload(const uint8_t* bytes, size_t length) {
    if (loadError_ || (!link_ && !deliveryQueue_) || loaded_.role != DeviceRole::CLIENT || rebootPending_)
        return SubmitResult::INACTIVE;
    if (nextDeliveryMode_) return SubmitResult::BUSY;
    if (length > loaded_.payloadCeiling) return SubmitResult::TOO_LARGE;
    if (queue_) {
        const auto now = static_cast<uint64_t>(esp_timer_get_time());
        if (deliveryQueue_ && !safeToWriteDelivery()) return SubmitResult::BUSY;
        return queue_->submit(bytes, length, now);
    }
    return payload_.submit(bytes, length);
}

SinkResult FirmwareRuntime::receivePayload(void* context, const PayloadDelivery& packet) {
    auto& runtime = *static_cast<FirmwareRuntime*>(context);
    if (runtime.deliverySink_) return RecordSink::deliver(runtime.recordSink_, packet);
    if (!runtime.recordSink_ && runtime.receiver_) {
        return runtime.receiver_(runtime.receiverContext_, packet) ? SinkResult::ACCEPTED : SinkResult::REFUSED;
    }
    const auto result = runtime.recordSink_ ? RecordSink::deliver(runtime.recordSink_, packet) : SinkResult::ACCEPTED;
    if (!sinkAcknowledges(result) || result == SinkResult::DUPLICATE) return result;
    const bool logged = runtime.logPayload(packet);
    if (runtime.recordSink_) return result;  // Diagnostics cannot veto an application decision.
    return logged ? SinkResult::ACCEPTED : SinkResult::REFUSED;
}

SinkResult FirmwareRuntime::acceptRecord(void* context, const PayloadDelivery& packet) {
    auto& runtime = *static_cast<FirmwareRuntime*>(context);
    auto wireMetadata = packet;
    wireMetadata.size += kRecordHeaderBytes;  // Match the transmitted DATA length in capture tools.
    if (runtime.receiver_) {
        if (!runtime.receiver_(runtime.receiverContext_, packet)) return SinkResult::REFUSED;
        runtime.logPayload(wireMetadata);
        return SinkResult::ACCEPTED;
    }
    return runtime.logPayload(wireMetadata) ? SinkResult::ACCEPTED : SinkResult::REFUSED;
}

bool FirmwareRuntime::logPayload(const PayloadDelivery& packet) {
    char line[256];
    // The secure profile never logs payload bytes.
    const int written = std::snprintf(line, sizeof(line),
        "event=APP_PAYLOAD,source_id=%u,boot_id=%" PRIu32 ",frame_id=%" PRIu32 ",bytes=%u",
        unsigned(packet.source), packet.clientBoot, packet.frame, unsigned(packet.size));
    const auto drops = log_.dropped();
    if (written < 0 || size_t(written) >= sizeof(line)) return false;
    log_.text(line);
    return log_.dropped() == drops;
}

void FirmwareRuntime::queueSample(uint64_t now) {
    if (!syntheticWorkload() || now < nextReport_ || nextDeliveryMode_ || rebootPending_) return;
    if (deliveryQueue_ && !safeToWriteDelivery()) return;
    nextReport_ = now + uint64_t(loaded_.helloIntervalMs) * 1000;
    if (payload_.pending()) return;
    char sample[sizeof("ID=0000|SEQ=0000|MSG=HELLO WORLD")];
    static_assert(sizeof(sample) - 1 == kSyntheticSampleBytes,
                  "The synthetic sample has a fixed size");
    const int length = std::snprintf(sample, sizeof(sample), "ID=%04X|SEQ=%04X|MSG=HELLO WORLD",
        unsigned(loaded_.nodeId), unsigned(sampleSequence_));
    if (length == static_cast<int>(sizeof(sample) - 1) &&
        submitPayload(reinterpret_cast<const uint8_t*>(sample), syntheticBytes()) == SubmitResult::QUEUED)
        ++sampleSequence_;
}

void FirmwareRuntime::loop() {
    const auto event = radio_.poll(static_cast<uint64_t>(esp_timer_get_time()));
    // Radio calls may wait; apps must classify the completed event at fresh time.
    const auto appNow = static_cast<uint64_t>(esp_timer_get_time());
    if (clientDisplayUntil_) {
        if (display_->ready() || display_->error()) clientDisplayUntil_ = 0;
        else if (appNow >= clientDisplayUntil_) {
            clientDisplayUntil_ = 0;
            log_.event("OLED_BOOT", "continue_while_searching");
        }
    }
    if (link_ && !clientDisplayUntil_) {
        if (!deliveryQueue_) {
            queueSample(appNow);
            if (queue_ && loaded_.role == DeviceRole::CLIENT) queue_->pump(payload_, appNow);
            link_->update(appNow, event, !rebootPending_);
        } else {
            link_->update(appNow, event, !rebootPending_);
            if (safeToWriteDelivery()) {
                queue_->pump(payload_, static_cast<uint64_t>(esp_timer_get_time()));
                queueSample(static_cast<uint64_t>(esp_timer_get_time()));
            }
        }
    } else if (deliveryQueue_ && !loadError_) queueSample(appNow);
    if (!clientDisplayUntil_) superviseRadio(appNow);
    for (unsigned budget = 0; budget < kConsoleBytesPerLoop && Serial.available(); ++budget)
        command(console_.feed(static_cast<char>(Serial.read())));
    if (nextDeliveryMode_ && !payload_.pending() && !delivery_->depth()) rebootPending_ = true;
    if (rebootPending_ && !rebootStopped_ && !radio_.transmitting()) {
        const int16_t code = radio_.initialized() ? radio_.stop() : 0;
        log_.event(code ? "RADIO_ERROR" : "REBOOT", code ? "standby_failed_restarting" : "radio_stopped", nullptr, nullptr, code);
        if (nextDeliveryMode_) {
            const bool saved = !code && delivery_->setEnabled(*nextDeliveryMode_);
            log_.event("DELIVERY_CHANGE", saved ? "saved" : "save_failed");
        }
        rebootStopped_ = true;
        rebootAt_ = micros() + kRebootSettleUs;
    }
    log_.drain();
    if (rebootStopped_ && deadlineReached(micros(), rebootAt_)) {
        ESP.restart();
        return;
    }
    const auto displayNow = static_cast<uint64_t>(esp_timer_get_time());
    if (safeToRefreshDisplay(displayNow)) serviceDisplay(displayNow);
}
bool FirmwareRuntime::safeToRefreshDisplay(uint64_t now) const {
    if (!display_ || !display_->canService(now) || rebootPending_) return false;
    if (clientDisplayUntil_) {
        // The client role has yet to start; the initialized radio is in standby.
        return now < clientDisplayUntil_ && clientDisplayUntil_ - now >= kOledStepBudgetUs &&
               !radio_.receiving() && !radio_.transmitting();
    }
    return !radio_.initialized() ||
        (link_ && link_->safeToRefreshDisplay(now, kOledStepBudgetUs) && !radio_.irqPending());
}
void FirmwareRuntime::serviceDisplay(uint64_t now) {
    if (display_->needsSnapshot(now)) {
        DisplaySnapshot snapshot;
        snapshot.config = loaded_;
        snapshot.configError = loadError_;
        snapshot.radioReady = radio_.healthy();
        snapshot.radioState = radio_.stateName();
        snapshot.restartHold = radioDeferred_;
        snapshot.logDropped = log_.dropped();
        if (link_) {
            snapshot.link = link_->telemetry();
            snapshot.searchingForBeacon = link_->searchingForBeacon(now);
        }
        else if (!loadError_) snapshot.link.radioErrors = 1;
        display_->render(snapshot, now);
    }
    // Formatting may use part of the window. Check again before any Wire call.
    const auto serviceAt = static_cast<uint64_t>(esp_timer_get_time());
    if (safeToRefreshDisplay(serviceAt)) display_->service(serviceAt);
    const auto elapsed = static_cast<uint32_t>(esp_timer_get_time() - now);
    if (elapsed > worstDisplayStepUs_) worstDisplayStepUs_ = elapsed;
    if (elapsed > kOledStepBudgetUs) display_->stopOnOverrun();
    if (display_->error() && !displayErrorLogged_) {
        displayErrorLogged_ = true;
        log_.event(displayReadyLogged_ ? "OLED_ERROR" : "OLED_INIT", display_->error());
    } else if (display_->ready() && (!displayReadyLogged_ || displayErrorLogged_)) {
        displayReadyLogged_ = true;
        displayErrorLogged_ = false;
        log_.event("OLED_INIT", "ready");
    }
}
}  // namespace adaptive_lora
