# SPDX-License-Identifier: GPL-3.0-only
"""Regional RF profiles with the official source of every limit.

The firmware table is include/regional_profiles.h. tools/check_consistency.py
compares every row here with that header, and tools/secure_provision.py
applies the same checks as src/common/config/rf_compliance.cpp. A profile
whose evidence is NOT_VERIFIED never permits transmission.

Units follow the header: EIRP and conducted power in 0.1 dBm, duty cycle in
parts per million, windows in seconds, dwell in microseconds.

    python tools/regional_profiles.py  # deterministic, offline JSON report
"""

import json

TABLE_VERSION = 1
NO_POWER_LIMIT = 1000
NO_DUTY_LIMIT = 1000000
# Board facts mirrored from include/board_profile.h.
BOARD_BAND_LOW_KHZ = 902000
BOARD_BAND_HIGH_KHZ = 928000
MIN_TX_POWER_DBM = -9
MAX_TX_POWER_DBM = 22
TX_POWER_ALLOWANCE_DDB = 10
CHANNELS_USED = 1
LISTEN_BEFORE_TALK = False
BANDWIDTH_HZ = 125000
MIN_ANTENNA_GAIN_DDBI = -100
MAX_ANTENNA_GAIN_DDBI = 300
MAX_FEEDER_LOSS_DDB = 300

_ID_PM = ("Peraturan Menteri Komunikasi dan Informatika Nomor 2 Tahun 2023 tentang Penggunaan Spektrum "
          "Frekuensi Radio Berdasarkan Izin Kelas, enacted 21 March 2023",
          "https://jdih.komdigi.go.id/storage/files/1683195383-Salinan_PM_Kominfo_Nomor_2_Tahun_2023_Tanpa_Paraf_TTE.pdf")
_ID_KM = ("Keputusan Menteri Komunikasi dan Informatika Nomor 05 Tahun 2024 tentang Standar Teknis Perangkat "
          "Telekomunikasi Low Power Wide Area Network Nonseluler, enacted 3 January 2024",
          "https://www.postel.go.id/downloads/39/20250208100940-kepmen_2024-05_standar_teknis_perangkat_LPWAN.pdf")
_ID_AMENDMENT = ("Peraturan Menteri Komunikasi dan Digital Nomor 2 Tahun 2025",
                 "https://jdih.komdigi.go.id/index.php/produk_hukum/unduh/id/949/t/peraturan+menteri+komunikasi+dan+digital+nomor+2+tahun+2025")
_ETSI = ("ETSI EN 300 220-1 V3.1.1 (2017-02)",
         "https://www.etsi.org/deliver/etsi_en/300200_300299/30022001/03.01.01_60/en_30022001v030101p.pdf")
_CFR = ("47 CFR Ch. I (10-1-25 Edition), Part 15",
        "https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-249.pdf")
_CFR_247 = ("47 CFR Ch. I (10-1-25 Edition), Part 15",
            "https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-247.pdf")
_CFR_AUTH = ("47 CFR Ch. I (10-1-25 Edition), Part 15",
             "https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-201.pdf")
_EU = ("Commission Decision 2006/771/EC, consolidated 2025-01-23",
       "https://eur-lex.europa.eu/legal-content/EN/TXT/?uri=CELEX:02006D0771(01)-20250123")
RETRIEVED = "2026-12-12"


def _source(document, clause, note=""):
    return {"document": document[0], "url": document[1], "clause": clause, "retrieved": RETRIEVED, "note": note}


PROFILES = {
    "ID_920_923": {
        "id": 1, "revision": 1, "band_khz": (920000, 923000), "max_bandwidth_hz": 250000,
        "eirp_ddbm": {"gateway": 260, "client": 200}, "conducted_ddbm": {"gateway": NO_POWER_LIMIT,
                                                                          "client": NO_POWER_LIMIT},
        "duty_ppm": {"gateway": 10000, "client": 10000}, "duty_window_s": 3600,
        "dwell_limit_us": 0, "dwell_window_s": 0, "min_channels": 1, "lbt": False, "gateway_band_filter": True,
        "evidence": "VERIFIED",
        "legal_basis": "Indonesian class licence for certified non-cellular LPWAN equipment.",
        "sources": {
            "band_khz": _source(_ID_KM, "Lampiran, Bab II angka 6, Tabel 1 nomor 2: 920-923 MHz"),
            "max_bandwidth_hz": _source(_ID_KM, "Lampiran, Bab II angka 6, Tabel 1 nomor 2: bandwidth <= 250 kHz"),
            "eirp_ddbm": _source(_ID_KM, "Lampiran, Bab II angka 6, Tabel 1 nomor 2: End Node/SS <= 100 mW EIRP, "
                                         "Gateway/BS <= 400 mW EIRP",
                                 "PM 2/2023 Lampiran II, bagian II nomor 2 states the same 20 dBm and 26 dBm EIRP."),
            "duty_ppm": _source(_ID_KM, "Lampiran, Bab II angka 6, Tabel 1 nomor 2: Uplink <= 1 %, Downlink <= 1 %"),
            "duty_window_s": _source(_ETSI, "5.4.1 and 5.4.2: unless otherwise specified Tobs is 1 hour",
                                     "Kepmen 05/2024 Lampiran Bab III angka 3 huruf c measures duty cycle "
                                     "according to ETSI EN 300 220-1."),
            "gateway_band_filter": _source(_ID_KM, "Lampiran, Bab II angka 7: Gateway filter with out-of-band "
                                                   "rejection > 50 dB at 915 MHz and 925 MHz",
                                                   "The filter can be integral or separate. Firmware checks a declaration."),
            "class_license": _source(_ID_PM, "Pasal 11 ayat (1)-(3): devices must meet the technical standard, "
                                             "proven by a certificate",
                                     "Type approval is outside the firmware's checks."),
            "class_license_amendment": _source(_ID_AMENDMENT, "Pasal I angka 2, replacement Lampiran II, "
                                               "bagian II nomor 2 keeps the 920-923 MHz LPWAN limits"),
            "access_and_conducted_power": _source(_ID_KM, "Lampiran, Bab II angka 6, Tabel 1 nomor 2",
                                                  "No hopping, LBT, separate dwell or conducted limit in this row."),
            "role_eligibility": _source(_ID_KM, "Lampiran, Bab I A angka 2-3",
                                         "The decree's Gateway definition includes backhaul. Confirm that the "
                                         "actual equipment and both roles qualify under the certification."),
        },
    },
    "US_FCC_15_249": {
        "id": 2, "revision": 1, "band_khz": (902000, 928000), "max_bandwidth_hz": 0,
        "eirp_ddbm": {"gateway": -13, "client": -13}, "conducted_ddbm": {"gateway": NO_POWER_LIMIT,
                                                                          "client": NO_POWER_LIMIT},
        "duty_ppm": {"gateway": NO_DUTY_LIMIT, "client": NO_DUTY_LIMIT}, "duty_window_s": 0,
        "dwell_limit_us": 0, "dwell_window_s": 0, "min_channels": 1, "lbt": False, "gateway_band_filter": False,
        "evidence": "VERIFIED",
        "legal_basis": "US Part 15 field-strength route. A fixed channel is possible at approved radiated levels.",
        "sources": {
            "band_khz": _source(_CFR, "15.249(a): 902-928 MHz"),
            "eirp_ddbm": _source(_CFR, "15.249(a) and (c): fundamental 50 mV/m at 3 m",
                                 "EIRP = (E d)^2 / 30 = 0.75 mW = -1.25 dBm in the far field; the table rounds "
                                 "down to -1.3 dBm. The conversion is an engineering derivation, not regulatory "
                                 "text; compliance is a field-strength measurement."),
            "access_and_conducted_power": _source(_CFR, "15.249(a)-(e)",
                                                  "No channel-count, LBT, duty, dwell or separate conducted limit."),
            "max_bandwidth_hz": _source(_CFR, "15.249(a), (d)",
                                        "No separate width limit. Except harmonics, out-of-band emissions meet the "
                                        "lesser attenuation of 50 dB below the fundamental or the 15.209 limits. "
                                        "Firmware only checks nominal channel containment."),
            "equipment_authorization": _source(_CFR_AUTH, "15.201(b): certification subject to stated exceptions"),
        },
    },
    "US_FCC_15_247_FHSS": {
        "id": 3, "revision": 2, "band_khz": (902000, 928000), "max_bandwidth_hz": 500000,
        "eirp_ddbm": {"gateway": 360, "client": 360}, "conducted_ddbm": {"gateway": 300, "client": 300},
        "duty_ppm": {"gateway": NO_DUTY_LIMIT, "client": NO_DUTY_LIMIT}, "duty_window_s": 0,
        "dwell_limit_us": 400000, "dwell_window_s": 20, "min_channels": 50, "lbt": False,
        "gateway_band_filter": False, "evidence": "VERIFIED",
        "legal_basis": "US Part 15 FHSS route with 50 or more hopping channels. Fixed BW125 fails.",
        "sources": {
            "band_khz": _source(_CFR_247, "15.247(a)(1)(i): 902-928 MHz"),
            "min_channels": _source(_CFR_247, "15.247(a)(1)(i): at least 50 hopping frequencies when the 20 dB "
                                              "bandwidth is below 250 kHz"),
            "dwell": _source(_CFR_247, "15.247(a)(1)(i): average occupancy <= 0.4 s within 20 s"),
            "max_bandwidth_hz": _source(_CFR_247, "15.247(a)(1)(i): maximum 20 dB bandwidth 500 kHz"),
            "conducted_ddbm": _source(_CFR_247, "15.247(b)(2): 1 W with at least 50 hopping channels"),
            "eirp_ddbm": _source(_CFR_247, "15.247(b)(4): limit based on antennas up to 6 dBi",
                                 "36 dBm is derived. Above 6 dBi reduce conducted power dB-for-dB, "
                                 "independent of the firmware's separate EIRP estimate."),
            "access": _source(_CFR_247, "15.247(a)(1), (a)(1)(i), (g)-(h)",
                              "Requires hopping and synchronized receivers. The 902-928 MHz FHSS "
                              "route has per-channel occupancy rather than an additional duty or LBT limit."),
            "digital_modulation": _source(_CFR_247, "15.247(a)(2), (b)(3), (d), (e)",
                                          "Separate route requires measured 6 dB bandwidth >= 500 kHz, "
                                          "and power, spectral density and unwanted emission compliance. No DTS profile."),
            "equipment_authorization": _source(_CFR_AUTH, "15.201(b): certification subject to stated exceptions"),
        },
    },
    "EU_868_SRD": {
        "id": 4, "revision": 2, "band_khz": (868000, 868600), "max_bandwidth_hz": 0,
        "eirp_ddbm": {"gateway": 161, "client": 161}, "conducted_ddbm": {"gateway": NO_POWER_LIMIT,
                                                                          "client": NO_POWER_LIMIT},
        "duty_ppm": {"gateway": 10000, "client": 10000}, "duty_window_s": 3600,
        "dwell_limit_us": 0, "dwell_window_s": 0, "min_channels": 1, "lbt": False, "gateway_band_filter": False,
        "evidence": "VERIFIED",
        "legal_basis": "EU harmonised non-specific SRD band 48, using the duty-cycle alternative.",
        "sources": {
            "band_khz": _source(_EU, "Annex, Table 2, band 48: 868-868.6 MHz"),
            "eirp_ddbm": _source(_EU, "Annex, Table 2, band 48: 25 mW e.r.p.",
                                 "10 log10(25) + 2.15 dB dipole-to-isotropic conversion, rounded down to 16.1 dBm."),
            "access_and_bandwidth": _source(_EU, "Annex, Table 2, band 48",
                                             "Selects the 1 % alternative to spectrum access and interference "
                                             "mitigation techniques. No separate width, conducted, dwell or hopping limit."),
            "duty_window_s": _source(_EU, "Annex, duty-cycle definition preceding Table 1",
                                     "Observation defaults to a continuous one-hour period over the applicable band."),
        },
    },
}


def by_id(profile_id):
    for name, profile in PROFILES.items():
        if profile["id"] == profile_id:
            return name, profile
    return None, None


def longest_packet_us():
    """The 237 B envelope at SF9 or the 112 B DATA packet at SF10, whichever is longer (longestPacketUs)."""
    if __package__:
        from . import lora_airtime
    else:
        import lora_airtime
    bw = lora_airtime.BANDWIDTHS_KHZ["125"]
    return int(max(lora_airtime.time_on_air_us(9, bw, 5, 8, 1, 1, "auto", 237),
                   lora_airtime.time_on_air_us(10, bw, 5, 8, 1, 1, "auto", 112)))


def eirp_ddbm(tx_power_dbm, antenna_gain_ddbi, feeder_loss_ddb):
    return tx_power_dbm * 10 + TX_POWER_ALLOWANCE_DDB + antenna_gain_ddbi - feeder_loss_ddb


def check(name, revision, frequency_khz, tx_power_dbm, antenna_gain_ddbi, feeder_loss_ddb, band_filter, gateway):
    """The checks of checkRfCompliance; returns None or the firmware's reason."""
    profile = PROFILES.get(name)
    if profile is None:
        return "rf_profile_unknown"
    if revision != profile["revision"]:
        return "rf_profile_revision"
    if not MIN_ANTENNA_GAIN_DDBI <= antenna_gain_ddbi <= MAX_ANTENNA_GAIN_DDBI:
        return "invalid_antenna_gain"
    if not 0 <= feeder_loss_ddb <= MAX_FEEDER_LOSS_DDB:
        return "invalid_feeder_loss"
    low, high = profile["band_khz"]
    if high <= BOARD_BAND_LOW_KHZ or low >= BOARD_BAND_HIGH_KHZ:
        return "rf_band_outside_board"
    if profile["min_channels"] > CHANNELS_USED:
        return "rf_hopping_required"
    if profile["lbt"] and not LISTEN_BEFORE_TALK:
        return "rf_lbt_required"
    if profile["evidence"] != "VERIFIED":
        return "rf_profile_not_verified"
    half = (BANDWIDTH_HZ + 1) // 2
    centre = frequency_khz * 1000
    for edge_low, edge_high in ((low, high), (BOARD_BAND_LOW_KHZ, BOARD_BAND_HIGH_KHZ)):
        if centre < edge_low * 1000 + half or centre + half > edge_high * 1000:
            return "rf_channel_not_permitted"
    if profile["max_bandwidth_hz"] and BANDWIDTH_HZ > profile["max_bandwidth_hz"]:
        return "rf_bandwidth_not_permitted"
    role = "gateway" if gateway else "client"
    if gateway and profile["gateway_band_filter"] and not band_filter:
        return "rf_band_filter_required"
    if not MIN_TX_POWER_DBM <= tx_power_dbm <= MAX_TX_POWER_DBM:
        return "invalid_tx_power"
    conducted = tx_power_dbm * 10 + TX_POWER_ALLOWANCE_DDB
    if name == "US_FCC_15_247_FHSS":
        conducted += max(0, antenna_gain_ddbi - 60)
    if conducted > profile["conducted_ddbm"][role]:
        return "rf_conducted_power_exceeds_limit"
    if eirp_ddbm(tx_power_dbm, antenna_gain_ddbi, feeder_loss_ddb) > profile["eirp_ddbm"][role]:
        return "rf_eirp_exceeds_limit"
    if profile["dwell_limit_us"] and profile["dwell_window_s"] and longest_packet_us() > profile["dwell_limit_us"]:
        return "rf_dwell_exceeds_limit"
    ppm = profile["duty_ppm"][role]
    if ppm < NO_DUTY_LIMIT and profile["duty_window_s"]:
        if longest_packet_us() > profile["duty_window_s"] * 1000000 * ppm // 1000000:
            return "rf_duty_cycle_below_one_packet"
    return None


def access_rules(name, gateway):
    """(window_us, limit_us) for the duty and dwell rules, or None for each."""
    profile = PROFILES[name]
    role = "gateway" if gateway else "client"
    duty = dwell = None
    ppm = profile["duty_ppm"][role]
    if ppm < NO_DUTY_LIMIT and profile["duty_window_s"]:
        window = profile["duty_window_s"] * 1000000
        duty = (window, window * ppm // 1000000)
    if profile["dwell_limit_us"] and profile["dwell_window_s"]:
        dwell = (profile["dwell_window_s"] * 1000000, profile["dwell_limit_us"])
    return duty, dwell


def compliance_report():
    """Compare nominal worst-case offered airtime and firmware reservations with each limit."""
    if __package__:
        from . import model_multiclient as model
    else:
        import model_multiclient as model

    hour_us = 3600 * 1_000_000
    ceiling = model.CAP - model.HEADER - 4
    frames_per_hour = hour_us // model.FRAME_US
    roles = {}
    for name, profile in PROFILES.items():
        roles[name] = {}
        for gateway in (True, False):
            role = "gateway" if gateway else "client"
            duty, dwell = access_rules(name, gateway)
            frames = []
            for sf in range(7, 11):
                group = len(model.rotation_groups(model.MAX_GROUP, [sf] * model.MAX_GROUP, ceiling)[0])
                frame_us = (model.gateway_frame_tx_us(group) if gateway
                            else model.client_frame_tx_us(ceiling, max_sf=sf))
                offered_us = frames_per_hour * frame_us
                frames.append({
                    "data_sf": sf, "uniform_group": group, "frame_tx_us": frame_us,
                    "offered_tx_us_per_hour": offered_us,
                    "duty_margin_us_per_hour": duty[1] * hour_us // duty[0] - offered_us if duty else None,
                    "dwell_margin_us_per_frame_same_channel": dwell[1] - frame_us if dwell else None,
                })
            reservation_us = (model.gateway_frame_tx_us(model.MAX_GROUP) if gateway
                              else model.client_frame_tx_us(ceiling))
            packet_us = (model.airtime_us(93 + 18 * model.MAX_GROUP, model.CONTROL_PHY) if gateway
                         else model.airtime_us(48 + ceiling, model.Phy(sf=10)))
            roles[name][role] = {
                "bench_default_result": check(name, profile["revision"], 915000, 22, 0, 0, False, gateway),
                "firmware_reservation_ceiling_us": reservation_us,
                "reservation_ceiling_us_per_hour": reservation_us * frames_per_hour,
                "reservation_duty_margin_us_per_hour": (
                    duty[1] * hour_us // duty[0] - reservation_us * frames_per_hour if duty else None
                ),
                "max_packet_tx_us": packet_us,
                "dwell_margin_us_per_packet": dwell[1] - packet_us if dwell else None,
                "whole_reservations_per_duty_window": duty[1] // reservation_us if duty else None,
                "whole_reservations_per_dwell_window_same_channel": dwell[1] // reservation_us if dwell else None,
                "uniform_sf_frames": frames,
            }
    return {
        "table_version": TABLE_VERSION,
        "evidence_class": "MODEL",
        "physical": "NOT MEASURED",
        "assumptions": {
            "channel_bandwidth_hz": BANDWIDTH_HZ, "period_us": model.FRAME_US, "payload_ceiling_bytes": ceiling,
            "offered_load": "One full frame per lattice point, before throttling; nominal PHY airtime.",
            "reservation": "Eight Gateway positions even when the calendar admits fewer; Client reserves at SF10.",
            "dwell": "Single fixed channel; packet and frame margins do not imply a hopping implementation.",
            "bench_defaults": "915000 kHz, 22 dBm, 0 dBi, 0 dB feeder loss, no declared filter.",
        },
        "profiles": {name: {**profile, "roles": roles[name]} for name, profile in PROFILES.items()},
    }


def main():
    print(json.dumps(compliance_report(), indent=2))


if __name__ == "__main__":
    main()
