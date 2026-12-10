#!/usr/bin/env python3
"""Verify user-supplied SPI flash ROMs and extract build inputs.

Reads user-supplied SPI NOR flash dumps from roms/<target>.bin, verifies their
lengths and SHA-256 digests against roms.sha256, carves raw code slices into
build/roms/<target>.code, and extracts non-redistributable per-ROM assets into
assets/<target>/ (hdcp_keys.h and, for z6, osd_logo.bin).

Zero external dependencies (Python 3 stdlib only).
"""

from __future__ import annotations

import argparse
import hashlib
import os
import sys
from pathlib import Path
from typing import Dict, List, Optional, Tuple


ROOT = Path(__file__).resolve().parent.parent

# Per-target flash container layout and asset extraction offsets (flash file offsets).
SPEC: Dict[str, Dict[str, object]] = {
    "ms2131": {
        "flash_size": 63339,
        "flash_sha256": "609f8394bfa6b7e2d60d6dc792cb7518ea595bb9793fb5c5eaf55df91cdd1893",
        "code_off": 0x30,
        "code_size": 63287,
        "code_sha256": "82d6a6464256977b90fb2173c3bf93b9733d91e9a89610d332152d246ba53d38",
        "ksv_off": 0xF4B6,
        "keys_off": 0xF4BB,
    },
    "lib2027": {
        "flash_size": 64010,
        "flash_sha256": "30cef6c74b5f922bf1d6c5e3db9d0f64683954f0fc99260c0369793041383178",
        "code_off": 0x30,
        "code_size": 63958,
        "code_sha256": "6bccceddf81185588e6fd2787a470b441341238ebd72ab1ffae89d37cea290ac",
        "ksv_off": 0xF755,
        "keys_off": 0xF75A,
    },
    "b31s": {
        "flash_size": 98356,
        "flash_sha256": "e253802c6b22e775f8eae8814f9f586ab8a79caaab8bb70d7a05bde4c2deebae",
        "code_off": 0x30,
        "code_size": 0x18000,
        "code_sha256": "b359be1f2d698094f4eed92da26ef0c27c0086546ab9185beae9ff234c210a53",
        "ksv_off": 0x212E,
        "keys_off": 0x2137,
        "code_ksv_off": 0x24DE,
        "code_keys_off": 0x24E3,
    },
    "b30s": {
        "flash_size": 98356,
        "flash_sha256": "69dd471f9d7e283e0220782a6692907dae8f6871d6a5a3d6d170415abea140cc",
        "code_off": 0x30,
        "code_size": 0x18000,
        "code_sha256": "952bc76031b16a35abadcf9246ca0843dd198e2cdff3cacca546bce80fca67c4",
        "ksv_off": 0x1DCD,
        "keys_off": 0x1DD6,
    },
    "z6": {
        "flash_size": 116736,
        "flash_sha256": "3ce4b42689979d86e3c51f1a8e3cd666ab57141f1756ef82ac0b0bc234feaf5c",
        "code_off": 0x30,
        "code_size": 0x18000,
        "code_sha256": "324de1bbd86495513349467296d7b8e130bf44dfc1b32eee91452cfe4779e73d",
        "ksv_off": 0x20E4,
        "keys_off": 0x20ED,
        "code_ksv_off": 0x24A1,
        "code_keys_off": 0x24A6,
        "osd_off": 0x1A000,
        "osd_size": 0x2800,
    },
}


def sha256_hex(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def fmt_c_array(name: str, data: bytes, per_line: int = 12) -> str:
    lines: List[str] = [f"#define {name} {{ \\"]
    for i in range(0, len(data), per_line):
        chunk = data[i : i + per_line]
        hexes = ", ".join(f"0x{b:02X}" for b in chunk)
        comma = "," if i + per_line < len(data) else ""
        lines.append(f"    {hexes}{comma} \\")
    lines.append("}")
    return "\n".join(lines)


def write_if_changed(path: Path, content: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.is_file() and path.read_bytes() == content:
        return
    path.write_bytes(content)


def verify_sha256_manifest() -> Dict[str, str]:
    manifest = ROOT / "roms.sha256"
    out: Dict[str, str] = {}
    if not manifest.is_file():
        return out
    for raw in manifest.read_text(encoding="ascii").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split()
        if len(parts) >= 2:
            digest, rel = parts[0].lower(), parts[1]
            name = Path(rel).stem
            out[name] = digest
    return out


def process_target(name: str, roms_dir: Path, strict: bool) -> Tuple[str, Optional[str]]:
    cfg = SPEC[name]
    rom_path = roms_dir / f"{name}.bin"
    if not rom_path.is_file():
        if strict:
            return "FAIL", f"missing {rom_path.relative_to(ROOT)}"
        return "SKIP", f"not present ({rom_path.relative_to(ROOT)})"

    raw = rom_path.read_bytes()
    exp_size = int(cfg["flash_size"])
    exp_sha = str(cfg["flash_sha256"])
    got_sha = sha256_hex(raw)
    if len(raw) != exp_size:
        return "FAIL", f"size mismatch: got {len(raw)} B, expected {exp_size} B"
    if got_sha != exp_sha:
        return "FAIL", f"sha256 mismatch: got {got_sha}, expected {exp_sha}"

    code_off = int(cfg["code_off"])
    code_size = int(cfg["code_size"])
    code = raw[code_off : code_off + code_size]
    if sha256_hex(code) != str(cfg["code_sha256"]):
        return "FAIL", "carved code sha256 mismatch"

    code_out = ROOT / "build" / "roms" / f"{name}.code"
    write_if_changed(code_out, code)

    ksv_off = int(cfg["ksv_off"])
    keys_off = int(cfg["keys_off"])
    ksv = raw[ksv_off : ksv_off + 5]
    keys = raw[keys_off : keys_off + 280]

    header_parts = [
        f"/* Generated by tools/setup_roms.py from user-supplied roms/{name}.bin.",
        " * Do not commit this file.",
        " */",
        fmt_c_array("HDCP_KSV", ksv, per_line=5),
        "",
        fmt_c_array("HDCP_KEYS", keys, per_line=12),
    ]
    if "code_ksv_off" in cfg:
        cksv_off = int(cfg["code_ksv_off"])
        ckeys_off = int(cfg["code_keys_off"])
        cksv = raw[cksv_off : cksv_off + 5]
        ckeys = raw[ckeys_off : ckeys_off + 280]
        header_parts.extend(
            [
                "",
                fmt_c_array("HDCP_CODE_KSV", cksv, per_line=5),
                "",
                fmt_c_array("HDCP_CODE_KEYS", ckeys, per_line=12),
            ]
        )
    header_bytes = ("\n".join(header_parts) + "\n").encode("ascii")
    hdr_out = ROOT / "assets" / name / "hdcp_keys.h"
    write_if_changed(hdr_out, header_bytes)

    extras: List[str] = [f"assets/{name}/hdcp_keys.h"]
    if "osd_off" in cfg:
        osd_off = int(cfg["osd_off"])
        osd_size = int(cfg["osd_size"])
        osd = raw[osd_off : osd_off + osd_size]
        osd_out = ROOT / "assets" / name / "osd_logo.bin"
        write_if_changed(osd_out, osd)
        extras.append(f"assets/{name}/osd_logo.bin")

    return "OK", f"verified {exp_size} B -> build/roms/{name}.code, {', '.join(extras)}"


def main(argv: Optional[List[str]] = None) -> int:
    ap = argparse.ArgumentParser(
        description="Verify user-supplied ROM dumps and extract build assets."
    )
    ap.add_argument(
        "--target",
        action="append",
        choices=sorted(SPEC),
        help="Target to set up (repeatable; default: all targets)",
    )
    ap.add_argument(
        "--roms-dir",
        default=str(ROOT / "roms"),
        help="Directory holding <target>.bin flash dumps (default: roms/)",
    )
    ap.add_argument(
        "--strict",
        action="store_true",
        help="Fail if any selected ROM file is missing",
    )
    args = ap.parse_args(argv)

    manifest = verify_sha256_manifest()
    for name, digest in manifest.items():
        if name in SPEC and SPEC[name]["flash_sha256"] != digest:
            print(f"ERROR: roms.sha256 disagrees with SPEC for {name}", file=sys.stderr)
            return 1

    roms_dir = Path(args.roms_dir).resolve()
    targets = args.target or ["ms2131", "lib2027", "b31s", "b30s", "z6"]
    strict = args.strict or bool(args.target)

    ok_count = 0
    fail_count = 0
    for name in targets:
        status, msg = process_target(name, roms_dir, strict=strict)
        print(f"{status:<4} {name:<8} {msg}")
        if status == "OK":
            ok_count += 1
        elif status == "FAIL":
            fail_count += 1

    if fail_count:
        return 1
    if ok_count == 0:
        print(
            "No ROM files found in roms/. Place your dumped SPI flash images in roms/ "
            "(see roms.sha256) and re-run.",
            file=sys.stderr,
        )
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
