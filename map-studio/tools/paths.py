"""Single source of every filesystem path used by AC4MAP.

No other file in this project may contain an absolute path. See `docs/DECISIONS.md` D-008.

Every path resolves from an environment variable, with a documented default. Import this module
rather than recomputing paths, and use `ensure_dirs()` once at program start.

CLI:
    py -3.14 tools/paths.py            # print every resolved path
    py -3.14 tools/paths.py --json     # machine-readable
    py -3.14 tools/paths.py --check    # exit 1 if a required path is missing
"""

from __future__ import annotations

import json
import os
import sys
from pathlib import Path

# --- Project -------------------------------------------------------------------------------
# AC4MAP_PROJECT: the project root. Default is derived from this file's location, so the
# project stays relocatable and no absolute path is hardcoded.
PROJECT = Path(os.environ.get("AC4MAP_PROJECT") or Path(__file__).resolve().parent.parent)

DOCS = PROJECT / "docs"
EVIDENCE = Path(os.environ.get("AC4MAP_EVIDENCE") or (DOCS / "evidence"))
TOOLS = PROJECT / "tools"
SRC = PROJECT / "src"
REF = Path(os.environ.get("AC4MAP_REF") or (PROJECT / "ref"))

# --- Game --------------------------------------------------------------------------------
# AC4MAP_GAME_DIR: the retail install. Read-only. Never write here; writes go to WORK.
GAME_DIR = Path(
    os.environ.get("AC4MAP_GAME_DIR")
    or r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag"
)
GAME_EXE = GAME_DIR / "AC4BFSP.exe"
GAME_MP_EXE = GAME_DIR / "AC4BFMP.exe"

# --- Reverse-engineering assets ------------------------------------------------------------
AC4_RE = Path(os.environ.get("AC4MAP_AC4_RE") or r"D:\AC4-RE")

# Primary IDB for the singleplayer build (target binary; see DECISIONS D-009).
IDB_SP = Path(os.environ.get("AC4MAP_IDB_SP") or (AC4_RE / "ida" / "AC4BFSP.exe.i64"))
# Secondary/MP IDB, kept for cross-checking only.
IDB_MP = Path(os.environ.get("AC4MAP_IDB_MP") or (AC4_RE / "ida" / "AC4BFMP.exe.i64"))

# AC4Tweaker reverse-engineering document set: the authority on the live engine model.
TWEAKER_DIR = AC4_RE / "ac4tweaker"
TWEAKER_DOC = TWEAKER_DIR / "AC4TWEAKER.md"
FORGE_DOC = TWEAKER_DIR / "related" / "AC4-FORGE.md"
MODELS_DOC = TWEAKER_DIR / "related" / "AC4-MODELS.md"
OCEAN_DOC = TWEAKER_DIR / "related" / "AC4-OCEAN.md"
TWEAKER_IDB = TWEAKER_DIR / "ida" / "AC4Tweaker.asi.i64"

# The name dictionary: an UNCOMPRESSED record list, not text and not LZMA.
# Layout: u32 count (820,037), then {u32 crc32, u16 len, char name[len]} — each record carries its
# own hash, so lookups need no hashing. Multi-game: contains names from other titles, so a hit here
# is NOT evidence about AC4. See docs/FORMATS.md §1.9. Read in place; never vendor it (D-005).
HASHES_HL = Path(os.environ.get("AC4MAP_HASHES") or (TWEAKER_DIR / "hashes" / "Hashes.hl"))

# PS3 DWARF symbol sources: names, enums and member order ONLY. Never offsets (DECISIONS D-004).
SYMBOLS_DIR = AC4_RE / "symbols"
PS3_PUBNAMES = SYMBOLS_DIR / "ps3_pubnames.txt"
CRC_ALL = SYMBOLS_DIR / "crc_all.txt"

# --- Prior art (read-only) -----------------------------------------------------------------
# BF-RW: a Rust workspace holding the ONLY known implementation of the AC4 forge read path
# (crate `bf_assets`, example `forge_ls`, plus tools/lzo1x.py and tools/forge_probe.py). It is the
# source of the verification numbers in CLAIMS.md C40. Required reading before phase 0.
# It is NOT under D:\AC4-RE — see docs/PRIOR-ART.md §3.7 for why that mattered.
BF_RW = Path(os.environ.get("AC4MAP_BF_RW") or r"C:\Users\Administrator\Documents\BF-RW")
BF_RW_TOOLS = BF_RW / "tools"
BF_RW_LZO = BF_RW_TOOLS / "lzo1x.py"
BF_RW_FORGE_PROBE = BF_RW_TOOLS / "forge_probe.py"
BF_RW_ASSETS_CRATE = BF_RW / "crates" / "bf_assets"
BF_RW_FORGE_LS = BF_RW_ASSETS_CRATE / "examples" / "forge_ls.rs"

# The AC4Coop project is readable prior art only; nothing is imported from it (DECISIONS D-001).
PRIOR_ART_ROOT = Path(
    os.environ.get("AC4MAP_PRIOR_ART")
    or (
        Path(r"C:\Users\Administrator\Documents\Default Project")
        / "projects" / "assassins-creed" / "bf-coop" / ".claude" / "worktrees"
        / "travel-together-f44d86" / "projects" / "assassins-creed" / "bf-coop" / "ref"
        / "AC4Coop-travel"
    )
)
PRIOR_ART_CLAIMS = PRIOR_ART_ROOT / "docs" / "ops" / "CLAIMS.md"
PRIOR_ART_DECISIONS = PRIOR_ART_ROOT / "docs" / "ops" / "DECISIONS.md"
PRIOR_ART_RE_PS3_MAP = PRIOR_ART_ROOT / "docs" / "ops" / "RE-PS3-MAP.md"
PRIOR_ART_PS3_SYMBOLS = PRIOR_ART_ROOT / "docs" / "ops" / "PS3-SYMBOLS.md"

# --- Working data --------------------------------------------------------------------------
# Scratch space: extracted forges, dumps, intermediate results. Gitignored. All writes go here.
WORK = Path(os.environ.get("AC4MAP_WORK") or (PROJECT / "work"))
FORGE_EXTRACT = WORK / "forge"
SAMPLES = WORK / "samples"
LOGS = WORK / "logs"

# --- Required vs optional ------------------------------------------------------------------
REQUIRED = {
    "GAME_DIR": GAME_DIR,
    "GAME_EXE": GAME_EXE,
    "IDB_SP": IDB_SP,
    "HASHES_HL": HASHES_HL,
}
OPTIONAL = {
    "IDB_MP": IDB_MP,
    "GAME_MP_EXE": GAME_MP_EXE,
    "TWEAKER_DOC": TWEAKER_DOC,
    "FORGE_DOC": FORGE_DOC,
    "MODELS_DOC": MODELS_DOC,
    "OCEAN_DOC": OCEAN_DOC,
    "TWEAKER_IDB": TWEAKER_IDB,
    "PS3_PUBNAMES": PS3_PUBNAMES,
    "CRC_ALL": CRC_ALL,
    "PRIOR_ART_ROOT": PRIOR_ART_ROOT,
    "BF_RW": BF_RW,
    "BF_RW_LZO": BF_RW_LZO,
    "BF_RW_FORGE_PROBE": BF_RW_FORGE_PROBE,
    "BF_RW_ASSETS_CRATE": BF_RW_ASSETS_CRATE,
    "BF_RW_FORGE_LS": BF_RW_FORGE_LS,
}

DIRS = {
    "DOCS": DOCS,
    "EVIDENCE": EVIDENCE,
    "TOOLS": TOOLS,
    "SRC": SRC,
    "REF": REF,
    "WORK": WORK,
    "FORGE_EXTRACT": FORGE_EXTRACT,
    "SAMPLES": SAMPLES,
    "LOGS": LOGS,
}

# Game directories that must never be written to. Used by the safety check in write paths.
GAME_PROTECTED = (GAME_DIR,)


def ensure_dirs() -> None:
    """Create the writable directories. Never touches the game install."""
    for path in DIRS.values():
        path.mkdir(parents=True, exist_ok=True)


def resolved() -> dict[str, str]:
    """Every path as a string, for printing and logging."""
    out = {k: str(v) for k, v in DIRS.items()}
    out.update({k: str(v) for k, v in REQUIRED.items()})
    out.update({k: str(v) for k, v in OPTIONAL.items()})
    out["PROJECT"] = str(PROJECT)
    return out


def missing() -> dict[str, str]:
    """Required paths that do not exist on disk."""
    return {name: str(path) for name, path in REQUIRED.items() if not path.exists()}


def check() -> int:
    """Print missing required paths. Returns a process exit code."""
    gaps = missing()
    for name, path in gaps.items():
        print(f"MISSING  {name}: {path}")
    if gaps:
        print(f"\n{len(gaps)} required path(s) missing. Set the matching AC4MAP_* env var.")
        return 1
    print("all required paths present")
    return 0


def main(argv: list[str]) -> int:
    if "--json" in argv:
        print(json.dumps(resolved(), indent=2))
        return 0
    if "--check" in argv:
        return check()
    for name, path in resolved().items():
        mark = "" if Path(path).exists() else "   (missing)"
        print(f"{name:16} {path}{mark}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
