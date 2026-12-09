# SPDX-License-Identifier: GPL-3.0-only
"""Generate offline, per-board NVS images for the alora_nvs partition of the wire-v7 image."""
import argparse
import csv
from io import BytesIO
import json
import os
from pathlib import Path
import secrets
import struct

from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat


DEVICE_NAMESPACE = "alora_v7cfg"
MAX_CLIENTS = 128
PARTITION_LABEL = "alora_nvs"  # Dedicated partition in partitions.csv (ADR-057).
NVS_SIZE = 0x5000  # Size of alora_nvs in the supported Heltec 8 MB layout.

# Role record schema 2 and the limits that the firmware enforces. The
# consistency checker compares each value with its header in include/ and
# src/ (docs/en/CONFIGURATION.md).
CONFIG_SCHEMA = 2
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

# A deployment profile describes one network. It holds no secrets.
PROFILE_VERSION = 1
PROFILE_REQUIRED = ("network", "gateway", "clients", "frequency_khz", "tx_power_dbm")
PROFILE_DEFAULTS = {"revoke": [], "interval_ms": DEFAULT_INTERVAL_MS, "payload_bytes": DEFAULT_PAYLOAD_BYTES,
                    "workload": "synthetic"}


def registry(gateway, clients):
    return [i + (2 if i + 1 >= gateway else 1) for i in range(clients)]


def config_blob(role, network, node, gateway, interval, *, frequency_khz=DEFAULT_FREQUENCY_KHZ,
                tx_power_dbm=DEFAULT_TX_POWER_DBM, payload_bytes=DEFAULT_PAYLOAD_BYTES, workload="application"):
    """The 32-byte schema 2 role record, as device_config.cpp encodes it."""
    body = struct.pack("<IHBBHHHBBIIbBBB", CONFIG_MAGIC, CONFIG_SCHEMA, role, WORKLOADS[workload], network, node,
                       gateway, payload_bytes, 0, interval, frequency_khz, tx_power_dbm, 0, 0, 0)
    checksum = 2166136261
    for byte in body:
        checksum = ((checksum ^ byte) * 16777619) & 0xFFFFFFFF
    return body + struct.pack("<I", checksum)


def validate_settings(network, gateway, clients, revoked, interval, frequency_khz, tx_power_dbm, payload_bytes,
                      workload):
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
    return ids


def load_profile(path):
    """Read a deployment profile; unknown or missing fields stop the run."""
    try:
        profile = json.loads(Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        raise ValueError(f"cannot read the deployment profile: {error}") from error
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
    return {"network": settings["network"], "gateway": settings["gateway"], "clients": settings["clients"],
            "revoked": set(revoke), "interval": settings["interval_ms"], "frequency_khz": settings["frequency_khz"],
            "tx_power_dbm": settings["tx_power_dbm"], "payload_bytes": settings["payload_bytes"],
            "workload": settings["workload"]}


def credential_blob(role, network, node, gateway, clients, generation, key_material):
    return struct.pack("<4sBHHHB", b"AL07", role, network, gateway, node, clients) + generation + key_material


def board_entries(device, credential):
    return (
        (DEVICE_NAMESPACE, "namespace", "", ""),
        ("device", "data", "hex2bin", device.hex()),
        ("alora_sec", "namespace", "", ""),
        ("v7", "data", "hex2bin", credential.hex()),
    )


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


def write_board(path, device, credential, generator=None):
    entries = board_entries(device, credential)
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
              payload_bytes=DEFAULT_PAYLOAD_BYTES, workload="synthetic"):
    ids = validate_settings(network, gateway, clients, revoked, interval, frequency_khz, tx_power_dbm,
                            payload_bytes, workload)
    radio = {"frequency_khz": frequency_khz, "tx_power_dbm": tx_power_dbm, "payload_bytes": payload_bytes}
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
    write_board(directory / f"gateway-{gateway}.{suffix}", config_blob(1, network, gateway, gateway, interval, **radio),
                credential_blob(1, network, gateway, gateway, clients, generation, gateway_keys), generator)
    for node, pair_key in credentials.items():
        write_board(directory / f"client-{node}.{suffix}",
                    config_blob(2, network, node, gateway, interval, workload=workload, **radio),
                    credential_blob(2, network, node, gateway, clients, generation, verifying + pair_key), generator)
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
    network.add_argument("--frequency-khz", type=int, help=f"default {DEFAULT_FREQUENCY_KHZ}, provisional")
    network.add_argument("--tx-power-dbm", type=int, help=f"default {DEFAULT_TX_POWER_DBM}")
    network.add_argument("--payload-bytes", type=int, help=f"default {DEFAULT_PAYLOAD_BYTES}")
    network.add_argument("--workload", choices=sorted(WORKLOADS), help="Client sample source, default synthetic")
    parser.add_argument("--bin", action="store_true", help="write ready-to-install NVS images instead of CSV")
    args = parser.parse_args(argv)
    options = {"network": args.network, "gateway": args.gateway, "clients": args.clients, "revoked": args.revoke,
               "interval": args.interval_ms, "frequency_khz": args.frequency_khz, "tx_power_dbm": args.tx_power_dbm,
               "payload_bytes": args.payload_bytes, "workload": args.workload}
    try:
        if args.profile:
            given = sorted(name for name, value in options.items() if value is not None)
            if given:
                raise ValueError(f"--profile replaces the network options; remove {', '.join(given)}")
            settings = load_profile(args.profile)
        else:
            if args.clients is None:
                raise ValueError("--clients or --profile is required")
            defaults = {"network": 1, "gateway": 1, "revoked": [], "interval": DEFAULT_INTERVAL_MS,
                        "frequency_khz": DEFAULT_FREQUENCY_KHZ, "tx_power_dbm": DEFAULT_TX_POWER_DBM,
                        "payload_bytes": DEFAULT_PAYLOAD_BYTES, "workload": "synthetic"}
            settings = {name: defaults[name] if value is None else value for name, value in options.items()}
            settings["revoked"] = set(settings["revoked"])
        directory = args.out
        count = provision(directory, settings.pop("network"), settings.pop("gateway"), settings.pop("clients"),
                          settings.pop("revoked"), settings.pop("interval"), binary=args.bin, **settings)
    except (OSError, RuntimeError, ValueError) as error:
        parser.exit(1, f"Provisioning stopped: {error}\n")
    kind = "NVS images" if args.bin else "CSV files"
    print(f"Created one Gateway and {count} Client {kind} in the private output directory.")
    print(f"Role records: schema {CONFIG_SCHEMA}, {settings['frequency_khz']} kHz, {settings['tx_power_dbm']} dBm, "
          f"{settings['payload_bytes']} B payload ceiling, {settings['workload']} Client workload.")


if __name__ == "__main__":
    main()
