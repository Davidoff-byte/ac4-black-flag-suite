#!/usr/bin/env python3
"""negative_tests_v2.py - tamper/negative/parser suite for builder v2 + verifier v2 (CD-005).

Runs on a small synthetic fixture (no IDB needed), under --work-dir (default
work/wp2r/negative). Every tamper case copies the fixture, mutates it, and verifier v2 must
exit 1 (FAIL); the untampered fixture must exit 0 (PASS). Also checks build determinism,
parser v2 declarator/decorated-name direct cases, and the CD-005 hexrays-failure allowlist
tampering cases (allowlist/evidence/freeze/unlisted/allowlist-on-ok/etc.).

    python negative_tests_v2.py [--work-dir DIR] [--json-out PATH]
"""
from __future__ import annotations

import argparse
import hashlib
import json
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BUILD = HERE / "build_ledger_v2.py"
VERIFY = HERE / "verify_decomp_completeness_v2.py"
COMMON = HERE / "ledger_common_v2.py"
PROJECT_ROOT = HERE.parents[2]
sys.path.insert(0, str(HERE))
import ledger_common_v2 as LC  # noqa: E402

HEX_ADDR = "0x00402400"
HEX_REASON = "fixture_hexrays_failure_valid_boundary"
ALLOW_HEADER = "binary\taddress_hex\treason\twitness_sha256"


def sha_fn(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def sha_bytes(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def p_rel(p: Path) -> str:
    try:
        return p.resolve().relative_to(PROJECT_ROOT.resolve()).as_posix()
    except Exception:
        return p.resolve().as_posix().replace("\\", "/")


def write_funcs(path: Path, rows):
    cols = LC.FUNCS_COLUMNS
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\t".join(cols) + "\n")
        for row in rows:
            if len(row) == 6:
                addr, name, size, is_lib, is_thunk, is_imp = row
                name_auto = 1
            else:
                addr, name, size, is_lib, is_thunk, is_imp, name_auto = row
            rva = addr - 0x400000
            vals = [addr, f"0x{addr:08X}", rva, f"0x{rva:X}", size, f"0x{addr+size:08X}", name, name_auto,
                    "0x5400", is_lib, is_thunk, is_imp, ".text", "0x00401000", "0x01E3A000"]
            fh.write("\t".join(str(v) for v in vals) + "\n")


def write_freeze(root: Path, entries_override=None):
    """Write fixture freeze.json listing the allowlist + all evidence files with current sha."""
    files = []
    allow = root / "hexrays_allowlist.tsv"
    evdir = root / "hexrays_failure_evidence"
    if entries_override is not None:
        files = entries_override
    else:
        for p, role in [(allow, "fixture hexrays failure allowlist")] + [
                (q, f"fixture hexrays failure evidence {q.name}") for q in sorted(evdir.glob("*.md"))]:
            if p.is_file():
                raw = p.read_bytes()
                files.append({"path": p_rel(p), "sha256": sha_bytes(raw), "bytes": len(raw),
                              "frozen": True, "role": role})
    data = {"schema": "ac4-oracle-freeze/2", "files": files, "note": "fixture freeze for negative_tests_v2"}
    (root / "freeze.json").write_text(json.dumps(data, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def make_fixture(root: Path):
    if root.exists():
        shutil.rmtree(root)
    tree = root / "tree"
    tree.mkdir(parents=True)
    (tree / "00401000.c").write_text(
        "int __cdecl sub_401000(int a1)\n{\n  return a1 + 1;\n}\n", encoding="utf-8", newline="\n")
    (tree / "00401100.c").write_text(
        "__int64 __fastcall sub_401100(int a1, int a2, int a3, int a4, int a5, int a6)\n{\n"
        "  /* brace in comment { not counted */\n  return a1;\n}\n", encoding="utf-8", newline="\n")
    (tree / "00401200.c").write_text(
        "void __cdecl nullsub_1()\n{\n  ;\n}\n", encoding="utf-8", newline="\n")
    # valid C function-pointer-return declarator (parser v2 must accept)
    (tree / "00401300.c").write_text(
        "int (__thiscall ***__thiscall sub_401300(_DWORD *this))(_DWORD)\n{\n"
        "  return 0;\n}\n", encoding="utf-8", newline="\n")
    # decorated symbol `_WinMain@16` <-> declared `WinMain` (parser v2 rule 3a)
    (tree / "00401400.c").write_text(
        "int __stdcall WinMain(int hInstance, int nShowCmd)\n{\n  return 0;\n}\n",
        encoding="utf-8", newline="\n")
    # array-pointer-return declarator (CD-006; parser v2 rule 2a)
    (tree / "00401500.c").write_text(
        "char (**__cdecl sub_401500(unsigned int a1))[6]\n{\n  return 0;\n}\n",
        encoding="utf-8", newline="\n")
    # MSVC C++ mangled name printed as qualified demangled declaration (CD-006; rule 3b)
    (tree / "00401600.c").write_text(
        "void __cdecl iZReverb::iZHybridReverbEngine::DestroyEngine(struct iZReverb::iZHybridReverbEngine *a1)\n"
        "{\n  return;\n}\n", encoding="utf-8", newline="\n")
    # named function printed by Hex-Rays as auto sub_<ADDR> (CD-006; rule 3c)
    (tree / "00401700.c").write_text(
        "int __thiscall sub_401700(_DWORD *this, int a2)\n{\n  return a2;\n}\n",
        encoding="utf-8", newline="\n")
    rows = [
        (0x401000, "sub_401000", 0x20, 0, 0, 0),
        (0x401100, "sub_401100", 0x30, 0, 0, 0),
        (0x401200, "nullsub_1", 6, 0, 0, 0),
        (0x401300, "sub_401300", 0x19, 0, 0, 0),
        (0x401400, "_WinMain@16", 0x40, 0, 0, 0, 0),
        (0x401500, "sub_401500", 0x20, 0, 0, 0),
        (0x401600, "?DestroyEngine@iZHybridReverbEngine@iZReverb@@SAXPAV12@@Z", 0x30, 0, 0, 0, 0),
        (0x401700, "Entity_SetGlobalMatrixInternal", 0x30, 0, 0, 0, 0),
        (0x402000, "??0Foo@@QEAA@XZ", 16, 1, 0, 0),
        (0x402100, "sub_402100", 5, 0, 1, 0),
        (0x402200, "__imp_foo", 8, 0, 0, 1),
        (0x402300, "sub_402300", 3, 0, 0, 0),
        (0x402400, "sub_402400", 12, 0, 0, 0),
    ]
    funcs = root / "funcs.tsv"
    write_funcs(funcs, rows)
    allow = root / "boundary.tsv"
    allow.write_text("binary\taddress_hex\treason\nsp\t0x00402300\tfixture boundary evidence\n",
                     encoding="utf-8", newline="\n")
    evdir = root / "hexrays_failure_evidence"
    evdir.mkdir(parents=True)
    ev_text = ("# Hex-Rays failure evidence - 0x00402400\n\nSynthetic fixture evidence for address "
               "0x00402400: call analysis failed on a valid boundary fixture function.\n")
    ev = evdir / "0x00402400.md"
    ev.write_text(ev_text, encoding="utf-8", newline="\n")
    witness = sha_bytes(ev.read_bytes())
    (root / "hexrays_allowlist.tsv").write_text(
        ALLOW_HEADER + f"\nsp\t{HEX_ADDR}\t{HEX_REASON}\t{witness}\n", encoding="utf-8", newline="\n")
    write_freeze(root)
    meta = {
        "tool": "export_idb_funcs.py", "binary": "sp", "image_base": 0x400000,
        "function_tsv": {"sha256": sha_fn(funcs), "rows": len(rows)},
        "idb_unchanged": True, "canonical_idb_unchanged": True,
    }
    (root / "meta.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    return tree, funcs, allow, meta


def run(cmd, cwd=None):
    p = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, encoding="utf-8", errors="replace")
    return p.returncode, (p.stdout or "") + (p.stderr or "")


def build(root: Path, tag="ledger.tsv"):
    tree, funcs, allow, meta = root / "tree", root / "funcs.tsv", root / "boundary.tsv", root / "meta.json"
    ledger = root / tag
    summ = root / (tag + ".summary.json")
    man = root / (tag + ".manifest.json")
    rc, out = run([sys.executable, str(BUILD), "--binary", "sp", "--tree", str(tree), "--funcs", str(funcs),
                   "--meta", str(meta), "--ledger-out", str(ledger), "--summary-json", str(summ),
                   "--manifest-json", str(man), "--boundary-allowlist", str(allow),
                   "--hexrays-failure-allowlist", str(root / "hexrays_allowlist.tsv")])
    if rc != 0:
        raise RuntimeError(f"build failed rc={rc}\n{out}")
    return ledger, summ, man


def verify(root: Path, ledger, summ, man, extra=None, allow=True):
    tree, funcs = root / "tree", root / "funcs.tsv"
    cmd = [sys.executable, str(VERIFY), "--binary", "sp", "--tree", str(tree), "--ledger", str(ledger),
           "--funcs", str(funcs), "--meta", str(root / "meta.json"), "--summary", str(summ),
           "--manifest", str(man), "--json-out", str(root / "verify.out.json"),
           "--hexrays-failure-allowlist", str(root / "hexrays_allowlist.tsv"),
           "--freeze", str(root / "freeze.json")]
    if allow:
        cmd += ["--boundary-allowlist", str(root / "boundary.tsv")]
    if extra:
        cmd += extra
    return run(cmd)


def edit_ledger_row(path: Path, addr_hex: str, fn):
    lines = path.read_text(encoding="utf-8").split("\n")
    hdr = lines[0].split("\t")
    for i in range(1, len(lines)):
        if not lines[i]:
            continue
        parts = lines[i].split("\t")
        if parts[2] == addr_hex:
            d = dict(zip(hdr, parts))
            fn(d, hdr)
            lines[i] = "\t".join(d[c] for c in hdr)
            break
    path.write_text("\n".join(lines), encoding="utf-8", newline="\n")


def append_allow_row(root: Path, binary: str, addr_hex: str, reason: str, evidence_addr: str = None):
    """Append an allowlist row; create evidence md (mentioning evidence_addr) and optionally refreeze."""
    evdir = root / "hexrays_failure_evidence"
    evdir.mkdir(parents=True, exist_ok=True)
    ev = evdir / f"{addr_hex}.md"
    mention = evidence_addr or addr_hex
    ev.write_text(f"# Hex-Rays failure evidence - {mention}\n\nSynthetic fixture evidence mentioning {mention}.\n",
                  encoding="utf-8", newline="\n")
    witness = sha_fn(ev)
    p = root / "hexrays_allowlist.tsv"
    with open(p, "a", encoding="utf-8", newline="\n") as fh:
        fh.write(f"{binary}\t{addr_hex}\t{reason}\t{witness}\n")


def edit_freeze(root: Path, fn):
    p = root / "freeze.json"
    data = json.loads(p.read_text(encoding="utf-8"))
    fn(data)
    p.write_text(json.dumps(data, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def main(argv=None) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--work-dir", default=str(HERE.parents[2] / "work" / "wp2r" / "negative"))
    ap.add_argument("--json-out", default=None)
    a = ap.parse_args(argv)
    work = Path(a.work_dir)
    work.mkdir(parents=True, exist_ok=True)
    results = []

    # ---------------- direct parser v2 unit cases ----------------
    ordinary = "int __cdecl sub_401000(int a1)\n{\n  return a1 + 1;\n}\n"
    ok, info, err = LC.parse_function_source(ordinary, "sub_401000")
    results.append({"case": "parser_ordinary_header_signature_unchanged", "expect_exit": 0,
                    "exit": 0 if (ok and info["signature"] == "int __cdecl sub_401000(int a1)"
                                  and info["params"] == "int a1") else 1,
                    "ok": bool(ok and info["signature"] == "int __cdecl sub_401000(int a1)"
                               and info["params"] == "int a1"),
                    "detail": f"ok={ok} sig={info['signature']!r} err={err!r}"})

    decl_cases = [
        ("int (__thiscall ***__thiscall sub_401300(_DWORD *this))(_DWORD)\n{\n  return 0;\n}\n",
         "sub_401300", "int (__thiscall ***__thiscall sub_401300(_DWORD *this))(_DWORD)", "_DWORD *this"),
        ("int (__stdcall *(__thiscall *__stdcall sub_1246C70(int a1))(int this, int a2))(int)\n{\n  return 0;\n}\n",
         "sub_1246C70", "int (__stdcall *(__thiscall *__stdcall sub_1246C70(int a1))(int this, int a2))(int)",
         "int a1"),
        ("int (*sub_E94762())(void)\n{\n  return 0;\n}\n",
         "sub_E94762", "int (*sub_E94762())(void)", ""),
        ("int (__cdecl *__usercall sub_ECB1A0@<eax>(int a1@<esi>))(_DWORD)\n{\n  return 0;\n}\n",
         "sub_ECB1A0", "int (__cdecl *__usercall sub_ECB1A0@<eax>(int a1@<esi>))(_DWORD)", "int a1@<esi>"),
    ]
    d_ok = True
    details = []
    for txt, nm, sig, params in decl_cases:
        o, i, e = LC.parse_function_source(txt, nm)
        good = bool(o and i["signature"] == sig and i["params"] == params)
        d_ok = d_ok and good
        details.append(f"{nm}:ok={o},sig_eq={i['signature']==sig},params_eq={i['params']==params},err={e!r}")
    results.append({"case": "parser_valid_declarator_accepted", "expect_exit": 0,
                    "exit": 0 if d_ok else 1, "ok": d_ok, "detail": " | ".join(details)})

    malformed = [
        ("int (__thiscall ***__thiscall sub_401300(_DWORD *this))(_DWORD\n{\n  return 0;\n}\n", "sub_401300"),
        ("int (*sub_401300())(void) trailing\n{\n  return 0;\n}\n", "sub_401300"),
        ("int (*sub_401399())(void)\n{\n  return 0;\n}\n", "sub_401300"),
        ("int (*())(void)\n{\n  return 0;\n}\n", "sub_401300"),
    ]
    bad_all = True
    details = []
    for txt, nm in malformed:
        o, i, e = LC.parse_function_source(txt, nm)
        bad_all = bad_all and (not o)
        details.append(f"ok={o},err={e!r}")
    results.append({"case": "parser_malformed_declarator_rejected", "expect_exit": 0,
                    "exit": 0 if bad_all else 1, "ok": bad_all, "detail": " | ".join(details)})

    decor_ok_cases = [
        ("int __stdcall WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nShowCmd)\n{\n  return 0;\n}\n",
         "_WinMain@16", "WinMain"),
        ("int __cdecl _CxxThrowException(void *p, void *t)\n{\n  return 0;\n}\n", "__CxxThrowException@8",
         "_CxxThrowException"),
        ("int __cdecl DllMain(int a1)\n{\n  return 0;\n}\n", "_DllMain@12", "DllMain"),
    ]
    decor_ok = True
    details = []
    for txt, nm, decl in decor_ok_cases:
        o, i, e = LC.parse_function_source(txt, nm)
        good = bool(o and i["declared_name"] == decl)
        decor_ok = decor_ok and good
        details.append(f"{nm}->{decl}:ok={o},declared={i['declared_name']!r},err={e!r}")
    results.append({"case": "parser_decorated_valid_accepted", "expect_exit": 0,
                    "exit": 0 if decor_ok else 1, "ok": decor_ok, "detail": " | ".join(details)})

    decor_bad = [
        ("int __stdcall WinMainX(HINSTANCE h, int n)\n{\n  return 0;\n}\n", "_WinMain@16"),
        ("int __cdecl CxxThrowException(void *p)\n{\n  return 0;\n}\n", "__CxxThrowException@8"),
        ("int __stdcall Bar(HINSTANCE h, int n)\n{\n  return 0;\n}\n", "_Foo@4"),
    ]
    decor_bad_ok = True
    details = []
    for txt, nm in decor_bad:
        o, i, e = LC.parse_function_source(txt, nm)
        decor_bad_ok = decor_bad_ok and (not o)
        details.append(f"{nm}:ok={o},err={e!r}")
    results.append({"case": "parser_decorated_name_mismatch_rejected", "expect_exit": 0,
                    "exit": 0 if decor_bad_ok else 1, "ok": decor_bad_ok, "detail": " | ".join(details)})

    fake_ok = True
    details = []
    for txt, nm in [("int __cdecl int()\n{\n  return 0;\n}\n", "int"),
                    ("int (*void())(int)\n{\n  return 0;\n}\n", "void"),
                    ("int __cdecl void()\n{\n  return 0;\n}\n", "void")]:
        o, i, e = LC.parse_function_source(txt, nm)
        fake_ok = fake_ok and (not o) and e == "fake_name_type_keyword"
        details.append(f"name={nm}:ok={o},err={e!r}")
    results.append({"case": "parser_fake_type_keyword_rejected", "expect_exit": 0,
                    "exit": 0 if fake_ok else 1, "ok": fake_ok, "detail": " | ".join(details)})

    # CD-006 parser classes: array-pointer-return declarator
    arr_txt = "char (**__cdecl sub_401500(unsigned int a1))[6]\n{\n  return 0;\n}\n"
    o, i, e = LC.parse_function_source(arr_txt, "sub_401500", address=0x401500, name_auto="1")
    arr_ok = bool(o and i["signature"] == "char (**__cdecl sub_401500(unsigned int a1))[6]"
                  and i["params"] == "unsigned int a1")
    results.append({"case": "parser_valid_array_pointer_declarator_accepted", "expect_exit": 0,
                    "exit": 0 if arr_ok else 1, "ok": arr_ok,
                    "detail": f"ok={o} sig={i['signature']!r} params={i['params']!r} err={e!r}"})

    arr_bad = [
        "char (**__cdecl sub_401500(unsigned int a1))[6\n{\n  return 0;\n}\n",
        "char (**__cdecl sub_401500(unsigned int a1))[6] junk\n{\n  return 0;\n}\n",
        "char (**__cdecl sub_401500(unsigned int a1))[]\n{\n  return 0;\n}\n",
        "char (**__cdecl sub_401599(unsigned int a1))[6]\n{\n  return 0;\n}\n",
    ]
    ab_ok = True
    det = []
    for txt in arr_bad:
        o, i, e = LC.parse_function_source(txt, "sub_401500", address=0x401500, name_auto="1")
        ab_ok = ab_ok and (not o)
        det.append(f"ok={o},err={e!r}")
    results.append({"case": "parser_malformed_array_declarator_rejected", "expect_exit": 0,
                    "exit": 0 if ab_ok else 1, "ok": ab_ok, "detail": " | ".join(det)})

    # CD-006 parser classes: MSVC C++ mangled qualified name
    cpp_name = "?DestroyEngine@iZHybridReverbEngine@iZReverb@@SAXPAV12@@Z"
    cpp_txt = ("void __cdecl iZReverb::iZHybridReverbEngine::DestroyEngine("
               "struct iZReverb::iZHybridReverbEngine *a1)\n{\n  return;\n}\n")
    o, i, e = LC.parse_function_source(cpp_txt, cpp_name, address=0x401600, name_auto="0")
    cpp_ok = bool(o and i["declared_name"] == "DestroyEngine")
    results.append({"case": "parser_cpp_mangled_qualified_accepted", "expect_exit": 0,
                    "exit": 0 if cpp_ok else 1, "ok": cpp_ok,
                    "detail": f"ok={o} declared={i['declared_name']!r} sig={i['signature'][:80]!r} err={e!r}"})

    cpp_bad = [
        ("void __cdecl iZReverb::iZHybridReverbEngine::DestroyEngineX(struct iZReverb::iZHybridReverbEngine *a1)\n{\n  return;\n}\n", cpp_name),
        ("void __cdecl DestroyEngine(struct iZReverb::iZHybridReverbEngine *a1)\n{\n  return;\n}\n", cpp_name),
        ("void __cdecl iZTrashDelay::iZHybridReverbEngine::DestroyEngine(struct iZReverb::iZHybridReverbEngine *a1)\n{\n  return;\n}\n", cpp_name),
        ("void __cdecl iZReverb::iZHybridReverbEngine::DestroyEngine(struct iZReverb::iZHybridReverbEngine *a1)\n{\n  return;\n}\n",
         "?DestroyEngine@iZHybridReverbEngine@iZOther@@SAXPAV12@@Z"),
    ]
    cb_ok = True
    det = []
    for txt, nm in cpp_bad:
        o, i, e = LC.parse_function_source(txt, nm, address=0x401600, name_auto="0")
        cb_ok = cb_ok and (not o)
        det.append(f"ok={o},err={e!r}")
    results.append({"case": "parser_cpp_mangled_bogus_rejected", "expect_exit": 0,
                    "exit": 0 if cb_ok else 1, "ok": cb_ok, "detail": " | ".join(det)})

    # CD-006 parser classes: named function printed as auto sub_<ADDR>
    sub_txt = "int __thiscall sub_401700(_DWORD *this, int a2)\n{\n  return a2;\n}\n"
    o1, i1, e1 = LC.parse_function_source(sub_txt, "Entity_SetGlobalMatrixInternal", address=0x401700, name_auto="0")
    sub_ok = bool(o1 and i1["declared_name"] == "sub_401700")
    results.append({"case": "parser_named_as_sub_accepted_non_auto", "expect_exit": 0,
                    "exit": 0 if sub_ok else 1, "ok": sub_ok,
                    "detail": f"ok={o1} declared={i1['declared_name']!r} err={e1!r}"})

    sub_bad = [
        (sub_txt, "Entity_SetGlobalMatrixInternal", 0x401700, "1"),   # auto name_auto!=0
        (sub_txt, "Entity_SetGlobalMatrixInternal", 0x401700, None),  # missing metadata
        (sub_txt, "Entity_SetGlobalMatrixInternal", 0x401701, "0"),   # wrong address
        (sub_txt, "Entity_SetGlobalMatrixInternal", None, "0"),       # missing address
        ("int __thiscall sub_401701(_DWORD *this, int a2)\n{\n  return a2;\n}\n",
         "Entity_SetGlobalMatrixInternal", 0x401700, "0"),            # bogus sub name
        (sub_txt, "sub_401700", 0x401700, "0"),                       # not needed? name literal auto sub; declared==name -> accepted because declared==name! expect accepted not reject; skip
    ]
    sub_bad = sub_bad[:-1]
    sb_ok = True
    det = []
    for txt, nm, addr, na in sub_bad:
        o, i, e = LC.parse_function_source(txt, nm, address=addr, name_auto=na)
        sb_ok = sb_ok and (not o)
        det.append(f"ok={o},err={e!r}")
    results.append({"case": "parser_named_as_sub_rejected_bogus_or_auto", "expect_exit": 0,
                    "exit": 0 if sb_ok else 1, "ok": sb_ok, "detail": " | ".join(det)})

    # ---------------- fixture + pipeline cases ----------------
    base = work / "fixture"
    make_fixture(base)
    write_freeze(base)
    ledger, summ, man = build(base)
    ledger2, summ2, man2 = build(base, "ledger2.tsv")
    det_ledger = sha_fn(ledger) == sha_fn(ledger2)
    det_summary = sha_fn(summ) == sha_fn(summ2)
    rc, out = verify(base, ledger, summ, man)
    results.append({"case": "baseline_untampered_expect_PASS", "expect_exit": 0, "exit": rc, "ok": rc == 0,
                    "detail": out.strip().splitlines()[0] if out.strip() else ""})
    results.append({"case": "build_determinism_ledger_summary", "expect_exit": 0, "exit": 0,
                    "ok": bool(det_ledger and det_summary), "detail": f"ledger={det_ledger} summary={det_summary}"})

    def case(name, mutate, verify_kwargs=None, expect_substr=None):
        cd = work / ("case_" + name)
        if cd.exists():
            shutil.rmtree(cd)
        shutil.copytree(base, cd)
        write_freeze(cd)  # retarget freeze paths to this copy; hashes equal fixture content
        cl, cs, cm = cd / "ledger.tsv", cd / "ledger.tsv.summary.json", cd / "ledger.tsv.manifest.json"
        mutate(cd, cl, cs, cm)
        rc, out = verify(cd, cl, cs, cm, **(verify_kwargs or {}))
        passed = (rc == 1) and (expect_substr is None or expect_substr in out)
        results.append({"case": name, "expect_exit": 1, "exit": rc, "ok": passed,
                        "detail": (out.strip().splitlines()[0] if out.strip() else ""),
                        "expect_substr": expect_substr,
                        "expect_substr_seen": (expect_substr in out) if expect_substr else None})
        (cd / "verify.log").write_text(out, encoding="utf-8")

    # ---- v1-derived tamper cases ----
    case("tamper_signature",
         lambda cd, cl, cs, cm: edit_ledger_row(cl, "0x00401000", lambda d, h: d.update(signature=d["signature"] + " /*x*/")))
    case("tamper_body_file_sha", lambda cd, cl, cs, cm: (
        (cd / "tree" / "00401000.c").write_text(
            (cd / "tree" / "00401000.c").read_text(encoding="utf-8").replace("a1 + 1", "a1 + 2"), encoding="utf-8")))
    case("delete_ok_file", lambda cd, cl, cs, cm: (cd / "tree" / "00401000.c").unlink())
    case("drop_ledger_row", lambda cd, cl, cs, cm: cl.write_text(
        "\n".join([l for l in cl.read_text(encoding="utf-8").split("\n") if not l.startswith("sp\t4198400\t")]), encoding="utf-8"))
    def m_dup_row(cd, cl, cs, cm):
        lines = cl.read_text(encoding="utf-8").split("\n")
        row = next(l for l in lines if l.startswith("sp\t4198400\t"))
        lines.insert(2, row)
        cl.write_text("\n".join(lines), encoding="utf-8")
    case("duplicate_address_row", m_dup_row)
    def m_status_unjustified(cd, cl, cs, cm):
        def f(d, h):
            d["status"] = "no_body:library"; d["error"] = "func_flag:FUNC_LIB"
            d["signature"] = d["params"] = d["source_file"] = d["file_sha256"] = ""; d["body_lines"] = "0"
        edit_ledger_row(cl, "0x00401000", f)
    case("status_library_unjustified", m_status_unjustified)
    def m_status_parse(cd, cl, cs, cm):
        def f(d, h):
            d["status"] = "parse_error"; d["error"] = "synthetic"
            d["signature"] = d["params"] = d["source_file"] = d["file_sha256"] = ""; d["body_lines"] = "0"
        edit_ledger_row(cl, "0x00401000", f)
    case("status_parse_error_row", m_status_parse)
    def m_status_missing(cd, cl, cs, cm):
        def f(d, h):
            d["status"] = "missing"; d["error"] = "no_source_file"
            d["signature"] = d["params"] = d["source_file"] = d["file_sha256"] = ""; d["body_lines"] = "0"
        edit_ledger_row(cl, "0x00401000", f)
    case("status_missing_row", m_status_missing)
    def m_unknown_addr(cd, cl, cs, cm):
        edit_ledger_row(cl, "0x00401000", lambda d, h: d.update(address=str(0x401999), address_hex="0x00401999"))
    case("ledger_address_not_in_funcs", m_unknown_addr)
    def m_tamper_funcs(cd, cl, cs, cm):
        fp = cd / "funcs.tsv"
        fp.write_text(fp.read_text(encoding="utf-8").replace("sub_401100", "sub_4011FF_name_changed"), encoding="utf-8")
        mp = cd / "meta.json"; m = json.loads(mp.read_text(encoding="utf-8"))
        m["function_tsv"]["sha256"] = sha_fn(fp); mp.write_text(json.dumps(m), encoding="utf-8")
    case("tampered_funcs_list_name", m_tamper_funcs)
    def m_tamper_funcs_drop(cd, cl, cs, cm):
        fp = cd / "funcs.tsv"
        lines = fp.read_text(encoding="utf-8").split("\n")
        fp.write_text("\n".join([l for l in lines if not l.startswith("4203296\t")]), encoding="utf-8")
    case("tampered_funcs_list_drop_row", m_tamper_funcs_drop)
    def m_tamper_summary(cd, cl, cs, cm):
        s = json.loads(cs.read_text(encoding="utf-8"))
        s["counts_by_status"]["ok"] = s["counts_by_status"].get("ok", 0) - 1
        cs.write_text(json.dumps(s, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    case("tamper_summary_counts", m_tamper_summary)
    def m_tamper_manifest(cd, cl, cs, cm):
        m = json.loads(cm.read_text(encoding="utf-8"))
        m["inputs"]["ledger_sha256"] = "0" * 64
        cm.write_text(json.dumps(m, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    case("tamper_manifest_ledger_sha", m_tamper_manifest)
    # invalid_boundary without boundary allowlist
    cd = work / "case_invalid_boundary_without_allowlist"
    if cd.exists():
        shutil.rmtree(cd)
    shutil.copytree(base, cd)
    write_freeze(cd)
    rc, out = verify(cd, cd / "ledger.tsv", cd / "ledger.tsv.summary.json", cd / "ledger.tsv.manifest.json", allow=False)
    (cd / "verify.log").write_text(out, encoding="utf-8")
    results.append({"case": "invalid_boundary_without_allowlist", "expect_exit": 1, "exit": rc,
                    "ok": rc == 1, "detail": out.strip().splitlines()[0] if out.strip() else ""})
    case("orphan_extra_tree_file", lambda cd, cl, cs, cm: (
        (cd / "tree" / "00401999.c").write_text("int __cdecl sub_401999()\n{\n  return 0;\n}\n", encoding="utf-8")))
    def m_header(cd, cl, cs, cm):
        t = cl.read_text(encoding="utf-8").split("\n")
        t[0] = t[0].replace("signature", "sig")
        cl.write_text("\n".join(t), encoding="utf-8")
    case("tamper_ledger_header", m_header)
    case("tamper_row_binary", lambda cd, cl, cs, cm: edit_ledger_row(cl, "0x00401000", lambda d, h: d.update(binary="mp")))
    case("tamper_file_unparseable", lambda cd, cl, cs, cm: (
        (cd / "tree" / "00401100.c").write_text("this is not a function\n", encoding="utf-8")))

    # ---- v2 parser / declarator / decorated tamper cases ----
    def m_decl_malformed(cd, cl, cs, cm):
        p = cd / "tree" / "00401300.c"
        p.write_text(p.read_text(encoding="utf-8").replace(
            "int (__thiscall ***__thiscall sub_401300(_DWORD *this))(_DWORD)",
            "int (__thiscall ***__thiscall sub_401300(_DWORD *this))(_DWORD"), encoding="utf-8")
    case("tamper_declarator_malformed_file", m_decl_malformed, expect_substr="ok_reparse_failed")
    def m_decor_mismatch(cd, cl, cs, cm):
        p = cd / "tree" / "00401400.c"
        p.write_text(p.read_text(encoding="utf-8").replace("WinMain", "WinMainX"), encoding="utf-8")
    case("tamper_decorated_name_mismatch_file", m_decor_mismatch, expect_substr="ok_reparse_failed")

    def m_array_bad(cd, cl, cs, cm):
        p = cd / "tree" / "00401500.c"
        p.write_text(p.read_text(encoding="utf-8").replace(")[6]", ")[6"), encoding="utf-8")
    case("tamper_array_declarator_malformed_file", m_array_bad, expect_substr="ok_reparse_failed")

    def m_cpp_bad(cd, cl, cs, cm):
        p = cd / "tree" / "00401600.c"
        p.write_text(p.read_text(encoding="utf-8").replace("DestroyEngine(", "DestroyEngineX("), encoding="utf-8")
    case("tamper_cpp_mangled_name_mismatch_file", m_cpp_bad, expect_substr="ok_reparse_failed")

    def m_autosub_bad(cd, cl, cs, cm):
        p = cd / "tree" / "00401700.c"
        p.write_text(p.read_text(encoding="utf-8").replace("sub_401700", "sub_401701"), encoding="utf-8")
    case("tamper_named_as_sub_wrong_name_file", m_autosub_bad, expect_substr="ok_reparse_failed")

    # ---- CD-005 hexrays allowlist cases ----
    def m_allowlist_reason_tamper(cd, cl, cs, cm):
        p = cd / "hexrays_allowlist.tsv"
        p.write_text(p.read_text(encoding="utf-8").replace(HEX_REASON, HEX_REASON + "_tampered"), encoding="utf-8")
    case("allowlist_tamper_reason_unfrozen", m_allowlist_reason_tamper, expect_substr="hexrays_allowlist_sha_mismatch")

    def m_evidence_tamper(cd, cl, cs, cm):
        p = cd / "hexrays_failure_evidence" / "0x00402400.md"
        p.write_text(p.read_text(encoding="utf-8") + "\ntampered line\n", encoding="utf-8")
    case("evidence_tamper", m_evidence_tamper, expect_substr="hexrays_evidence_sha_mismatch")

    case("evidence_missing", lambda cd, cl, cs, cm: (cd / "hexrays_failure_evidence" / "0x00402400.md").unlink(),
         expect_substr="hexrays_evidence_missing")

    def m_evidence_not_frozen(cd, cl, cs, cm):
        def f(data):
            data["files"] = [e for e in data["files"] if not e["path"].endswith("0x00402400.md")]
        edit_freeze(cd, f)
    case("evidence_not_frozen", m_evidence_not_frozen, expect_substr="hexrays_evidence_not_frozen")

    def m_allowlist_not_frozen(cd, cl, cs, cm):
        def f(data):
            data["files"] = [e for e in data["files"] if not e["path"].endswith("hexrays_allowlist.tsv")]
        edit_freeze(cd, f)
    case("allowlist_not_frozen", m_allowlist_not_frozen, expect_substr="hexrays_allowlist_not_frozen")

    def m_freeze_allowlist_sha_tamper(cd, cl, cs, cm):
        def f(data):
            for e in data["files"]:
                if e["path"].endswith("hexrays_allowlist.tsv"):
                    e["sha256"] = "0" * 64
        edit_freeze(cd, f)
    case("freeze_allowlist_sha_tamper", m_freeze_allowlist_sha_tamper, expect_substr="hexrays_allowlist_sha_mismatch")

    def m_unlisted_failure(cd, cl, cs, cm):
        def f(d, h):
            d["status"] = "no_body:hexrays_failure"
            d["error"] = "hexrays_failure_evidence:unlisted_fixture"
        edit_ledger_row(cl, "0x00402300", f)
    case("unlisted_hexrays_failure", m_unlisted_failure, expect_substr="no_body_hexrays_failure_unjustified")

    def m_allowlist_on_ok(cd, cl, cs, cm):
        append_allow_row(cd, "sp", "0x00401000", "fixture_allowlist_on_ok")
        write_freeze(cd)
    case("allowlist_on_ok_row", m_allowlist_on_ok, expect_substr="hexrays_allowlist_entry_status_mismatch")

    def m_allowlist_on_thunk(cd, cl, cs, cm):
        append_allow_row(cd, "sp", "0x00402100", "fixture_allowlist_on_thunk")
        write_freeze(cd)
    case("allowlist_on_thunk_row", m_allowlist_on_thunk, expect_substr="hexrays_allowlist_entry_status_mismatch")

    def m_dup_allow(cd, cl, cs, cm):
        p = cd / "hexrays_allowlist.tsv"
        lines = p.read_text(encoding="utf-8").splitlines()
        row = next(l for l in lines if l.startswith(f"sp\t{HEX_ADDR}\t"))
        p.write_text("\n".join(lines + [row]) + "\n", encoding="utf-8")
        write_freeze(cd)
    case("duplicate_allowlist_row", m_dup_allow, expect_substr="hexrays_allowlist_duplicate_row")

    def m_binary_mismatch(cd, cl, cs, cm):
        p = cd / "hexrays_allowlist.tsv"
        p.write_text(p.read_text(encoding="utf-8").replace(f"\nsp\t{HEX_ADDR}\t", f"\nmp\t{HEX_ADDR}\t"), encoding="utf-8")
        write_freeze(cd)
    case("allowlist_binary_mismatch", m_binary_mismatch, expect_substr="no_body_hexrays_failure_unjustified")

    def m_reason_ledger_mismatch(cd, cl, cs, cm):
        edit_ledger_row(cl, HEX_ADDR, lambda d, h: d.update(error="hexrays_failure_evidence:other_reason"))
    case("allowlist_reason_mismatch_ledger", m_reason_ledger_mismatch, expect_substr="no_body_hexrays_failure_reason_mismatch")

    def m_src_file_exists(cd, cl, cs, cm):
        (cd / "tree" / "00402400.c").write_text("int __cdecl sub_402400()\n{\n  return 0;\n}\n", encoding="utf-8")
    case("hexrays_failure_source_file_exists", m_src_file_exists, expect_substr="hexrays_failure_source_file_exists")

    def m_bad_header(cd, cl, cs, cm):
        p = cd / "hexrays_allowlist.tsv"
        p.write_text(p.read_text(encoding="utf-8").replace("witness_sha256", "witness"), encoding="utf-8")
        write_freeze(cd)
    case("malformed_allowlist_header", m_bad_header, expect_substr="hexrays_allowlist_header")

    def m_bad_witness(cd, cl, cs, cm):
        p = cd / "hexrays_allowlist.tsv"
        p.write_text(p.read_text(encoding="utf-8").replace(HEX_ADDR + "\t" + HEX_REASON + "\t", HEX_ADDR + "\t" + HEX_REASON + "\tzz"), encoding="utf-8")
        write_freeze(cd)
    case("malformed_allowlist_witness", m_bad_witness, expect_substr="hexrays_allowlist_parse")

    def m_unknown_allow(cd, cl, cs, cm):
        append_allow_row(cd, "sp", "0x00499999", "fixture_allowlist_unknown")
        write_freeze(cd)
    case("allowlist_unknown_address", m_unknown_allow, expect_substr="hexrays_allowlist_entry_unknown_address")

    def m_evidence_wrong_addr(cd, cl, cs, cm):
        ev = cd / "hexrays_failure_evidence" / "0x00402400.md"
        ev.write_text("# evidence for 0x00402401 only\n\nwrong address fixture.\n", encoding="utf-8")
        witness = sha_fn(ev)
        p = cd / "hexrays_allowlist.tsv"
        lines = p.read_text(encoding="utf-8").splitlines()
        out = []
        for l in lines:
            if l.startswith(f"sp\t{HEX_ADDR}\t"):
                parts = l.split("\t")
                parts[3] = witness
                l = "\t".join(parts)
            out.append(l)
        p.write_text("\n".join(out) + "\n", encoding="utf-8")
        write_freeze(cd)
    case("evidence_address_mismatch", m_evidence_wrong_addr, expect_substr="hexrays_evidence_address_mismatch")

    def m_wrong_binary_manifest(cd, cl, cs, cm):
        # manifest allowlist sha does not match verifier input when allowlist differs from build
        append_allow_row(cd, "sp", "0x00402500", "fixture_manifest_sha")
        write_freeze(cd)
    case("manifest_allowlist_sha_mismatch", m_wrong_binary_manifest, expect_substr="manifest_hexrays_allowlist_sha_mismatch")

    all_ok = all(r["ok"] for r in results)
    summary = {"tool": "negative_tests_v2.py", "tool_sha256": sha_fn(Path(__file__)),
               "verify_tool_sha256": sha_fn(VERIFY), "build_tool_sha256": sha_fn(BUILD),
               "common_tool_sha256": sha_fn(COMMON),
               "cases_total": len(results), "cases_passed": sum(1 for r in results if r["ok"]),
               "verdict": "PASS" if all_ok else "FAIL", "results": results}
    out_path = Path(a.json_out) if a.json_out else work / "negative_tests_v2.result.json"
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(summary, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    for r in results:
        print(("PASS " if r["ok"] else "FAIL ") + f"{r['case']} (exit={r['exit']}) {r['detail'][:110]}")
    print(json.dumps({"verdict": summary["verdict"], "cases_passed": summary["cases_passed"],
                      "cases_total": summary["cases_total"], "result": str(out_path)}))
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())
