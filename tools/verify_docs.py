#!/usr/bin/env python3
"""Verify hardware documentation under docs/ and repository hygiene.

Checks:
  1. Pure 7-bit ASCII (rejects UTF-8 emoji, em dashes, smart quotes, control bytes)
     and LF only (0 CR).
  2. No broken relative Markdown links (including optional #anchor check).
  3. Every cited repo path in docs/*.md (src/, tools/, targets/, data/, docs/)
     exists, and any :L1 or :L1-L2 line range is within [1, file_line_count].
  4. Register tables match tracked data/regs/ms213x-names.tsv,
     data/regs/ms213xs-names.tsv, src/ms2131*/ms213x_regs.h, and
     src/ms2131*/dwc3.h (catching wrong addresses and non-S/S mixups).
  5. Optional --hygiene pass checks across all tracked files:
       - pure 7-bit ASCII and LF-only
       - zero forbidden binary/ROM/datasheet/build files tracked in git
       - zero leaked HDCP 1.x keys, bench serials, personal paths, or Keil license banners

Zero external dependencies (Python 3 stdlib only).
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
import unicodedata
from pathlib import Path
from typing import Dict, List, Optional, Set, Tuple


DEFINE_RE = re.compile(r"^\s*#define\s+([A-Z][A-Z0-9_]+)\s+0[xX]([0-9A-Fa-f]{2,4})\b")
LINK_RE = re.compile(r"(?<!!)\[[^\]]+\]\(([^)\s]+)(?:\s+\"[^\"]*\")?\)")
BACKTICK_RE = re.compile(r"`([^`\n]+)`")
REPO_PATH_RE = re.compile(
    r"^(src|tools|targets|data|docs)/[A-Za-z0-9._/\-]+"
    r"(?::L?(\d+)(?:-L?(\d+))?|#L(\d+)(?:-L(\d+))?)?$"
)
HEX4_RE = re.compile(r"\b0[xX]([0-9A-Fa-f]{4})\b")
SFR_HEX_RE = re.compile(r"\b(?:SFR\s+)?0[xX]([0-9A-Fa-f]{2})\b")
MACRO_RE = re.compile(r"\b([A-Z][A-Z0-9_]{2,})\b")
HEADING_RE = re.compile(r"^(#{1,6})\s+(.*)$")

REGDB_TSV_PATHS: Tuple[Tuple[str, bool], ...] = (
    ("data/regs/ms213x-names.tsv", False),
    ("data/regs/ms213xs-names.tsv", True),
)
REGDB_HEADER_PATHS: Tuple[Tuple[str, bool], ...] = (
    ("src/ms2131/ms213x_regs.h", False),
    ("src/ms2131s/ms213x_regs.h", True),
    ("src/ms2130s/ms213x_regs.h", True),
)
REGDB_DWC3_PATHS: Tuple[str, ...] = (
    "src/ms2131/dwc3.h",
    "src/ms2131s/dwc3.h",
)

FORBIDDEN_EXTS = frozenset(
    {
        ".a",
        ".bin",
        ".bz2",
        ".code",
        ".elf",
        ".exe",
        ".gif",
        ".gz",
        ".h386",
        ".hex",
        ".ico",
        ".ihx",
        ".jpeg",
        ".jpg",
        ".lib",
        ".log",
        ".lst",
        ".m51",
        ".map",
        ".o",
        ".obj",
        ".pdf",
        ".png",
        ".pyc",
        ".raw",
        ".rel",
        ".rom",
        ".so",
        ".tar",
        ".wasm",
        ".webp",
        ".xz",
        ".zip",
    }
)

FORBIDDEN_BASENAMES = frozenset({"hdcp_keys.h", "osd_logo.bin"})

# Patterns that must never appear in any tracked file (checked in --hygiene).
LEAK_PATTERNS: Tuple[Tuple[str, re.Pattern[str]], ...] = (
    ("HDCP keyset 1 KSV", re.compile(r"(?:0x)?C5[,\s]+(?:0x)?E3[,\s]+(?:0x)?7E", re.I)),
    ("HDCP keyset 1 key", re.compile(r"(?:0x)?FD[,\s]+(?:0x)?36[,\s]+(?:0x)?27", re.I)),
    ("HDCP keyset 2 KSV", re.compile(r"(?:0x)?DA[,\s]+(?:0x)?8E[,\s]+(?:0x)?0B", re.I)),
    ("HDCP keyset 2 key", re.compile(r"(?:0x)?9F[,\s]+(?:0x)?1A[,\s]+(?:0x)?48", re.I)),
    ("bench serial", re.compile(r"\b(?:34987928|82978943)\b")),
    ("personal path", re.compile(r"/home/|/Users/|/tmp/claude")),
    ("Keil license key ref", re.compile(r"\bLIC0\b")),
    ("Keil copyright banner", re.compile(r"ARM Limited")),
)


def describe_non_ascii(bline: bytes) -> str:
    """Return a concise classification of the first non-ASCII character on a line."""
    try:
        decoded = bline.decode("utf-8")
    except UnicodeDecodeError:
        for b in bline:
            if b >= 0x80:
                return f"non-ASCII byte 0x{b:02X}"
        return "non-ASCII byte"

    for ch in decoded:
        cp = ord(ch)
        if cp < 0x80:
            continue
        if cp == 0x2014:
            return "em dash U+2014"
        if cp == 0x2013:
            return "en dash U+2013"
        cat = unicodedata.category(ch)
        if cat == "So" or (0x1F000 <= cp <= 0x1FAFF) or (0x2600 <= cp <= 0x27BF):
            return f"emoji/symbol U+{cp:04X}"
        return f"non-ASCII U+{cp:04X}"
    return "non-ASCII byte"


def check_ascii_lf(raw: bytes, rel: str) -> List[str]:
    """Verify pure 7-bit printable ASCII + TAB/LF only (0 CR, 0 emoji, 0 em dash)."""
    errors: List[str] = []
    cr_count = raw.count(b"\r")
    if cr_count:
        errors.append(f"{rel}:1: [ENCODING] found {cr_count} CR byte(s); LF only required")

    non_ascii_lines: List[Tuple[int, str]] = []
    bad_ctrl_lines: List[Tuple[int, int]] = []
    for lineno, bline in enumerate(raw.split(b"\n"), 1):
        for b in bline:
            if b >= 0x80:
                non_ascii_lines.append((lineno, describe_non_ascii(bline)))
                break
            if (b < 0x20 and b not in (0x09, 0x0D)) or b == 0x7F:
                bad_ctrl_lines.append((lineno, b))
                break

    for ln, desc in non_ascii_lines[:10]:
        errors.append(
            f"{rel}:{ln}: [ASCII] {desc} found (pure 7-bit ASCII required; emoji/em-dash disallowed)"
        )
    if len(non_ascii_lines) > 10:
        errors.append(f"{rel}: [ASCII] ... and {len(non_ascii_lines) - 10} more non-ASCII lines")
    for ln, b in bad_ctrl_lines[:10]:
        errors.append(f"{rel}:{ln}: [ASCII] unexpected control byte 0x{b:02X}")
    if len(bad_ctrl_lines) > 10:
        errors.append(f"{rel}: [ASCII] ... and {len(bad_ctrl_lines) - 10} more control-byte lines")
    return errors


def check_leaks(text: str, rel: str) -> List[str]:
    if rel == "tools/verify_docs.py":
        return []
    errors: List[str] = []
    for lineno, line in enumerate(text.splitlines(), 1):
        for label, pat in LEAK_PATTERNS:
            if pat.search(line):
                errors.append(f"{rel}:{lineno}: [LEAK] forbidden {label} pattern matched")
    return errors


def slugify_github(heading: str) -> str:
    text = heading.strip().lower()
    text = re.sub(r"`([^`]+)`", r"\1", text)
    text = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", text)
    out = []
    for ch in text:
        if ch.isalnum() or ch in (" ", "-", "_"):
            out.append("-" if ch == " " else ch)
    return "".join(out)


def extract_headings(path: Path) -> Set[str]:
    slugs: Set[str] = set()
    counts: Dict[str, int] = {}
    in_fence = False
    try:
        lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    except OSError:
        return slugs
    for line in lines:
        if line.lstrip().startswith("```"):
            in_fence = not in_fence
            continue
        if in_fence:
            continue
        m = HEADING_RE.match(line)
        if not m:
            continue
        base = slugify_github(m.group(2))
        if not base:
            continue
        n = counts.get(base, 0)
        counts[base] = n + 1
        slugs.add(base if n == 0 else f"{base}-{n}")
    return slugs


class RegDB:
    def __init__(self, repo_root: Path) -> None:
        self.nons_xdata_by_name: Dict[str, int] = {}
        self.s_xdata_by_name: Dict[str, int] = {}
        self.sfr_by_name: Dict[str, int] = {}
        self.nons_xdata_addrs: Set[int] = set()
        self.s_xdata_addrs: Set[int] = set()
        self.sfr_addrs: Set[int] = set()
        self.dwc3_by_name: Dict[str, int] = {}
        self.missing_sources: List[str] = []

        for rel, is_s in REGDB_TSV_PATHS:
            self._load_tsv(repo_root / rel, rel, is_s=is_s)
        for rel, is_s in REGDB_HEADER_PATHS:
            self._load_header(repo_root / rel, rel, is_s=is_s)
        for rel in REGDB_DWC3_PATHS:
            self._load_dwc3(repo_root / rel, rel)

        for addr in (0xFA, 0xFC, 0xFD, 0xFE, 0xFF):
            self.sfr_addrs.add(addr)
        self.sfr_by_name.setdefault("BANK", 0xFF)

    def _load_tsv(self, path: Path, rel: str, is_s: bool) -> None:
        if not path.is_file():
            self.missing_sources.append(rel)
            return
        for raw in path.read_text(encoding="utf-8", errors="replace").splitlines():
            s = raw.strip()
            if not s or s.startswith("#"):
                continue
            parts = s.split("\t")
            if len(parts) < 4:
                continue
            space = parts[0].strip()
            addr_s = parts[2].strip()
            name = parts[3].strip().upper()
            try:
                addr = int(addr_s, 16)
            except ValueError:
                continue
            if space == "sfr":
                self.sfr_by_name[name] = addr
                self.sfr_addrs.add(addr)
            elif space == "xdata":
                if is_s:
                    self.s_xdata_by_name[name] = addr
                    self.s_xdata_addrs.add(addr)
                else:
                    self.nons_xdata_by_name[name] = addr
                    self.nons_xdata_addrs.add(addr)

    def _load_header(self, path: Path, rel: str, is_s: bool) -> None:
        if not path.is_file():
            self.missing_sources.append(rel)
            return
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            m = DEFINE_RE.match(line)
            if not m:
                continue
            name, hex_s = m.group(1), m.group(2)
            addr = int(hex_s, 16)
            if len(hex_s) == 2 and addr >= 0x80:
                self.sfr_by_name.setdefault(name, addr)
                self.sfr_addrs.add(addr)
            elif len(hex_s) == 4:
                if is_s:
                    self.s_xdata_by_name.setdefault(name, addr)
                    self.s_xdata_addrs.add(addr)
                else:
                    self.nons_xdata_by_name.setdefault(name, addr)
                    self.nons_xdata_addrs.add(addr)

    def _load_dwc3(self, path: Path, rel: str) -> None:
        if not path.is_file():
            self.missing_sources.append(rel)
            return
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            m = DEFINE_RE.match(line)
            if not m:
                continue
            name, hex_s = m.group(1), m.group(2)
            addr = int(hex_s, 16)
            if 0xC000 <= addr <= 0xCFFF:
                self.dwc3_by_name[name] = addr

    def known_name(self, name: str) -> bool:
        return (
            name in self.nons_xdata_by_name
            or name in self.s_xdata_by_name
            or name in self.sfr_by_name
            or name in self.dwc3_by_name
        )


def is_valid_mmio_addr(addr: int) -> bool:
    return (
        (0xC000 <= addr <= 0xCFFF)
        or (0xD090 <= addr <= 0xD2FF)
        or (0xDF00 <= addr <= 0xDFFF)
        or (0xE000 <= addr <= 0xEFFF)
        or (0xF000 <= addr <= 0xFFFF)
    )


def strip_inline_code(line: str) -> str:
    return BACKTICK_RE.sub("", line)


def split_md_row(line: str) -> List[str]:
    s = line.strip()
    if s.startswith("|"):
        s = s[1:]
    if s.endswith("|"):
        s = s[:-1]
    return [c.strip() for c in s.split("|")]


def is_table_sep(cells: List[str]) -> bool:
    if not cells:
        return False
    for c in cells:
        stripped = c.replace(":", "").replace("-", "").strip()
        if stripped or "-" not in c:
            return False
    return True


def count_lines_cached(path: Path, cache: Dict[Path, int]) -> int:
    if path not in cache:
        with path.open("rb") as f:
            cache[path] = len(f.read().splitlines())
    return cache[path]


def check_file(
    md_path: Path,
    repo_root: Path,
    regdb: RegDB,
    line_cache: Dict[Path, int],
    heading_cache: Dict[Path, Set[str]],
    allow_missing_docs: bool,
    strict_registers: bool,
) -> Tuple[List[str], Dict[str, int]]:
    errors: List[str] = []
    stats = {"links": 0, "citations": 0, "reg_rows": 0}
    rel = str(md_path.relative_to(repo_root)) if md_path.is_relative_to(repo_root) else str(md_path)

    raw = md_path.read_bytes()
    errors.extend(check_ascii_lf(raw, rel))

    text = raw.decode("utf-8", errors="replace")
    errors.extend(check_leaks(text, rel))
    lines = text.splitlines()

    in_fence = False
    i = 0
    while i < len(lines):
        line = lines[i]
        lineno = i + 1
        if line.lstrip().startswith("```"):
            in_fence = not in_fence
            i += 1
            continue
        if in_fence:
            i += 1
            continue

        cleaned = strip_inline_code(line)
        for m in LINK_RE.finditer(cleaned):
            target = m.group(1)
            if target.startswith(("http://", "https://", "mailto:")):
                continue
            stats["links"] += 1
            if "#" in target:
                path_part, frag = target.split("#", 1)
            else:
                path_part, frag = target, ""
            if not path_part:
                resolved = md_path
            else:
                cand1 = (md_path.parent / path_part).resolve()
                cand2 = (repo_root / path_part).resolve()
                if cand1.exists():
                    resolved = cand1
                elif cand2.exists():
                    resolved = cand2
                else:
                    if allow_missing_docs and (
                        path_part.startswith("docs/") or path_part.endswith(".md")
                    ):
                        continue
                    errors.append(f"{rel}:{lineno}: [LINK] broken relative link '{target}'")
                    continue
            if frag and resolved.suffix.lower() == ".md" and resolved.is_file():
                if resolved not in heading_cache:
                    heading_cache[resolved] = extract_headings(resolved)
                if frag.lower() not in heading_cache[resolved]:
                    errors.append(
                        f"{rel}:{lineno}: [LINK] broken anchor '#{frag}' in '{resolved.name}'"
                    )

        for m in BACKTICK_RE.finditer(line):
            tok = m.group(1).strip()
            if any(ch in tok for ch in ("*", "<", ">", " ", "\t")) or ".." in tok:
                continue
            pm = REPO_PATH_RE.match(tok)
            if not pm:
                continue
            prefix = pm.group(1)
            path_only = tok.split(":", 1)[0].split("#", 1)[0]
            if prefix == "docs" and allow_missing_docs:
                continue
            # Ignore references to external sibling tools that live in ms21xx-firmware
            if path_only.startswith(("tools/web/", "tools/emu/", "tools/71-")):
                continue
            stats["citations"] += 1
            full_path = repo_root / path_only
            if not full_path.exists():
                errors.append(f"{rel}:{lineno}: [CITE] missing repo path '{path_only}'")
                continue
            l1_s = pm.group(2) or pm.group(4)
            l2_s = pm.group(3) or pm.group(5)
            if l1_s:
                if not full_path.is_file():
                    errors.append(f"{rel}:{lineno}: [CITE] line range on non-file '{tok}'")
                    continue
                l1 = int(l1_s)
                l2 = int(l2_s) if l2_s else l1
                max_l = count_lines_cached(full_path, line_cache)
                if l1 < 1 or l2 < l1 or l2 > max_l:
                    errors.append(
                        f"{rel}:{lineno}: [CITE] line range '{tok}' out of bounds (file has {max_l} lines)"
                    )

        if strict_registers and "|" in line and i + 1 < len(lines):
            hdr = split_md_row(line)
            sep = split_md_row(lines[i + 1])
            if len(hdr) >= 2 and len(sep) == len(hdr) and is_table_sep(sep):
                hdr_l = [h.lower() for h in hdr]
                col_nons: Optional[int] = None
                col_s: Optional[int] = None
                col_addr: Optional[int] = None
                col_sfr: Optional[int] = None
                col_name: Optional[int] = None
                for idx, h in enumerate(hdr_l):
                    if "non-s" in h and ("addr" in h or "reg" in h):
                        col_nons = idx
                    elif (
                        h in ("s addr", "s address", "s reg") or h.startswith("s addr")
                    ) and col_s is None:
                        col_s = idx
                    elif h in ("addr", "address", "reg", "register", "mmio") and col_addr is None:
                        col_addr = idx
                    elif h == "sfr" and col_sfr is None:
                        col_sfr = idx
                    elif h in ("name", "symbol", "macro", "register name") and col_name is None:
                        col_name = idx

                is_reg_table = col_name is not None and (
                    col_nons is not None
                    or col_s is not None
                    or col_addr is not None
                    or col_sfr is not None
                )
                if is_reg_table:
                    j = i + 2
                    while j < len(lines) and "|" in lines[j] and lines[j].strip():
                        row = split_md_row(lines[j])
                        rline = j + 1
                        if len(row) == len(hdr):
                            stats["reg_rows"] += 1
                            _check_reg_row(
                                rel,
                                rline,
                                row,
                                col_nons,
                                col_s,
                                col_addr,
                                col_sfr,
                                col_name,
                                regdb,
                                errors,
                            )
                        j += 1
                    i = j
                    continue
        i += 1

    return errors, stats


def _extract_addrs(cell: str, is_sfr_col: bool) -> Tuple[List[int], List[int]]:
    x_addrs: List[int] = []
    s_addrs: List[int] = []
    for m in HEX4_RE.finditer(cell):
        x_addrs.append(int(m.group(1), 16))
    if is_sfr_col or "SFR" in cell.upper():
        for m in SFR_HEX_RE.finditer(cell):
            v = int(m.group(1), 16)
            if v >= 0x80:
                s_addrs.append(v)
    return x_addrs, s_addrs


def _check_reg_row(
    rel: str,
    rline: int,
    row: List[str],
    col_nons: Optional[int],
    col_s: Optional[int],
    col_addr: Optional[int],
    col_sfr: Optional[int],
    col_name: int,
    regdb: RegDB,
    errors: List[str],
) -> None:
    name_cell = row[col_name]
    macros = [m for m in MACRO_RE.findall(name_cell) if regdb.known_name(m)]
    macro = macros[0] if len(macros) == 1 else None

    if col_nons is not None:
        cell = row[col_nons]
        if ".." not in cell:
            xs, ss = _extract_addrs(cell, False)
            for a in xs:
                if not is_valid_mmio_addr(a):
                    errors.append(
                        f"{rel}:{rline}: [REG] Non-S address 0x{a:04X} outside known MMIO ranges"
                    )
            if macro and xs and macro in regdb.nons_xdata_by_name:
                exp = regdb.nons_xdata_by_name[macro]
                if exp not in xs:
                    errors.append(
                        f"{rel}:{rline}: [REG] Non-S {macro} is 0x{exp:04X} in TSV/header, table has '{cell}'"
                    )
            if macro and ss and macro in regdb.sfr_by_name:
                exp = regdb.sfr_by_name[macro]
                if exp not in ss:
                    errors.append(
                        f"{rel}:{rline}: [REG] SFR {macro} is 0x{exp:02X} in TSV/header, table has '{cell}'"
                    )

    if col_s is not None:
        cell = row[col_s]
        if ".." not in cell:
            xs, ss = _extract_addrs(cell, False)
            for a in xs:
                if not is_valid_mmio_addr(a):
                    errors.append(
                        f"{rel}:{rline}: [REG] S address 0x{a:04X} outside known MMIO ranges"
                    )
            if macro and xs and macro in regdb.s_xdata_by_name:
                exp = regdb.s_xdata_by_name[macro]
                if exp not in xs:
                    errors.append(
                        f"{rel}:{rline}: [REG] S {macro} is 0x{exp:04X} in TSV/header, table has '{cell}'"
                    )

    if col_addr is not None:
        cell = row[col_addr]
        if ".." not in cell:
            xs, ss = _extract_addrs(cell, False)
            for a in xs:
                if not is_valid_mmio_addr(a):
                    errors.append(
                        f"{rel}:{rline}: [REG] address 0x{a:04X} outside known MMIO ranges"
                    )
            if macro and xs:
                valid: Set[int] = set()
                if macro in regdb.nons_xdata_by_name:
                    valid.add(regdb.nons_xdata_by_name[macro])
                if macro in regdb.s_xdata_by_name:
                    valid.add(regdb.s_xdata_by_name[macro])
                if macro in regdb.dwc3_by_name:
                    valid.add(regdb.dwc3_by_name[macro])
                if valid and not (valid & set(xs)):
                    exp_s = "/".join(f"0x{v:04X}" for v in sorted(valid))
                    errors.append(
                        f"{rel}:{rline}: [REG] {macro} is {exp_s} in TSV/header, table has '{cell}'"
                    )
            if macro and ss and macro in regdb.sfr_by_name:
                exp = regdb.sfr_by_name[macro]
                if exp not in ss:
                    errors.append(
                        f"{rel}:{rline}: [REG] SFR {macro} is 0x{exp:02X} in TSV/header, table has '{cell}'"
                    )

    if col_sfr is not None:
        cell = row[col_sfr]
        if ".." not in cell:
            _, ss = _extract_addrs(cell, True)
            if macro and ss and macro in regdb.sfr_by_name:
                exp = regdb.sfr_by_name[macro]
                if exp not in ss:
                    errors.append(
                        f"{rel}:{rline}: [REG] SFR {macro} is 0x{exp:02X} in TSV/header, table has '{cell}'"
                    )


def list_repo_files(repo_root: Path) -> Tuple[List[str], Optional[str]]:
    """List tracked files via git ls-files, falling back to non-ignored files before initial commit."""
    proc = subprocess.run(
        ["git", "-C", str(repo_root), "ls-files", "-z"],
        capture_output=True,
        check=False,
    )
    if proc.returncode != 0:
        err = proc.stderr.decode("utf-8", errors="replace").strip()
        return [], f"[HYGIENE] git ls-files failed (rc={proc.returncode}): {err}"
    rels = [p for p in proc.stdout.decode("utf-8", errors="surrogateescape").split("\0") if p]
    if not rels:
        proc2 = subprocess.run(
            ["git", "-C", str(repo_root), "ls-files", "-z", "--others", "--exclude-standard"],
            capture_output=True,
            check=False,
        )
        if proc2.returncode == 0:
            rels = [
                p for p in proc2.stdout.decode("utf-8", errors="surrogateescape").split("\0") if p
            ]
    return sorted(rels), None


def run_hygiene(repo_root: Path, already_checked: Set[Path]) -> Tuple[List[str], int]:
    """Check ASCII/LF, forbidden binary/build files, and sensitive leaks across all repo files."""
    rel_paths, err = list_repo_files(repo_root)
    if err:
        return [err], 0
    if not rel_paths:
        return ["[HYGIENE] no files found to check"], 0

    errors: List[str] = []
    checked = 0
    for rel in rel_paths:
        full_path = repo_root / rel
        if full_path.name in FORBIDDEN_BASENAMES:
            errors.append(f"{rel}: [HYGIENE] forbidden file tracked or unignored")
            continue
        if full_path.suffix.lower() in FORBIDDEN_EXTS:
            errors.append(f"{rel}: [HYGIENE] forbidden binary/build extension '{full_path.suffix}'")
            continue
        if not full_path.is_file():
            errors.append(f"{rel}: [HYGIENE] tracked file missing on disk")
            continue
        checked += 1
        resolved = full_path.resolve()
        if resolved in already_checked:
            continue
        raw = full_path.read_bytes()
        errors.extend(check_ascii_lf(raw, rel))
        errors.extend(check_leaks(raw.decode("utf-8", errors="replace"), rel))

    return errors, checked


def main(argv: Optional[List[str]] = None) -> int:
    ap = argparse.ArgumentParser(description="Verify MS21XX hardware docs and repository hygiene.")
    ap.add_argument("--repo-root", default=".", help="Repository root (default: .)")
    ap.add_argument("--docs-dir", default="docs", help="Docs directory relative to repo root")
    ap.add_argument(
        "--single-file",
        default=None,
        help="Check one specific Markdown file instead of scanning --docs-dir",
    )
    ap.add_argument(
        "--allow-missing-docs",
        action="store_true",
        help="Skip existence check for docs/*.md citations",
    )
    ap.add_argument(
        "--no-register-check",
        action="store_true",
        help="Disable register table address cross-check",
    )
    ap.add_argument(
        "--hygiene",
        action="store_true",
        help="Also verify pure 7-bit ASCII, LF-only, forbidden files, and leak checks across repo",
    )
    args = ap.parse_args(argv)

    repo_root = Path(args.repo_root).resolve()
    regdb = RegDB(repo_root)

    if args.single_file:
        p = Path(args.single_file)
        targets = [p if p.is_absolute() else (repo_root / p)]
    else:
        docs_dir = Path(args.docs_dir)
        if not docs_dir.is_absolute():
            docs_dir = repo_root / docs_dir
        if not docs_dir.is_dir():
            print(f"ERROR: docs directory not found: {docs_dir}", file=sys.stderr)
            return 1
        # Check top-level hardware manual chapters (historical docs/notes/*.md are audited by --hygiene)
        targets = sorted(docs_dir.glob("*.md"))
        if not targets:
            print(f"ERROR: no .md files found under {docs_dir}", file=sys.stderr)
            return 1

    line_cache: Dict[Path, int] = {}
    heading_cache: Dict[Path, Set[str]] = {}
    checked_ascii_paths: Set[Path] = set()
    all_errors: List[str] = []
    totals = {"files": 0, "links": 0, "citations": 0, "reg_rows": 0}

    if not args.no_register_check:
        for rel in regdb.missing_sources:
            all_errors.append(f"{rel}: [REGDB] tracked register ground-truth source not found")

    for md_path in targets:
        if not md_path.is_file():
            all_errors.append(f"{md_path}: file not found")
            continue
        totals["files"] += 1
        checked_ascii_paths.add(md_path.resolve())
        errs, st = check_file(
            md_path,
            repo_root,
            regdb,
            line_cache,
            heading_cache,
            allow_missing_docs=args.allow_missing_docs,
            strict_registers=not args.no_register_check,
        )
        all_errors.extend(errs)
        for k, v in st.items():
            totals[k] += v

    hygiene_count: Optional[int] = None
    if args.hygiene:
        hyg_errors, hygiene_count = run_hygiene(repo_root, checked_ascii_paths)
        all_errors.extend(hyg_errors)

    for e in all_errors:
        print(e)

    status = "PASS" if not all_errors else f"FAIL ({len(all_errors)} error(s))"
    hyg_part = f" hygiene_files={hygiene_count}" if hygiene_count is not None else ""
    print(
        f"verify_docs: {status} "
        f"[files={totals['files']} links={totals['links']} "
        f"citations={totals['citations']} reg_rows={totals['reg_rows']} "
        f"db_nons={len(regdb.nons_xdata_by_name)} db_s={len(regdb.s_xdata_by_name)} "
        f"db_sfr={len(regdb.sfr_by_name)}{hyg_part}]"
    )
    return 0 if not all_errors else 1


if __name__ == "__main__":
    raise SystemExit(main())
