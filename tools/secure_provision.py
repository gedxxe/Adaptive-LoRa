# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
"""Generate offline, per-board NVS images for the alora_nvs partition of the firmware."""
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
MAX_NODE_ID = 65534
MIN_INTERVAL_MS = 1000
MAX_INTERVAL_MS = 3600000
PARTITION_LABEL = "alora_nvs"  # Dedicated partition in partitions.csv (ADR-057).
NVS_SIZE = 0x5000  # Size of alora_nvs in the supported Heltec 8 MB layout.

# Role record schema 3 and the limits that the firmware enforces. The
# consistency checker compares each value with its header in include/ and
# src/ (docs/en/CONFIGURATION.md), and the regional profiles with
# include/regional_profiles.h.
CONFIG_SCHEMA = 3
CONFIG_MAGIC = 0x4344464D
BANDWIDTH_KHZ = regional_profiles.BANDWIDTH_HZ // 1000
MIN_TX_POWER_DBM = regional_profiles.MIN_TX_POWER_DBM
MAX_TX_POWER_DBM = regional_profiles.MAX_TX_POWER_DBM
MIN_PAYLOAD_BYTES = 7  # The 6 B record header and one byte. The board refuses less at start.
MAX_PAYLOAD_BYTES = 64
SYNTHETIC_SAMPLE_BYTES = 32
DEFAULT_PAYLOAD_BYTES = 32
DEFAULT_INTERVAL_MS = 3000
WORKLOADS = {"application": 0, "synthetic": 1}
HALF_CHANNEL_KHZ = (BANDWIDTH_KHZ * 1000 + 1999) // 2000  # Rounded up, as in board_profile.h.
MIN_FREQUENCY_KHZ = regional_profiles.BOARD_BAND_LOW_KHZ + HALF_CHANNEL_KHZ
MAX_FREQUENCY_KHZ = regional_profiles.BOARD_BAND_HIGH_KHZ - HALF_CHANNEL_KHZ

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
                frequency_khz, tx_power_dbm, band_filter=False,
                payload_bytes=DEFAULT_PAYLOAD_BYTES, workload="application"):
    """The 36-byte schema 3 role record, as device_config.cpp encodes it."""
    validate_role(role, network, node, gateway, interval, frequency_khz, tx_power_dbm, payload_bytes,
                  workload, rf_profile, antenna_gain_ddbi, feeder_loss_ddb, band_filter)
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


def validate_role(role, network, node, gateway, interval, frequency_khz, tx_power_dbm, payload_bytes,
                  workload, rf_profile, antenna_gain_ddbi, feeder_loss_ddb, band_filter):
    values = (role, network, node, gateway, interval, frequency_khz, tx_power_dbm, payload_bytes,
              antenna_gain_ddbi, feeder_loss_ddb)
    if any(type(value) is not int for value in values) or type(band_filter) is not bool:
        raise ValueError("role settings must use integer values and a boolean band_filter")
    if (role not in (1, 2) or not 1 <= network <= 65535 or not 1 <= gateway <= MAX_NODE_ID
            or not 1 <= node <= MAX_NODE_ID or (node == gateway) != (role == 1)):
        raise ValueError("role or board identity is invalid")
    if not MIN_INTERVAL_MS <= interval <= MAX_INTERVAL_MS:
        raise ValueError("sampling interval is out of bounds")
    if not MIN_FREQUENCY_KHZ <= frequency_khz <= MAX_FREQUENCY_KHZ:
        raise ValueError("frequency is out of bounds for this board")
    if not MIN_TX_POWER_DBM <= tx_power_dbm <= MAX_TX_POWER_DBM:
        raise ValueError("TX power is out of bounds for this board")
    if not MIN_PAYLOAD_BYTES <= payload_bytes <= MAX_PAYLOAD_BYTES:
        raise ValueError(f"payload ceiling must lie between {MIN_PAYLOAD_BYTES} and {MAX_PAYLOAD_BYTES} B")
    if not isinstance(workload, str) or workload not in WORKLOADS:
        raise ValueError("unknown workload")
    if role == 2 and workload == "synthetic" and payload_bytes < SYNTHETIC_SAMPLE_BYTES:
        raise ValueError("synthetic sample exceeds the payload ceiling")
    if not isinstance(rf_profile, str) or rf_profile not in regional_profiles.PROFILES:
        raise ValueError("a known regional RF profile is required")
    revision = regional_profiles.PROFILES[rf_profile]["revision"]
    reason = regional_profiles.check(rf_profile, revision, frequency_khz, tx_power_dbm, antenna_gain_ddbi,
                                     feeder_loss_ddb, band_filter, role == 1)
    if reason:
        name = "Gateway" if role == 1 else "Client"
        raise ValueError(f"the {name} record fails the regional RF profile {rf_profile}: {reason}")


def validate_settings(network, gateway, clients, revoked, interval, frequency_khz, tx_power_dbm, payload_bytes,
                      workload, rf_profile, antenna_gain_ddbi, feeder_loss_ddb, band_filter=False):
    """The firmware's validation rules for every board of one network."""
    if type(clients) is not int or not 1 <= clients <= MAX_CLIENTS:
        raise ValueError("client count is out of bounds")
    args = (interval, frequency_khz, tx_power_dbm, payload_bytes, workload, rf_profile,
            antenna_gain_ddbi, feeder_loss_ddb, band_filter)
    validate_role(1, network, gateway, gateway, *args)
    ids = registry(gateway, clients)
    validate_role(2, network, ids[0], gateway, *args)
    if (any(type(node) is not int for node in revoked) or not revoked.issubset(ids)
            or len(revoked) == clients):
        raise ValueError("revocation must leave at least one registered Client")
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
    if (not isinstance(profile, dict) or type(profile.get("profile_version")) is not int
            or profile["profile_version"] != PROFILE_VERSION):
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
    values = {"network": settings["network"], "gateway": settings["gateway"], "clients": settings["clients"],
            "revoked": set(revoke), "interval": settings["interval_ms"], "frequency_khz": settings["frequency_khz"],
            "tx_power_dbm": settings["tx_power_dbm"], "payload_bytes": settings["payload_bytes"],
            "workload": settings["workload"], "rf_profile": settings["rf_profile"],
            "antenna_gain_ddbi": tenths(settings["antenna_gain_dbi"], "antenna_gain_dbi"),
            "feeder_loss_ddb": tenths(settings["feeder_loss_db"], "feeder_loss_db"),
            "band_filter": settings["band_filter"]}
    validate_settings(**values)
    return values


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
    except OSError as error:
        raise ValueError(f"cannot open {MANIFEST}") from error
    if (not isinstance(manifest, dict) or type(manifest.get("format")) is not int
            or manifest["format"] not in (LEGACY_MANIFEST_FORMAT, MANIFEST_FORMAT)):
        raise ValueError(f"{MANIFEST} has an unsupported format")
    ancestors = manifest.get("ancestors")
    generation = manifest.get("generation")
    sequence = manifest.get("sequence")
    if (not isinstance(ancestors, list) or type(sequence) is not int or sequence != len(ancestors) + 1
            or any(not isinstance(tag, str) or not re.fullmatch("[0-9a-f]{16}", tag)
                   for tag in (generation, *ancestors))
            or len(set(ancestors)) != len(ancestors) or generation in ancestors):
        raise ValueError(f"{MANIFEST} has invalid generation lineage")
    for field, upper in (("network", 65535), ("gateway", MAX_NODE_ID)):
        value = manifest.get(field)
        if type(value) is not int or not 1 <= value <= upper:
            raise ValueError(f"{MANIFEST} has an invalid {field} ID")
    for field in ("clients", "revoked"):
        ids = manifest.get(field)
        if (not isinstance(ids, list) or len(ids) > MAX_CLIENTS
                or any(type(node) is not int or not 1 <= node <= MAX_NODE_ID for node in ids)):
            raise ValueError(f"{MANIFEST} has invalid Client IDs")
    images = manifest.get("images")
    if not isinstance(images, dict) or not images or any(
            not re.fullmatch(r"(?:gateway|client)-[0-9]+\.(?:bin|csv)", name)
            or not isinstance(digest, str) or not re.fullmatch("[0-9a-f]{64}", digest)
            for name, digest in images.items()):
        raise ValueError(f"{MANIFEST} has invalid image digests")
    if manifest["format"] == MANIFEST_FORMAT:
        profile = manifest.get("network_profile")
        fields = {"frequency_khz", "tx_power_dbm", "payload_bytes", "regional_profile_id"}
        if not isinstance(profile, dict) or profile.keys() != fields:
            raise ValueError(f"{MANIFEST} has an invalid network profile")
        network_profile_digest(profile)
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


def provision(directory, network, gateway, clients, revoked, interval, *, frequency_khz, tx_power_dbm, rf_profile,
              antenna_gain_ddbi, feeder_loss_ddb, binary=False, payload_bytes=DEFAULT_PAYLOAD_BYTES,
              workload="synthetic", band_filter=False, previous=None, reinstate=(), gateway_session_floor=None):
    revoked, reinstate = tuple(revoked), tuple(reinstate)
    if any(type(node) is not int for node in (*revoked, *reinstate)):
        raise ValueError("revocations and reinstatements must use integer Client IDs")
    revoked, reinstate = set(revoked), set(reinstate)
    ids = validate_settings(network, gateway, clients, revoked, interval, frequency_khz, tx_power_dbm,
                            payload_bytes, workload, rf_profile, antenna_gain_ddbi, feeder_loss_ddb, band_filter)
    lineage = {"sequence": 1, "ancestors": []}
    if previous is not None:
        # Revocations carry forward, also those outside a smaller registry, which can
        # grow again. Only an explicit --reinstate lifts one.
        earlier = load_manifest(previous)
        if (earlier.get("network"), earlier.get("gateway")) != (network, gateway):
            raise ValueError("the previous generation belongs to another network or Gateway")
        if not reinstate.issubset(set(earlier.get("revoked", []))):
            raise ValueError("--reinstate names a Client that the previous generation did not revoke")
        revoked |= set(earlier.get("revoked", [])) - reinstate
        lineage = {"sequence": int(earlier["sequence"]) + 1,
                   "ancestors": list(earlier["ancestors"]) + [earlier["generation"]]}
    elif reinstate:
        raise ValueError("--reinstate needs --previous")
    if gateway_session_floor is not None and (type(gateway_session_floor) is not int or
                                              not 0 <= gateway_session_floor < 0xFFFFFFFF):
        raise ValueError("the Gateway session floor must lie between 0 and 4294967294")
    if revoked.issuperset(ids):
        raise ValueError("revocation must leave at least one registered Client")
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
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--out", type=Path, help="new directory on protected offline storage")
    action.add_argument("--check", action="store_true", help="validate site and network settings without generating keys")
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
        if args.check:
            if args.bin or args.previous or args.reinstate or args.gateway_session_floor is not None:
                raise ValueError("--check validates the site settings only")
            validate_settings(**settings)
            print("PASS: offline deployment settings. RF authorization and physical acceptance remain pending.")
            return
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
