# SPDX-License-Identifier: GPL-3.0-only
"""Generate offline, per-board NVS images for the alora_nvs partition of the wire-v7 image."""
import argparse
import csv
import hashlib
from io import BytesIO
import json
import os
import re
from pathlib import Path
import secrets
import struct

from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat

import regional_profiles


DEVICE_NAMESPACE = "alora_v7cfg"
MAX_CLIENTS = 128
PARTITION_LABEL = "alora_nvs"  # Dedicated partition in partitions.csv (ADR-057).
NVS_SIZE = 0x5000  # Size of alora_nvs in the supported Heltec 8 MB layout.

# Role record schema 3 and the limits that the firmware enforces. The
# consistency checker compares each value with its header in include/ and
# src/ (docs/en/CONFIGURATION.md), and the regional profiles with
# include/regional_profiles.h.
CONFIG_SCHEMA = 3
CONFIG_MAGIC = 0x4344464D
BAND_LOW_KHZ = 902000
BAND_HIGH_KHZ = 928000
BANDWIDTH_KHZ = 125
MIN_TX_POWER_DBM = -9
MAX_TX_POWER_DBM = 22
MAX_PAYLOAD_BYTES = 64
SYNTHETIC_SAMPLE_BYTES = 32
DEFAULT_FREQUENCY_KHZ = 915000
DEFAULT_TX_POWER_DBM = 22
DEFAULT_PAYLOAD_BYTES = 32
DEFAULT_INTERVAL_MS = 3000
WORKLOADS = {"application": 0, "synthetic": 1}
HALF_CHANNEL_KHZ = (BANDWIDTH_KHZ * 1000 + 1999) // 2000  # Rounded up, as in board_profile.h.
MIN_FREQUENCY_KHZ = BAND_LOW_KHZ + HALF_CHANNEL_KHZ
MAX_FREQUENCY_KHZ = BAND_HIGH_KHZ - HALF_CHANNEL_KHZ

BAND_FILTER_FLAG = 0x01

# Every output directory carries generation.json: the lineage of credential
# generations, the revoked Client IDs and a SHA-256 digest of every image.
# It holds no key material. The installer refuses an image that differs from
# its manifest, or a generation that is not a descendant of the one on the
# board (ADR-072).
MANIFEST = "generation.json"
MANIFEST_FORMAT = 2
LEGACY_MANIFEST_FORMAT = 1
CREDENTIAL_MAGIC = b"AL08"
LEGACY_CREDENTIAL_MAGIC = b"AL07"
PROFILE_DIGEST_BYTES = 32
SESSION_NAMESPACE = "alora_ses"  # Gateway session order (ADR-071).

# A deployment profile describes one network. It holds no secrets. Version 2
# adds the regional RF profile and the antenna and feeder of the site.
PROFILE_VERSION = 2
PROFILE_REQUIRED = ("network", "gateway", "clients", "frequency_khz", "tx_power_dbm", "rf_profile",
                    "antenna_gain_dbi", "feeder_loss_db")
PROFILE_DEFAULTS = {"revoke": [], "interval_ms": DEFAULT_INTERVAL_MS, "payload_bytes": DEFAULT_PAYLOAD_BYTES,
                    "workload": "synthetic", "band_filter": False}


def tenths(value, name):
    """A decibel value with at most one decimal, as an integer in 0.1 dB."""
    text = str(value) if isinstance(value, (int, float, str)) and not isinstance(value, bool) else ""
    match = re.fullmatch(r"(-?)(\d+)(?:\.(\d))?", text)
    if not match:
        raise ValueError(f"{name} must be a number of dB with at most one decimal")
    magnitude = int(match.group(2)) * 10 + int(match.group(3) or 0)
    return -magnitude if match.group(1) else magnitude


def registry(gateway, clients):
    return [i + (2 if i + 1 >= gateway else 1) for i in range(clients)]


def config_blob(role, network, node, gateway, interval, *, rf_profile, antenna_gain_ddbi, feeder_loss_ddb,
                band_filter=False, frequency_khz=DEFAULT_FREQUENCY_KHZ, tx_power_dbm=DEFAULT_TX_POWER_DBM,
                payload_bytes=DEFAULT_PAYLOAD_BYTES, workload="application"):
    """The 36-byte schema 3 role record, as device_config.cpp encodes it."""
    profile = regional_profiles.PROFILES[rf_profile]
    body = struct.pack("<IHBBHHHBBIIbBBBhH", CONFIG_MAGIC, CONFIG_SCHEMA, role, WORKLOADS[workload], network, node,
                       gateway, payload_bytes, BAND_FILTER_FLAG if band_filter else 0, interval, frequency_khz,
                       tx_power_dbm, profile["id"], profile["revision"], 0, antenna_gain_ddbi, feeder_loss_ddb)
    return body + struct.pack("<I", config_checksum(body))


def config_checksum(body):
    checksum = 2166136261
    for byte in body:
        checksum = ((checksum ^ byte) * 16777619) & 0xFFFFFFFF
    return checksum


def validate_settings(network, gateway, clients, revoked, interval, frequency_khz, tx_power_dbm, payload_bytes,
                      workload, rf_profile=None, antenna_gain_ddbi=0, feeder_loss_ddb=0, band_filter=False):
    """The firmware's validation rules for every board of one network."""
    values = (network, gateway, clients, interval, frequency_khz, tx_power_dbm, payload_bytes)
    if any(isinstance(value, bool) or not isinstance(value, int) for value in values):
        raise ValueError("network settings must be whole numbers")
    if not 1 <= network <= 65535 or not 1 <= gateway <= 65534:
        raise ValueError("network or gateway ID is out of bounds")
    if not 1 <= clients <= MAX_CLIENTS or not 1000 <= interval <= 3600000:
        raise ValueError("client count or sampling interval is out of bounds")
    ids = registry(gateway, clients)
    if not revoked.issubset(ids) or len(revoked) == clients:
        raise ValueError("revocation must leave at least one registered Client")
    if not MIN_FREQUENCY_KHZ <= frequency_khz <= MAX_FREQUENCY_KHZ:
        raise ValueError(f"frequency must lie between {MIN_FREQUENCY_KHZ} and {MAX_FREQUENCY_KHZ} kHz for this board")
    if not MIN_TX_POWER_DBM <= tx_power_dbm <= MAX_TX_POWER_DBM:
        raise ValueError(f"TX power must lie between {MIN_TX_POWER_DBM} and {MAX_TX_POWER_DBM} dBm")
    if not 1 <= payload_bytes <= MAX_PAYLOAD_BYTES:
        raise ValueError(f"payload ceiling must lie between 1 and {MAX_PAYLOAD_BYTES} bytes")
    if workload not in WORKLOADS:
        raise ValueError(f"workload must be one of {', '.join(sorted(WORKLOADS))}")
    if workload == "synthetic" and payload_bytes < SYNTHETIC_SAMPLE_BYTES:
        raise ValueError(f"a synthetic workload needs a payload ceiling of at least {SYNTHETIC_SAMPLE_BYTES} bytes")
    if rf_profile is None:
        raise ValueError("a regional RF profile is required: " + ", ".join(regional_profiles.PROFILES))
    if rf_profile not in regional_profiles.PROFILES:
        raise ValueError(f"unknown regional RF profile {rf_profile}")
    revision = regional_profiles.PROFILES[rf_profile]["revision"]
    for role, gateway_role in (("Gateway", True), ("Client", False)):
        reason = regional_profiles.check(rf_profile, revision, frequency_khz, tx_power_dbm, antenna_gain_ddbi,
                                         feeder_loss_ddb, band_filter, gateway_role)
        if reason:
            raise ValueError(f"the {role} record fails the regional RF profile {rf_profile}: {reason}")
    return ids


def unique_json_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("duplicate JSON key")
        result[key] = value
    return result


def load_profile(path):
    """Read a deployment profile; unknown or missing fields stop the run."""
    try:
        profile = json.loads(Path(path).read_text(encoding="utf-8"), object_pairs_hook=unique_json_object)
    except OSError as error:
        raise ValueError("cannot open the deployment profile") from error
    except ValueError as error:
        raise ValueError(f"cannot read the deployment profile: {error}") from error
    if isinstance(profile, dict) and profile.get("profile_version") == 1:
        raise ValueError("profile_version 1 names no regional RF profile; add rf_profile, antenna_gain_dbi and "
                         f"feeder_loss_db and set profile_version {PROFILE_VERSION}")
    if not isinstance(profile, dict) or profile.get("profile_version") != PROFILE_VERSION:
        raise ValueError(f"the deployment profile must be an object with profile_version {PROFILE_VERSION}")
    fields = dict(profile)
    del fields["profile_version"]
    unknown = sorted(set(fields) - set(PROFILE_REQUIRED) - set(PROFILE_DEFAULTS))
    missing = [name for name in PROFILE_REQUIRED if name not in fields]
    if unknown or missing:
        raise ValueError(f"deployment profile fields unknown: {unknown or 'none'}, missing: {missing or 'none'}")
    settings = {**PROFILE_DEFAULTS, **fields}
    revoke = settings["revoke"]
    if not isinstance(revoke, list) or any(isinstance(n, bool) or not isinstance(n, int) for n in revoke):
        raise ValueError("revoke must be a list of Client IDs")
    if not isinstance(settings["band_filter"], bool) or not isinstance(settings["rf_profile"], str):
        raise ValueError("band_filter must be true or false and rf_profile a profile name")
    return {"network": settings["network"], "gateway": settings["gateway"], "clients": settings["clients"],
            "revoked": set(revoke), "interval": settings["interval_ms"], "frequency_khz": settings["frequency_khz"],
            "tx_power_dbm": settings["tx_power_dbm"], "payload_bytes": settings["payload_bytes"],
            "workload": settings["workload"], "rf_profile": settings["rf_profile"],
            "antenna_gain_ddbi": tenths(settings["antenna_gain_dbi"], "antenna_gain_dbi"),
            "feeder_loss_ddb": tenths(settings["feeder_loss_db"], "feeder_loss_db"),
            "band_filter": settings["band_filter"]}


def network_profile_digest(profile):
    """SHA-256 of the seven canonical network profile bytes."""
    frequency, power, ceiling, region = (profile[name] for name in
        ("frequency_khz", "tx_power_dbm", "payload_bytes", "regional_profile_id"))
    if (any(type(value) is not int for value in (frequency, power, ceiling, region))
            or not MIN_FREQUENCY_KHZ <= frequency <= MAX_FREQUENCY_KHZ
            or not MIN_TX_POWER_DBM <= power <= MAX_TX_POWER_DBM
            or not 1 <= ceiling <= MAX_PAYLOAD_BYTES
            or region not in {value["id"] for value in regional_profiles.PROFILES.values()}):
        raise ValueError("invalid network profile settings")
    return hashlib.sha256(struct.pack("<IbBB", frequency, power, ceiling, region)).digest()


def credential_blob(role, network, node, gateway, clients, generation, key_material, *, profile_digest=None):
    magic = LEGACY_CREDENTIAL_MAGIC if profile_digest is None else CREDENTIAL_MAGIC
    if profile_digest is not None and len(profile_digest) != PROFILE_DIGEST_BYTES:
        raise ValueError("invalid network profile digest size")
    return (struct.pack("<4sBHHHB", magic, role, network, gateway, node, clients) + generation + key_material
            + (profile_digest or b""))


def generation_id(generation):
    """The public name of a credential generation: SHA-256 of its 16 B value, first 8 bytes in hex.

    The firmware reports the first 8 hex digits as `generation=` in SECURE_PROFILE.
    """
    return hashlib.sha256(generation).hexdigest()[:16]


def board_entries(device, credential, session_floor=None):
    entries = [
        (DEVICE_NAMESPACE, "namespace", "", ""),
        ("device", "data", "hex2bin", device.hex()),
        ("alora_sec", "namespace", "", ""),
        ("v7", "data", "hex2bin", credential.hex()),
    ]
    if session_floor is not None:
        # The Gateway's first session is session_floor + 1 (ADR-071).
        entries += [(SESSION_NAMESPACE, "namespace", "", ""),
                    ("gateway", "data", "hex2bin", struct.pack("<I", session_floor).hex())]
    return tuple(entries)


def load_manifest(directory):
    path = Path(directory) / MANIFEST
    try:
        manifest = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique_json_object)
    except (OSError, ValueError) as error:
        raise ValueError(f"cannot read {path.name} in the previous generation: {error}") from error
    if (manifest.get("format") not in (LEGACY_MANIFEST_FORMAT, MANIFEST_FORMAT)
            or not isinstance(manifest.get("ancestors"), list)):
        raise ValueError(f"{path.name} has an unsupported format")
    return manifest


def render_nvs(generator, entries):
    output = BytesIO()
    size, read_only = generator.check_size(hex(NVS_SIZE))
    nvs = generator.nvs_open(output, size, generator.Page.VERSION2, read_only=read_only)
    for entry in entries:
        generator.write_entry(nvs, *entry)
    generator.nvs_close(nvs)
    image = output.getvalue()
    if len(image) != NVS_SIZE:
        raise RuntimeError("the NVS generator returned an unexpected image size")
    return image


def write_board(path, device, credential, generator=None, session_floor=None):
    entries = board_entries(device, credential, session_floor)
    if generator is not None:
        image = render_nvs(generator, entries)
        fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        with os.fdopen(fd, "wb") as file:
            file.write(image)
        return
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, "w", encoding="utf-8", newline="") as file:
        writer = csv.writer(file)
        writer.writerow(("key", "type", "encoding", "value"))
        writer.writerows(entries)


def provision(directory, network, gateway, clients, revoked, interval, *, binary=False,
              frequency_khz=DEFAULT_FREQUENCY_KHZ, tx_power_dbm=DEFAULT_TX_POWER_DBM,
              payload_bytes=DEFAULT_PAYLOAD_BYTES, workload="synthetic", rf_profile=None, antenna_gain_ddbi=0,
              feeder_loss_ddb=0, band_filter=False, previous=None, reinstate=(), gateway_session_floor=None):
    revoked = set(revoked)
    reinstate = set(reinstate)
    lineage = {"sequence": 1, "ancestors": []}
    if previous is not None:
        # Revocations carry forward; only an explicit --reinstate lifts one.
        earlier = load_manifest(previous)
        if (earlier.get("network"), earlier.get("gateway")) != (network, gateway):
            raise ValueError("the previous generation belongs to another network or Gateway")
        if not reinstate.issubset(set(earlier.get("revoked", []))):
            raise ValueError("--reinstate names a Client that the previous generation did not revoke")
        revoked |= {node for node in earlier.get("revoked", []) if node in registry(gateway, clients)} - reinstate
        lineage = {"sequence": int(earlier["sequence"]) + 1,
                   "ancestors": list(earlier["ancestors"]) + [earlier["generation"]]}
    elif reinstate:
        raise ValueError("--reinstate needs --previous")
    if gateway_session_floor is not None and (isinstance(gateway_session_floor, bool) or
                                              not 0 <= gateway_session_floor < 0xFFFFFFFF):
        raise ValueError("the Gateway session floor must lie between 0 and 4294967294")
    ids = validate_settings(network, gateway, clients, revoked, interval, frequency_khz, tx_power_dbm,
                            payload_bytes, workload, rf_profile, antenna_gain_ddbi, feeder_loss_ddb, band_filter)
    radio = {"frequency_khz": frequency_khz, "tx_power_dbm": tx_power_dbm, "payload_bytes": payload_bytes,
             "rf_profile": rf_profile, "antenna_gain_ddbi": antenna_gain_ddbi, "feeder_loss_ddb": feeder_loss_ddb,
             "band_filter": band_filter}
    network_profile = {"frequency_khz": frequency_khz, "tx_power_dbm": tx_power_dbm, "payload_bytes": payload_bytes,
                       "regional_profile_id": regional_profiles.PROFILES[rf_profile]["id"]}
    digest = network_profile_digest(network_profile)
    directory = directory.resolve()
    checkout = Path(__file__).resolve().parents[1]
    if directory == checkout or checkout in directory.parents:
        raise ValueError("the credential directory must be outside the checkout")
    generator = None
    if binary:
        try:
            from esp_idf_nvs_partition_gen import nvs_partition_gen as generator
        except ImportError as error:
            raise RuntimeError("install esp-idf-nvs-partition-gen==0.2.0 for --bin") from error
    suffix = "bin" if binary else "csv"

    key = ec.generate_private_key(ec.SECP256R1())
    signing = key.private_numbers().private_value.to_bytes(32, "big")
    verifying = key.public_key().public_bytes(Encoding.X962, PublicFormat.UncompressedPoint)
    generation = secrets.token_bytes(16)
    credentials = {node: secrets.token_bytes(16) for node in ids if node not in revoked}
    if (generation == bytes(16) or bytes(16) in credentials.values() or
            len(set(credentials.values())) != len(credentials)):
        raise RuntimeError("the random source did not produce distinct live credentials")
    directory.mkdir(mode=0o700)  # A new directory prevents mixing generations or overwriting keys.
    gateway_keys = signing + b"".join(credentials.get(node, bytes(16)) for node in ids)
    # The Gateway does not sample; its record names the application workload.
    names = [f"gateway-{gateway}.{suffix}"]
    write_board(directory / names[0], config_blob(1, network, gateway, gateway, interval, **radio),
                credential_blob(1, network, gateway, gateway, clients, generation, gateway_keys,
                                profile_digest=digest), generator,
                gateway_session_floor)
    for node, pair_key in credentials.items():
        names.append(f"client-{node}.{suffix}")
        write_board(directory / names[-1],
                    config_blob(2, network, node, gateway, interval, workload=workload, **radio),
                    credential_blob(2, network, node, gateway, clients, generation, verifying + pair_key,
                                    profile_digest=digest), generator)
    manifest = {"format": MANIFEST_FORMAT, "network": network, "gateway": gateway,
                "generation": generation_id(generation), "network_profile": network_profile, **lineage,
                "revoked": sorted(revoked), "clients": sorted(credentials),
                "gateway_session_floor": gateway_session_floor or 0,
                "images": {name: hashlib.sha256((directory / name).read_bytes()).hexdigest() for name in names}}
    fd = os.open(directory / MANIFEST, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, "w", encoding="utf-8", newline="\n") as file:
        json.dump(manifest, file, indent=2, sort_keys=True)
        file.write("\n")
    return len(credentials)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True, help="new directory on protected offline storage")
    parser.add_argument("--profile", type=Path, help="deployment profile (JSON); replaces the network options below")
    network = parser.add_argument_group("network options, without --profile")
    network.add_argument("--network", type=int)
    network.add_argument("--gateway", type=int)
    network.add_argument("--clients", type=int)
    network.add_argument("--revoke", type=int, action="append", help="Client ID to exclude, repeatable")
    network.add_argument("--interval-ms", type=int)
    network.add_argument("--frequency-khz", type=int, help="site channel centre in kHz, required")
    network.add_argument("--tx-power-dbm", type=int, help="site conducted TX power in dBm, required")
    network.add_argument("--payload-bytes", type=int, help=f"default {DEFAULT_PAYLOAD_BYTES}")
    network.add_argument("--workload", choices=sorted(WORKLOADS), help="Client sample source, default synthetic")
    network.add_argument("--rf-profile", choices=sorted(regional_profiles.PROFILES), help="regional RF profile, required")
    network.add_argument("--antenna-gain-dbi", help="antenna gain in dBi, one decimal, required")
    network.add_argument("--feeder-loss-db", help="cable and connector loss in dB, one decimal, required")
    network.add_argument("--band-filter", action="store_true", default=None,
                         help="the Gateway has an external band filter fitted")
    parser.add_argument("--bin", action="store_true", help="write ready-to-install NVS images instead of CSV")
    parser.add_argument("--previous", type=Path,
                        help="output directory of the generation this one replaces; carries its revocations")
    parser.add_argument("--reinstate", type=int, action="append", default=[],
                        help="Client ID revoked in --previous to register again, repeatable")
    parser.add_argument("--gateway-session-floor", type=int,
                        help="highest session_floor any Client reports; the Gateway starts above it")
    args = parser.parse_args(argv)
    options = {"network": args.network, "gateway": args.gateway, "clients": args.clients, "revoked": args.revoke,
               "interval": args.interval_ms, "frequency_khz": args.frequency_khz, "tx_power_dbm": args.tx_power_dbm,
               "payload_bytes": args.payload_bytes, "workload": args.workload, "rf_profile": args.rf_profile,
               "antenna_gain_ddbi": args.antenna_gain_dbi, "feeder_loss_ddb": args.feeder_loss_db,
               "band_filter": args.band_filter}
    try:
        if args.profile:
            given = sorted(name for name, value in options.items() if value is not None)
            if given:
                raise ValueError(f"--profile replaces the network options; remove {', '.join(given)}")
            settings = load_profile(args.profile)
        else:
            if args.clients is None:
                raise ValueError("--clients or --profile is required")
            missing = [flag for flag, value in (("--frequency-khz", args.frequency_khz),
                                                ("--tx-power-dbm", args.tx_power_dbm),
                                                ("--rf-profile", args.rf_profile),
                                                ("--antenna-gain-dbi", args.antenna_gain_dbi),
                                                ("--feeder-loss-db", args.feeder_loss_db)) if value is None]
            if missing:
                raise ValueError(f"{', '.join(missing)} required: a site never inherits RF assumptions")
            options["antenna_gain_ddbi"] = tenths(args.antenna_gain_dbi, "--antenna-gain-dbi")
            options["feeder_loss_ddb"] = tenths(args.feeder_loss_db, "--feeder-loss-db")
            defaults = {"network": 1, "gateway": 1, "revoked": [], "interval": DEFAULT_INTERVAL_MS,
                        "payload_bytes": DEFAULT_PAYLOAD_BYTES, "workload": "synthetic", "band_filter": False}
            settings = {name: defaults[name] if value is None else value for name, value in options.items()}
            settings["revoked"] = set(settings["revoked"])
        directory = args.out
        count = provision(directory, settings.pop("network"), settings.pop("gateway"), settings.pop("clients"),
                          settings.pop("revoked"), settings.pop("interval"), binary=args.bin,
                          previous=args.previous, reinstate=args.reinstate,
                          gateway_session_floor=args.gateway_session_floor, **settings)
    except (OSError, RuntimeError, ValueError) as error:
        parser.exit(1, f"Provisioning stopped: {error}\n")
    kind = "NVS images" if args.bin else "CSV files"
    print(f"Created one Gateway and {count} Client {kind} and {MANIFEST} in the private output directory.")
    print(f"Role records: schema {CONFIG_SCHEMA}, {settings['frequency_khz']} kHz, {settings['tx_power_dbm']} dBm, "
          f"{settings['payload_bytes']} B payload ceiling, {settings['workload']} Client workload.")
    print(f"Regional RF profile {settings['rf_profile']}: antenna {settings['antenna_gain_ddbi'] / 10:.1f} dBi, "
          f"feeder {settings['feeder_loss_ddb'] / 10:.1f} dB. Confirm the site's permitted frequency, EIRP and "
          "airtime before transmitting.")


if __name__ == "__main__":
    main()
