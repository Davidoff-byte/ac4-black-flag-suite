"""Copy the AC4 work out of the local workspaces into a clean repo tree.

Allow-list of roots, extension filter, excluded folder names, size cap.
Everything skipped is listed in the report so nothing is silently dropped.
Run:  py -3.14 export.py <dest> [--dry]
"""
import os, re, shutil, sys, json, hashlib
from pathlib import Path

DP = Path(r"D:\Default Project\projects\assassins-creed")

# dest subdir -> (source root, list of sub-paths to take ("" = whole root))
ROOTS = {
    "map-studio":            (DP / "ac4map", ["crates", "asi", "tools", "docs", "README.md", "AGENTS.md", "Cargo.toml", "Cargo.lock", "make-portable.sh", "Map Studio.cmd"]),
    "outfit-studio":         (DP / "ac4outfit", ["src", "asi", "web", "docs", "examples", "README.md", "Cargo.toml", "Cargo.lock", "AC4 Outfit Studio.cmd"]),
    "blunderbuss":           (DP / "ac4blunderbuss", ["src", "dump", "tools", "notes", "cpmod", "hookfree", "build.cmd", "build_release.cmd", "AC4BBLab.ini"]),
    "healing":               (Path(r"D:\AC4-HEAL"), ["src", "tools", "HEALING-RE.md", "build.bat"]),
    "rope-dart":             (Path(r"D:\AC4-ROPE"), ["src", "data", "ROPE-RE-2026-12-13.md", "ROPE-RE-2026-12-16-hosttest.md", "AC4Rope.ini", "build.cmd", "launch_rope.ps1"]),
    "weapons":               (Path(r"D:\AC4-WEAPONS"), ["src", "tools", "WEAPONS-BUILD-2026-12-13.md", "WEAPONS-SURVEY-2026-12-13.md", "AC4Weapons.ini", "AC4Weapons_remap.txt", "build.cmd", "launch_weapons.ps1"]),
    "combat":                (DP / "bf-combat", [""]),
    # Graphics: the accepted snapshot (what AC4-MAIN runs); live src holds unfinished bounce-light work.
    "graphics":              (DP / "bf-gfx" / "out" / "relsrc" / "projects" / "assassins-creed" / "bf-gfx", ["src", "third_party", "tools"]),
    "graphics/notes":        (DP / "bf-gfx", ["*.md", "build.bat"]),
    # Living Caribbean: release N30 source + notes. Older phases were exported on 12-21.
    "living-caribbean":      (DP.parent / "ac4-living-caribbean", ["*.md", "facts", "tools", "oracles"]),
    "living-caribbean/src":  (DP.parent / "ac4-living-caribbean" / "work" / "phase7" / "n30-world" / "src", [""]),
    "living-caribbean/work/phase7": (DP.parent / "ac4-living-caribbean" / "work" / "phase7", ["*.md", "facts", "n30-world/WORLD-MENUS.md", "n30-world/release-N30/STEPS.txt"]),
    # Stealth: our CrouchPad module only (the rest of that tree is Community Patches, which has no licence).
    "stealth":               (Path(r"D:\AC4-STEALTH"), ["src/source/Modules/CrouchPad", "build.bat", "install_main.sh", "stage-main/scan.py"]),
    "stealth/builder":       (DP / "ac4stealth", [""]),
    # Wait: our Wait module + menu builder + checks (no Community Patches code).
    "wait":                  (Path(r"D:\AC4-WAIT"), ["README.md", "build.bat", "src/source/Modules/Wait", "ui/build_wait_ui.py", "test/build_test.bat", "test/test_core.cpp", "test/verify.py", "test/tags.py", "test/menus.py", "test/same.py", "test/compare_main.py"]),
    # First person: notes only; the code is a modified Community Patches module (no licence upstream).
    "first-person":          (Path(r"D:\AC4-FP"), ["FP-FINDINGS-2026-12-28.md"]),
    "main-bundle":           (Path(r"D:\AC4-MAIN"), ["src/main", "tools", "README.txt", "custom-presets"]),
    "community-patches-bridge": (DP / "bf-kamzik-compat", [""]),
    "hotswap":               (Path(r"D:\Work\hotswap-kamzik\hotswap"), [""]),
    "research/coop":         (DP / "bf-coop", ["*.md", "ops", "subsystems", "data-notes", "RE-AC4", "subsystem-re"]),
    "research/movement":     (DP / "RE", [""]),
}

EXT_OK = {".c", ".rs", ".toml", ".lock", ".cpp", ".cc", ".h", ".hpp", ".inl", ".py", ".ps1", ".psm1", ".sh", ".bat", ".cmd",
          ".md", ".txt", ".ini", ".json", ".js", ".mjs", ".html", ".css", ".cs", ".csproj", ".bms", ".vcxproj", ".filters",
          ".sln", ".def", ".rc", ".tsv", ".csv", ".yml", ".yaml", ".svg", ".hlsl", ".natvis", ".editorconfig", ".gitignore"}
IMG_EXT = {".png", ".jpg", ".jpeg", ".gif", ".webp"}
SKIP_DIRS = {"target", "target-pkg", "out", "build", "bin", "obj", "game", "ida", "work", "dist", "logs", "__pycache__",
             "node_modules", ".git", ".vs", "decomp", "ac4-decomp", "scratch", "backup", "backups", "backup-saves",
             "backup-main", "save-backups", "saves", "Release", "Debug", "x64", "Win32", "archive", "proof", "shots",
             ".gamedb", "dump-out", "dumps", "captures", "frames", "video", "videos", "parked", "symbols", "refs"}
SKIP_NAME = [re.compile(p, re.I) for p in [
    r"^dis_0x[0-9a-f]+\.txt$",           # shader disassembly of game code
    r"\.(i64|idb|til|id0|id1|nam|pdb|asi|dll|exe|lib|obj|forge|data|pack|bin|dds|bik|wem|bnk|save|sav)$",
    r"\.bak", r"^gnames\.txt$", r"\.log$", r"^_console\.txt$",
    r"menuPausePastRoot", r"\.as$",       # decompiled game ActionScript
    r"hexrays|decompiled|\.decomp\.",
    r"^refl\.py$",                        # adapted from BF-RW forge_reflect (no public licence yet)
]]
MAX_BYTES = 1_000_000
# Kept on purpose despite the filters: numbers-only CRC list the map studio embeds (no names).
ALLOW = {"known-hashes.bin"}
MAX_IMG = 400_000

# Hex-Rays pseudo-code markers. A file with many is a decompiler dump, not our code.
DECOMP_PATTERNS = [re.compile(p) for p in [r"\bLODWORD\(", r"\bHIDWORD\(", r"\b_DWORD \*\)", r"\b__thiscall\b", r"\b__fastcall\b",
                                           r"\bv\d+ = ", r"\ba\d+\)", r"\b_BYTE\b", r"\bLOBYTE\("]]


def decomp_score(text):
    return sum(len(p.findall(text)) for p in DECOMP_PATTERNS)


def jpg(src, out):
    from PIL import Image
    out.parent.mkdir(parents=True, exist_ok=True)
    im = Image.open(src).convert("RGB")
    im.thumbnail((1280, 1280))
    im.save(out, "JPEG", quality=80, optimize=True)


def postprocess(dest):
    """Repo-layout fixes and redactions, applied to every exported text file."""
    ip = re.compile(r"\b26\.\d{1,3}\.\d{1,3}\.\d{1,3}\b")   # Radmin VPN addresses of real machines
    for f in dest.rglob("*"):
        if not f.is_file() or f.suffix.lower() not in EXT_OK:
            continue
        t = f.read_text(encoding="utf-8", errors="surrogateescape")
        n = ip.sub("26.x.x.x", t).replace("save3" + "dmgames", "saves")
        if f.suffix == ".rs":
            n = n.replace("ac4outfit/src/", "outfit-studio/src/").replace("ac4outfit/web/", "outfit-studio/web/")
        if n != t:
            f.write_text(n, encoding="utf-8", errors="surrogateescape")


def relink(dest, report):
    """Point markdown links at the .jpg copies of converted images."""
    names = {Path(r).name for _, r, _ in report["images"]}
    for md in dest.rglob("*.md"):
        t = md.read_text(encoding="utf-8", errors="ignore")
        n = t
        for nm in names:
            n = n.replace(nm, nm.rsplit(".", 1)[0] + ".jpg")
        if n != t:
            md.write_text(n, encoding="utf-8")


def walk(src_root, sub):
    if sub == "":
        base = src_root
    elif "*" in sub:
        for p in src_root.glob(sub):
            if p.is_file():
                yield p
        return
    else:
        base = src_root / sub
    if base.is_file():
        yield base
        return
    if not base.exists():
        return
    for dirpath, dirnames, filenames in os.walk(base):
        dirnames[:] = [d for d in dirnames if d not in SKIP_DIRS and not d.lower().startswith(("backup", "save-backup", "saverbak", "saves_backup")) and not d.startswith(".")]
        for f in filenames:
            yield Path(dirpath) / f


def main():
    dest = Path(sys.argv[1])
    dry = "--dry" in sys.argv
    report = {"copied": [], "skipped": [], "flagged": [], "images": []}
    only = None
    for a in sys.argv:
        if a.startswith("--only="):
            only = set(a[7:].split(","))
    for dsub, (root, subs) in ROOTS.items():
        if only and dsub not in only and dsub.split("/")[0] not in only:
            continue
        for sub in subs:
            for p in walk(root, sub):
                rel = p.relative_to(root)
                ext = p.suffix.lower()
                size = p.stat().st_size
                why = None
                if p.name in ALLOW:
                    why = None
                elif any(r.search(p.name) for r in SKIP_NAME):
                    why = "name"
                elif ext in IMG_EXT:
                    if "docs" not in rel.parts:
                        why = "image-not-doc"
                    elif size > MAX_IMG:
                        if not dry:
                            jpg(p, dest / dsub / rel.with_suffix(".jpg"))
                        report["images"].append((dsub, str(rel), size))
                        continue
                elif dsub.startswith("research") and ext != ".md":
                    why = "research-non-md"
                elif ext not in EXT_OK and p.name not in ("LICENSE", "Makefile", ".gitignore"):
                    why = "ext"
                elif size > MAX_BYTES:
                    why = "size"
                if why:
                    report["skipped"].append((dsub, str(rel), why, size))
                    continue
                if ext in {".c", ".cpp", ".h", ".txt", ".md"}:
                    try:
                        t = p.read_text(encoding="utf-8", errors="ignore")
                        s = decomp_score(t)
                        lines = t.count("\n") + 1
                        if s > 40 and s / lines > 0.05:
                            report["flagged"].append((dsub, str(rel), s, lines))
                    except Exception:
                        pass
                out = dest / dsub / rel
                report["copied"].append((dsub, str(rel), size))
                if not dry:
                    out.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(p, out)
    if not dry:
        relink(dest, report)
        postprocess(dest)
    tot = sum(c[2] for c in report["copied"])
    print(f"copied {len(report['copied'])} files, {tot/1e6:.1f} MB; skipped {len(report['skipped'])}; flagged {len(report['flagged'])}")
    by = {}
    for d, r, s in report["copied"]:
        by.setdefault(d, [0, 0]); by[d][0] += 1; by[d][1] += s
    for d, (n, s) in sorted(by.items()):
        print(f"  {d:28s} {n:5d} files {s/1e6:7.2f} MB")
    Path(dest.parent / "export-report.json").write_text(json.dumps(report, indent=1))


if __name__ == "__main__":
    main()
