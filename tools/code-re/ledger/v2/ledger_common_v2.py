#!/usr/bin/env python3
"""Shared parsing helpers for the AC4 ledger tools, v2 (CD-005 repair of WP-2).

v2 is a NEW file created under PM decision CD-005; the v1 file
(tools/ledger/ledger_common.py) is frozen and MUST NEVER be edited. v2 is hash-frozen
in work/wp0/ORACLE-FREEZE-v2.json.

Substantive changes vs v1 (parser v2):
  1. C function-pointer-return declarators. Hex-Rays prints headers such as
         int (__thiscall ***__thiscall sub_C52258(char *this, _DWORD *a2, int a3))(_DWORD)
         int (__stdcall *(__thiscall *__stdcall sub_1246C70(int a1))(int this, int a2))(int)
         int (*sub_E94762())(void)
     v1 took the first balanced paren group as the parameter list and rejected the
     trailing return-pointer parameter group(s) as `trailing_tokens_after_params`.
     v2 keeps the v1 path for ordinary headers and, only when a header has tokens after
     the first balanced paren group, parses the full C declarator:
       * all parentheses in the header must balance; after the final ')' only optional C
         array dimension groups (^\\[[0-9A-Za-z_ ]+\\]+$) may follow (CD-006: covers
         array-pointer-return declarators such as `char (**__cdecl sub_7EFE30(unsigned int a1))[6]`);
         any other trailing token fails;
       * the declared function name token is located in the header (exact token match
         with C/Demangled boundaries; optional Hex-Rays usercall marker `@<reg>` directly
         after the name is allowed). If no boundary match exists, a unique substring
         occurrence followed by optional `@<reg>` and '(' is accepted, mirroring the v1
         `name in header` rule for odd demangled C++ names. 0 or >1 candidates fail;
       * the parameter list is the balanced paren group immediately after the name
         token (after optional `@<reg>`); params = its interior (whitespace-collapsed);
       * signature = the complete whitespace-collapsed declarator header, so the
         signature is non-empty, contains the complete declarator, and re-parses to the
         same signature/params;
       * fake type-keyword declared names are still rejected;
       * name consistency is still enforced (declared name token must match one of the
         normalization rules below).
     Malformed declarators (unbalanced parens, trailing tokens, missing/wrong name)
     still fail.
  2. Decorated symbol name forms. Exact normalization rules:
     (a) MSVC stdcall-style `_Name@<digits>`: if frozen name matches
         ^_([A-Za-z_?$][A-Za-z0-9_?$@.]*)@([0-9]+)$ then declared_base = group(1) (strip
         ONE leading '_' and the trailing '@<digits>') and the declared C name is
         accepted when it equals declared_base. Example: frozen `_WinMain@16` <->
         Hex-Rays declaration `int __stdcall WinMain(...)` (base `WinMain`). Names with
         more leading underscores (e.g. `__CxxThrowException@8`) strip exactly one
         underscore -> `_CxxThrowException`. `j_` prefix stripping from v1 is unchanged.
     (b) MSVC C++ mangled qualified names (CD-006): if frozen name matches
         ^\\?([^@?]+(?:@[^@?]+)*)@@ with every '@'-separated component a simple identifier
         ^[A-Za-z_][A-Za-z0-9_]*$, the demangled qualified name is the reversed component
         list joined by '::' (e.g. `?DestroyEngine@iZHybridReverbEngine@iZReverb@@...` ->
         `iZReverb::iZHybridReverbEngine::DestroyEngine`). The declaration is accepted only
         when the last declared token equals the first mangled component (the method name)
         AND the header prefix before the parameter list ENDS WITH the exact demangled
         qualified name at a token boundary. A bare method name or wrong scope fails.
     (c) Named function printed by Hex-Rays as auto `sub_<ADDR>` (CD-006): accepted ONLY
         when the frozen funcs-list row has name_auto == "0" (non-auto name) AND the
         declared name token equals exactly f"sub_{addr:X}" for the funcs-list address
         (uppercase hex, no leading zeros). Requires address + name_auto arguments passed
         from the frozen funcs row (builder/verifier/batch); missing/auto metadata never
         allows the rule. A bogus sub_ name, auto-named row, or mismatched address fails.

All other source-file rules are IDENTICAL to v1 (UTF-8, non-empty, NUL check, leading
comment/preprocessor lines skipped, comment/string blanking, header before first '{' at
depth 0, balanced braces, last non-empty line ends with '}', semicolon rejection, header
parens required, non-empty signature, body_lines). For previously-valid ordinary headers
the v1 and v2 parse results (signature, params, declared_name) are identical.

Allowlist schema (hexrays-failure allowlist, CD-005):
  TSV, LF/UTF-8, header exactly: binary, address_hex, reason, witness_sha256
  - binary: sp|mp
  - address_hex: 0x + 8 uppercase hex digits
  - reason: non-empty (e.g. hexrays_call_analysis_failed_valid_boundary)
  - witness_sha256: lowercase 64-hex sha256 of the evidence markdown file at
    <allowlist dir>/hexrays_failure_evidence/<address_hex>.md
"""
from __future__ import annotations

import hashlib
import re

LEDGER_COLUMNS = [
    "binary", "address", "address_hex", "rva", "section", "size_upper_bound", "name",
    "auto_name", "signature", "params", "source_file", "body_lines", "file_sha256",
    "status", "error",
]
ALLOWED_NO_BODY_V1 = (
    "no_body:import", "no_body:thunk", "no_body:library", "no_body:invalid_boundary",
)
ALLOWED_NO_BODY = ALLOWED_NO_BODY_V1 + ("no_body:hexrays_failure",)
ALL_STATUSES = ("ok",) + ALLOWED_NO_BODY + ("parse_error", "missing")
FUNCS_COLUMNS = [
    "address", "address_hex", "rva", "rva_hex", "size", "end_hex", "name", "name_auto",
    "flags_hex", "is_library", "is_thunk", "is_import", "segment", "seg_start_hex", "seg_end_hex",
]
HEX_ADDR_RE = re.compile(r"^0x[0-9A-F]{8}$")
IDENT_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
# Exact MSVC decorated symbol normalization rule (one leading underscore, @<digits> suffix).
DECORATED_SYMBOL_RE = re.compile(r"^_([A-Za-z_?$][A-Za-z0-9_?$@.]*)@([0-9]+)$")
# MSVC C++ mangled qualified name (`?Method@Class@Namespace@@<signature>`).
MSVC_CPP_MANGLED_RE = re.compile(r"^\?([^@?]+(?:@[^@?]+)*)@@")
CPP_COMPONENT_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
# Trailing C array dimensions allowed after the final ')' of a declarator header.
ARRAY_DECL_TAIL_RE = re.compile(r"^(?:\[[0-9A-Za-z_ ]+\])+$")
FAKE_NAME_KEYWORDS = {
    "int", "void", "char", "short", "long", "float", "double", "unsigned",
    "signed", "bool", "__int64", "__int16", "__int8", "_BYTE", "_DWORD",
    "_WORD", "_QWORD", "__m128",
}
HEXRAYS_ALLOWLIST_COLUMNS = ["binary", "address_hex", "reason", "witness_sha256"]
HEXRAYS_EVIDENCE_DIR = "hexrays_failure_evidence"
HEXRAYS_ERROR_PREFIX = "hexrays_failure_evidence:"


def sha256_file(path, chunk: int = 1 << 20) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            b = f.read(chunk)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


def sha256_bytes(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def canonical_source_name(address: int) -> str:
    """Deterministic source filename for a function address: 8 uppercase hex digits + .c"""
    return f"{address:08X}.c"


def _strip_for_braces(text: str) -> str:
    """Blank out // and /* */ comments and string/char literals, PRESERVING string length
    and newlines so indices into the stripped text equal indices into the original text.
    Brace counting and first-'{' location are safe against braces inside comments/strings."""
    out = []
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if ch == "/" and i + 1 < n and text[i + 1] == "/":
            j = text.find("\n", i)
            if j < 0:
                j = n
            out.append(" " * (j - i))
            i = j
            continue
        if ch == "/" and i + 1 < n and text[i + 1] == "*":
            j = text.find("*/", i + 2)
            if j < 0:
                j = n
            else:
                j += 2
            seg = text[i:j]
            out.append("".join("\n" if c == "\n" else " " for c in seg))
            i = j
            continue
        if ch in ("'", '"'):
            q = ch
            out.append(" ")
            i += 1
            while i < n:
                if text[i] == "\\" and i + 1 < n and text[i + 1] != "\n":
                    out.append("  ")
                    i += 2
                    continue
                if text[i] == q:
                    out.append(" ")
                    i += 1
                    break
                if text[i] == "\n":
                    # unterminated literal: stop at newline
                    break
                out.append(" ")
                i += 1
            continue
        out.append(ch)
        i += 1
    return "".join(out)


def decorated_symbol_base(name: str):
    """Exact MSVC decorated-name normalization: `_Name@<digits>` -> `Name`.

    Returns None when the name is not of that form. One leading underscore and the
    trailing `@<digits>` are stripped; all other characters are preserved verbatim.
    """
    m = DECORATED_SYMBOL_RE.match(name or "")
    return m.group(1) if m else None


def cpp_demangled_qualified(name: str):
    """Demangle a simple MSVC C++ mangled qualified name: `?Method@Class@Namespace@@...`
    -> `Namespace::Class::Method` (components reversed). Returns None unless every '@'
    separated name component before `@@` is a simple identifier [A-Za-z_][A-Za-z0-9_]*."""
    m = MSVC_CPP_MANGLED_RE.match(name or "")
    if not m:
        return None
    parts = m.group(1).split("@")
    if not parts or not all(CPP_COMPONENT_RE.match(p) for p in parts):
        return None
    return "::".join(reversed(parts))


def _normalize_address(address):
    if address is None:
        return None
    if isinstance(address, int):
        return address
    s = str(address).strip()
    try:
        return int(s, 16) if s.lower().startswith("0x") else int(s)
    except Exception:
        return None


def auto_sub_name(address):
    a = _normalize_address(address)
    return None if a is None else f"sub_{a:X}"


def _auto_sub_allowed(address, name_auto):
    """CD-006: `sub_<ADDR>` declaration accepted only for a non-auto funcs-list name
    (name_auto == "0") and the exact frozen address."""
    if address is None or name_auto is None:
        return False
    return str(name_auto).strip() == "0"


def _qualified_name_at_end(prefix: str, qual: str) -> bool:
    if not prefix.endswith(qual):
        return False
    before = prefix[:-len(qual)]
    if not before:
        return True
    ch = before[-1]
    return not (ch.isalnum() or ch in "_?$@.:")


def _declarator_tail_ok(header: str) -> bool:
    """After the final ')' only optional C array dimension groups [N] may appear."""
    if not _parentheses_balanced(header):
        return False
    last_close = header.rfind(")")
    if last_close < 0:
        return False
    tail = header[last_close + 1:].strip()
    if tail == "":
        return True
    return bool(ARRAY_DECL_TAIL_RE.fullmatch(tail))


def _name_variants(frozen_name: str, address=None, name_auto=None):
    variants = [frozen_name]
    if frozen_name.startswith("j_"):
        v = frozen_name[2:]
        if v and v not in variants:
            variants.append(v)
    base = decorated_symbol_base(frozen_name)
    if base and base not in variants:
        variants.append(base)
    qual = cpp_demangled_qualified(frozen_name)
    if qual and qual not in variants:
        variants.append(qual)
    if _auto_sub_allowed(address, name_auto):
        sn = auto_sub_name(address)
        if sn and sn not in variants:
            variants.append(sn)
    return variants


def _paren_group_end(s: str, open_pos: int) -> int:
    depth = 0
    for i in range(open_pos, len(s)):
        ch = s[i]
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth == 0:
                return i
            if depth < 0:
                return -1
    return -1


def _parentheses_balanced(s: str) -> bool:
    depth = 0
    for ch in s:
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth < 0:
                return False
    return depth == 0


def _declarator_param_group(header: str, frozen_name: str, address=None, name_auto=None):
    """Locate the declared function name and its parameter list inside a C declarator
    header. Returns (candidate, variant_or_reason) where candidate =
    (match_start, match_end, open_paren, close_paren) or None.

    Pass 1: boundary-checked occurrence of frozen name / j_-stripped / decorated base /
    demangled C++ qualified name / allowed auto-sub name, followed by optional Hex-Rays
    usercall marker `@<...>` and '('.
    Pass 2: unique substring occurrence (mirrors v1's `name in header` tolerance for
    demangled C++ names), followed by optional `@<...>` and '('.
    """
    n = len(header)
    variants = _name_variants(frozen_name, address=address, name_auto=name_auto)
    for boundary in (True, False):
        for variant in variants:
            cands = []
            start = 0
            while True:
                i = header.find(variant, start)
                if i < 0:
                    break
                start = i + 1
                j = i + len(variant)
                nxt = header[j] if j < n else ""
                if boundary:
                    prev = header[i - 1] if i > 0 else ""
                    if prev and (prev.isalnum() or prev in "_?$@.:"):
                        continue
                    if nxt and (nxt.isalnum() or nxt in "_?$:"):
                        continue
                k = j
                if header.startswith("@<", k):
                    close_ang = header.find(">", k + 2)
                    if close_ang < 0:
                        continue
                    k = close_ang + 1
                while k < n and header[k] == " ":
                    k += 1
                if k < n and header[k] == "(":
                    close_p = _paren_group_end(header, k)
                    if close_p > k:
                        cands.append((i, j, k, close_p))
            if len(cands) == 1:
                return cands[0], variant
            if len(cands) > 1:
                return None, "ambiguous_declarator_name"
    return None, "declarator_name_not_found"


def parse_function_source(text: str, name: str, address=None, name_auto=None):
    """Parse one Hex-Rays-style C function file (parser v2).

    address (int/hex str) and name_auto (frozen funcs-list `name_auto`, "0"/"1") are used
    only for the CD-006 rule allowing `sub_<ADDR>` declarations when the funcs-list name is
    non-auto (name_auto == "0") and the declared sub name matches the exact address.
    Returns (ok, info, error). info has keys: signature, params, body_lines, declared_name.
    """
    info = {"signature": "", "params": "", "body_lines": 0, "declared_name": ""}
    if text is None or text.strip() == "":
        return False, info, "empty_file"
    info["body_lines"] = len(text.splitlines())
    try:
        text.encode("utf-8")
    except Exception:
        return False, info, "not_utf8"
    if "\x00" in text:
        return False, info, "nul_byte"
    stripped = _strip_for_braces(text)
    # header = text before first '{' at depth 0 (use stripped for locating, original for text)
    pos = -1
    for i, ch in enumerate(stripped):
        if ch == "{":
            pos = i
            break
        if ch == "}":
            return False, info, "close_brace_before_open"
    if pos < 0:
        return False, info, "no_open_brace"
    # brace balance over whole file (stripped)
    depth = 0
    started = False
    for ch in stripped:
        if ch == "{":
            depth += 1
            started = True
        elif ch == "}":
            depth -= 1
            if depth < 0:
                return False, info, "unbalanced_braces"
    if not started or depth != 0:
        return False, info, "unbalanced_braces"
    last = ""
    for ln in text.splitlines():
        if ln.strip():
            last = ln.strip()
    if last != "}" and not last.endswith("}"):
        return False, info, "missing_closing_brace_line"
    header_raw = text[:pos]
    # collapse whitespace; drop preprocessor lines and leading comment lines (Hex-Rays prints
    # "// bad sp value ...", "// attributes: thunk", "// local variable allocation ..." above
    # the declaration). Trailing // comments on a header line are stripped too.
    hdr_lines = []
    for ln in header_raw.splitlines():
        s = ln.strip()
        if not s or s.startswith("#") or s.startswith("//"):
            continue
        if "//" in s:
            # only treat as comment when not inside a string literal (header has none normally)
            s = s.split("//", 1)[0].rstrip()
            if not s:
                continue
        hdr_lines.append(s)
    if not hdr_lines:
        return False, info, "empty_header"
    header = " ".join(" ".join(hdr_lines).split())
    if ";" in header:
        return False, info, "semicolon_in_header"
    if header.count("(") < 1 or ")" not in header:
        return False, info, "header_missing_parens"
    # matching parameter list: first balanced outer paren group
    first_paren = header.find("(")
    if first_paren < 0:
        return False, info, "header_missing_parens"
    close_paren = _paren_group_end(header, first_paren)
    if close_paren < 0:
        return False, info, "unbalanced_param_parens"
    tail = header[close_paren + 1:].strip()
    if tail:
        # ---- v2 C function-pointer/array-pointer-return declarator path -----------
        if not _parentheses_balanced(header):
            return False, info, "unbalanced_declarator_parens"
        if not _declarator_tail_ok(header):
            return False, info, "declarator_trailing_tokens"
        if not header[:first_paren].strip():
            return False, info, "empty_return_prefix"
        cand, variant = _declarator_param_group(header, name, address=address, name_auto=name_auto)
        if cand is None:
            return False, info, variant
        _ms, _me, open_p, close_p = cand
        declared = variant.split("::")[-1] if "::" in variant else variant
        if declared in FAKE_NAME_KEYWORDS:
            return False, info, "fake_name_type_keyword"
        info["declared_name"] = declared
        info["params"] = header[open_p + 1:close_p].strip()
        info["signature"] = header
        return True, info, ""
    prefix = header[:first_paren].strip()
    if not prefix:
        return False, info, "empty_return_prefix"
    # declared name is last identifier token of prefix (before __cdecl etc.)
    toks = re.findall(r"[A-Za-z_?$@][\w?$@.]*", prefix)
    if not toks:
        return False, info, "no_declared_name"
    declared = toks[-1]
    if declared in FAKE_NAME_KEYWORDS:
        return False, info, "fake_name_type_keyword"
    info["declared_name"] = declared
    info["params"] = header[first_paren + 1:close_paren].strip()
    info["signature"] = prefix + "(" + info["params"] + ")"
    # name consistency (v1 rules + exact normalization rules above)
    consistent = False
    if declared == name or name in header:
        consistent = True
    elif name.startswith("j_") and declared == name[2:]:
        consistent = True
    elif decorated_symbol_base(name) is not None and declared == decorated_symbol_base(name):
        consistent = True
    if not consistent:
        qual = cpp_demangled_qualified(name)
        if qual is not None and declared == qual.split("::")[-1] and _qualified_name_at_end(prefix, qual):
            consistent = True
    if not consistent and _auto_sub_allowed(address, name_auto):
        if declared == auto_sub_name(address):
            consistent = True
    if not consistent:
        return False, info, f"name_mismatch:declared={declared}"
    return True, info, ""


def parse_funcs_tsv(path):
    """Read exported function-list TSV. Returns (rows_by_addr, ordered_addrs, meta_header, errors)."""
    rows = {}
    order = []
    errors = []
    with open(path, "r", encoding="utf-8", newline="") as fh:
        header = fh.readline().rstrip("\r\n").split("\t")
        if header != FUNCS_COLUMNS:
            errors.append(f"funcs_header_mismatch:{header}")
            return rows, order, header, errors
        for ln_no, line in enumerate(fh, start=2):
            line = line.rstrip("\r\n")
            if not line:
                continue
            parts = line.split("\t")
            if len(parts) != len(FUNCS_COLUMNS):
                errors.append(f"funcs_col_count:line{ln_no}:{len(parts)}")
                continue
            r = dict(zip(FUNCS_COLUMNS, parts))
            try:
                addr = int(r["address"])
            except Exception:
                errors.append(f"funcs_bad_address:line{ln_no}")
                continue
            if addr in rows:
                errors.append(f"funcs_dup_address:0x{addr:08X}")
                continue
            if r["address_hex"] != f"0x{addr:08X}":
                errors.append(f"funcs_bad_address_hex:0x{addr:08X}")
            rows[addr] = r
            order.append(addr)
    return rows, order, header, errors


def read_tsv_dicts(path):
    with open(path, "r", encoding="utf-8", newline="") as fh:
        header = fh.readline().rstrip("\r\n").split("\t")
        out = []
        for ln_no, line in enumerate(fh, start=2):
            line = line.rstrip("\r\n")
            if not line:
                continue
            parts = line.split("\t")
            out.append((ln_no, parts))
        return header, out


def hexrays_evidence_path(allowlist_path, address_hex: str):
    """Convention: evidence markdown is a sibling directory of the allowlist TSV."""
    from pathlib import Path
    return Path(allowlist_path).parent / HEXRAYS_EVIDENCE_DIR / f"{address_hex}.md"


def parse_hexrays_allowlist(path):
    """Strictly parse hexrays-failure allowlist TSV.

    Returns dict with keys: header_ok, header, entries { (binary, address_hex): row },
    duplicates [key], errors [str], row_count. Does not touch the filesystem beyond reading
    the TSV; evidence/freeze checks are done by the verifier.
    """
    res = {"header_ok": False, "header": [], "entries": {}, "duplicates": [],
           "errors": [], "row_count": 0}
    with open(path, "r", encoding="utf-8", newline="") as fh:
        header = fh.readline().rstrip("\r\n").split("\t")
        res["header"] = header
        if header != HEXRAYS_ALLOWLIST_COLUMNS:
            res["errors"].append(f"allowlist_header:{header}")
            return res
        res["header_ok"] = True
        for ln_no, line in enumerate(fh, start=2):
            line = line.rstrip("\r\n")
            if not line:
                continue
            parts = line.split("\t")
            if len(parts) != len(HEXRAYS_ALLOWLIST_COLUMNS):
                res["errors"].append(f"allowlist_col_count:line{ln_no}:{len(parts)}")
                continue
            binary, address_hex, reason, witness = [p.strip() for p in parts]
            ok = True
            if binary not in ("sp", "mp"):
                res["errors"].append(f"allowlist_bad_binary:line{ln_no}:{binary!r}")
                ok = False
            if not HEX_ADDR_RE.match(address_hex):
                res["errors"].append(f"allowlist_bad_address:line{ln_no}:{address_hex!r}")
                ok = False
            if not reason:
                res["errors"].append(f"allowlist_empty_reason:line{ln_no}")
                ok = False
            if not re.match(r"^[0-9a-f]{64}$", witness):
                res["errors"].append(f"allowlist_bad_witness_sha256:line{ln_no}:{witness!r}")
                ok = False
            if not ok:
                continue
            key = (binary, address_hex)
            if key in res["entries"]:
                res["duplicates"].append(key)
                continue
            res["entries"][key] = {"binary": binary, "address_hex": address_hex,
                                   "reason": reason, "witness_sha256": witness, "line": ln_no}
            res["row_count"] += 1
    return res
