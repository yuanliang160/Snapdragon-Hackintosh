#!/usr/bin/env python3
# Stage 5 W4: pack the WCN7850 firmware into a DarwinBoot addon (<kernel>.gpuaddon) for X1EWifi.
#
# DarwinBoot only checks "NGPUADD2" at 0 and the total size (u64) at 16, then publishes the payload's
# physical range as /chosen/memory-map/GpuAddon (the ADT needs the placeholder: build_x1e_adt.py --addon).
# Layout (ours): "NGPUADD2" | "X1EW" | u32 count | u64 total | count x {char name[48]; u64 off; u64 size} | blobs (4 KiB aligned).
#
# The firmware is Qualcomm's, taken from the build host's linux-firmware: the output lives only in build/
# and on the lab ESP, never in git, never distributed.
#
# W5 extras (both optional, both only in build/ and on the lab ESP):
#   --bundle DIR  (default build/stage5-wifi/bundle, from build-supplicant-macos.sh): x1e-wpa_supplicant,
#                 org.x1e.wifi.supplicant.plist, x1e-wifi-install.sh; X1EWifi serves them read-only as
#                 sysctl debug.x1e_wifi_{supplicant,plist,install} so the target can install the supplicant without network.
#   --join FILE   (default build/stage5-wifi/join.txt): network name on line 1, WPA2 passphrase on line 2, written by the
#                 user. X1EWifi joins that network once the supplicant is on the control socket; never logged, never
#                 exposed through sysctl. The lab ESP then holds the key in plain text: delete the file when done.
import argparse
import struct
import subprocess
import sys
from pathlib import Path

FILES = ("amss.bin", "m3.bin", "board-2.bin")
BT_FILES = ("hmtbtfw20.tlv", "hmtnv20.b112", "hmtnv20.bin")
BUNDLE = ("x1e-wpa_supplicant", "org.x1e.wifi.supplicant.plist", "x1e-wifi-install.sh")
ROOT = Path(__file__).resolve().parents[2]


def read_firmware(path: Path):
    if path.is_file():
        return path.read_bytes()
    zst = path.with_name(path.name + ".zst")
    if zst.is_file():
        try:
            from compression import zstd as _py_zstd
            return _py_zstd.decompress(zst.read_bytes())
        except ImportError:
            return subprocess.check_output(["zstd", "-dc", str(zst)])
    return None


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--fw-dir", type=Path, default=Path("/lib/firmware/ath12k/WCN7850/hw2.0"))
    ap.add_argument("--bt-fw-dir", type=Path, default=Path("/lib/firmware/qca"))
    ap.add_argument("--bundle", type=Path, default=ROOT / "build/stage5-wifi/bundle")
    ap.add_argument("--join", type=Path, default=ROOT / "build/stage5-wifi/join.txt")
    ap.add_argument("--usb4-uc", action="store_true", help="include verified local build/usb4/x1e-usb4-uc.bin")
    ap.add_argument("output", type=Path)
    a = ap.parse_args()
    blobs = []
    for n in FILES:
        p = a.fw_dir / n
        data = read_firmware(p)
        if not data:
            raise SystemExit(f"ERROR: required Wi-Fi firmware missing or empty: {p} (also checked {p}.zst)")
        blobs.append((n, data))
    for n in BT_FILES:
        p = a.bt_fw_dir / n
        data = read_firmware(p)
        if data:
            blobs.append((n, data))
        else:
            print(f"note: optional BT firmware missing: {p} (also checked {p}.zst)")
    if all((a.bundle / n).is_file() for n in BUNDLE):
        blobs += [(n, (a.bundle / n).read_bytes()) for n in BUNDLE]
    else:
        print(f"note: no supplicant bundle in {a.bundle} (run tools/stage5-wifi/build-supplicant-macos.sh)")
    if a.join.is_file():
        lines = a.join.read_bytes().splitlines()
        assert len(lines) >= 1 and 1 <= len(lines[0]) <= 32, "join.txt: line 1 must be the network name (1-32 bytes)"
        assert len(lines) < 2 or len(lines[1]) == 0 or 8 <= len(lines[1]) <= 63, "join.txt: passphrase must be 8-63 chars"
        blobs.append(("join.txt", a.join.read_bytes()))
    if a.usb4_uc:
        sys.path.insert(0, str(ROOT / "tools/usb4"))
        from firmware import DEST, verified
        try:
            blobs.append((DEST.name, verified(DEST.read_bytes())))
        except (OSError, ValueError) as exc:
            ap.error(f"USB4 firmware unavailable: {exc}")
    if len(blobs) > 16:
        ap.error("exceeds X1EWifi addon blob limit (16)")
    header = 24 + 64 * len(blobs)
    at = (header + 4095) & ~4095
    entries, body = [], bytearray()
    for name, data in blobs:
        entries.append(struct.pack("<48sQQ", name.encode(), at + len(body), len(data)))
        body += data
        body += bytes((-len(body)) % 4096)
    total = at + len(body)
    out = bytearray(b"NGPUADD2" + b"X1EW" + struct.pack("<IQ", len(blobs), total))
    out += b"".join(entries)
    out += bytes(at - len(out))
    out += body
    assert len(out) == total and total <= 64 << 20
    a.output.write_bytes(out)
    print(f"wrote {a.output}: {total} bytes, " + ", ".join(f"{n} {len(d)}" for n, d in blobs if n != "join.txt")
          + (", join.txt (contents not shown)" if any(n == "join.txt" for n, _ in blobs) else ""))


if __name__ == "__main__":
    main()
