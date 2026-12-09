# SPDX-License-Identifier: GPL-3.0-only
"""Regional RF profiles with the official source of every limit.

The firmware table is include/regional_profiles.h. tools/check_consistency.py
compares every row here with that header, and tools/secure_provision.py
applies the same checks as src/common/config/rf_compliance.cpp. A profile
whose evidence is NOT_VERIFIED never permits transmission.

Units follow the header: EIRP and conducted power in 0.1 dBm, duty cycle in
parts per million, windows in seconds, dwell in microseconds.

    python tools/regional_profiles.py            # print the table and sources
"""

TABLE_VERSION = 1
NO_POWER_LIMIT = 1000
NO_DUTY_LIMIT = 1000000
# Board facts mirrored from include/board_profile.h.
BOARD_BAND_LOW_KHZ = 902000
BOARD_BAND_HIGH_KHZ = 928000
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
_ETSI = ("ETSI EN 300 220-1 V3.1.1 (2017-02)",
         "https://www.etsi.org/deliver/etsi_en/300200_300299/30022001/03.01.01_60/en_30022001v030101p.pdf")
_CFR = ("47 CFR Ch. I (10-1-25 Edition), Part 15",
        "https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-249.pdf")
_CFR_247 = ("47 CFR Ch. I (10-1-25 Edition), Part 15",
            "https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-247.pdf")
RETRIEVED = "2026-12-10"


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
                                                   "rejection > 50 dB at 915 MHz and 925 MHz"),
            "class_license": _source(_ID_PM, "Pasal 11 ayat (1)-(3): devices must meet the technical standard, "
                                             "proven by a certificate",
                                     "Type approval is outside the firmware's checks."),
        },
    },
    "US_FCC_15_249": {
        "id": 2, "revision": 1, "band_khz": (902000, 928000), "max_bandwidth_hz": 500000,
        "eirp_ddbm": {"gateway": -13, "client": -13}, "conducted_ddbm": {"gateway": NO_POWER_LIMIT,
                                                                          "client": NO_POWER_LIMIT},
        "duty_ppm": {"gateway": NO_DUTY_LIMIT, "client": NO_DUTY_LIMIT}, "duty_window_s": 0,
        "dwell_limit_us": 0, "dwell_window_s": 0, "min_channels": 1, "lbt": False, "gateway_band_filter": False,
        "evidence": "VERIFIED",
        "sources": {
            "band_khz": _source(_CFR, "15.249(a): 902-928 MHz"),
            "eirp_ddbm": _source(_CFR, "15.249(a) and (c): fundamental 50 mV/m at 3 m",
                                 "EIRP = (E d)^2 / 30 = 0.75 mW = -1.25 dBm in the far field; the table rounds "
                                 "down to -1.3 dBm. The conversion is an engineering derivation, not regulatory "
                                 "text; compliance is a field-strength measurement."),
            "max_bandwidth_hz": _source(_CFR, "15.249(d): emissions outside the band attenuated by 50 dB",
                                        "No channel-width limit; the whole channel stays inside the band."),
        },
    },
    "US_FCC_15_247_FHSS": {
        "id": 3, "revision": 1, "band_khz": (902000, 928000), "max_bandwidth_hz": 500000,
        "eirp_ddbm": {"gateway": 360, "client": 360}, "conducted_ddbm": {"gateway": 300, "client": 300},
        "duty_ppm": {"gateway": NO_DUTY_LIMIT, "client": NO_DUTY_LIMIT}, "duty_window_s": 0,
        "dwell_limit_us": 400000, "dwell_window_s": 20, "min_channels": 50, "lbt": False,
        "gateway_band_filter": False, "evidence": "VERIFIED",
        "sources": {
            "min_channels": _source(_CFR_247, "15.247(a)(1)(i): at least 50 hopping frequencies when the 20 dB "
                                              "bandwidth is below 250 kHz"),
            "dwell": _source(_CFR_247, "15.247(a)(1)(i): average occupancy <= 0.4 s within 20 s"),
            "max_bandwidth_hz": _source(_CFR_247, "15.247(a)(1)(i): maximum 20 dB bandwidth 500 kHz"),
            "conducted_ddbm": _source(_CFR_247, "15.247(b)(2): 1 W with at least 50 hopping channels"),
            "eirp_ddbm": _source(_CFR_247, "15.247(b)(4): limit based on antennas up to 6 dBi",
                                 "1 W conducted plus 6 dBi gives 36 dBm EIRP."),
        },
    },
    "EU_868_SRD": {
        "id": 4, "revision": 1, "band_khz": (868000, 868600), "max_bandwidth_hz": 600000,
        "eirp_ddbm": {"gateway": 161, "client": 161}, "conducted_ddbm": {"gateway": NO_POWER_LIMIT,
                                                                          "client": NO_POWER_LIMIT},
        "duty_ppm": {"gateway": 10000, "client": 10000}, "duty_window_s": 3600,
        "dwell_limit_us": 0, "dwell_window_s": 0, "min_channels": 1, "lbt": False, "gateway_band_filter": False,
        "evidence": "NOT_VERIFIED",
        "sources": {
            "all": {"document": "NOT VERIFIED", "url": "", "clause": "", "retrieved": RETRIEVED,
                    "note": "The EU legal instrument was not retrieved in this iteration. Values are placeholders "
                            "(25 mW e.r.p., 1 %). The band is outside the 902-928 MHz board, so the hardware "
                            "check rejects the profile first."},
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
    if BANDWIDTH_HZ > profile["max_bandwidth_hz"]:
        return "rf_bandwidth_not_permitted"
    role = "gateway" if gateway else "client"
    if gateway and profile["gateway_band_filter"] and not band_filter:
        return "rf_band_filter_required"
    if tx_power_dbm * 10 + TX_POWER_ALLOWANCE_DDB > profile["conducted_ddbm"][role]:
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


def main():
    for name, profile in PROFILES.items():
        print(f"{name} (id {profile['id']}, revision {profile['revision']}, {profile['evidence']})")
        for limit, source in profile["sources"].items():
            print(f"  {limit}: {source['document']} {source['clause']} <{source['url']}> retrieved "
                  f"{source['retrieved']}")


if __name__ == "__main__":
    main()
