#!/usr/bin/env python3
"""Shared, frozen parsing helpers for the AC4 ledger tools (WP-0 / G1-G2 oracle).

IMPORTANT: this file is part of the frozen oracle set (hash recorded in
work/wp0/ORACLE-FREEZE.json). build_ledger.py and verify_decomp_completeness.py both
import it so the source-file parse rules are identical and documented in one place.

Source-file rules (a function body file <ADDR>.c produced by Hex-Rays / ctree):
  * UTF-8 decodable text, non-empty.
  * The declaration header is everything before the first '{' at brace depth 0, ignoring
    leading preprocessor lines and leading // comment lines (Hex-Rays prints
    "// bad sp value at call has been detected...", "// attributes: thunk",
    "// local variable allocation has failed..." above the declaration) and trailing //
    comments on header lines. Comments and string/char literals are blanked
    length-preservingly before locating '{' and counting braces.
  * Header must contain at least one '(' and a balanced ')' and a declared function name
    token immediately before the parameter list; signature = header text with whitespace
    collapsed to single spaces and no trailing '{'.
  * params = text between the outermost parameter parentheses, whitespace-collapsed.
  * The body must contain a matching '{' ... '}' pair and the last non-empty line must be '}'.
  * Braces are counted outside of string/char literals and comments (simple scanner).
  * declared name must equal the frozen function name, or the frozen name with a leading
    'j_' stripped (Hex-Rays prints thunk targets without the IDA j_ prefix); for
    names containing characters unusual in C identifiers we accept the frozen name as a
    substring of the header.
  * body_lines = total number of lines in the file (splitlines()).
"""
from __future__ import annotations

import hashlib
import re

LEDGER_COLUMNS = [
    "binary", "address", "address_hex", "rva", "section", "size_upper_bound", "name",
    "auto_name", "signature", "params", "source_file", "body_lines", "file_sha256",
    "status", "error",
]
ALLOWED_NO_BODY = ("no_body:import", "no_body:thunk", "no_body:library", "no_body:invalid_boundary")
ALL_STATUSES = ("ok",) + ALLOWED_NO_BODY + ("parse_error", "missing")
FUNCS_COLUMNS = [
    "address", "address_hex", "rva", "rva_hex", "size", "end_hex", "name", "name_auto",
    "flags_hex", "is_library", "is_thunk", "is_import", "segment", "seg_start_hex", "seg_end_hex",
]
HEX_ADDR_RE = re.compile(r"^0x[0-9A-F]{8}$")
IDENT_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")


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


def parse_function_source(text: str, name: str):
    """Parse one Hex-Rays-style C function file.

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
    # matching parameter list: last balanced outer paren group
    first_paren = header.find("(")
    if first_paren < 0:
        return False, info, "header_missing_parens"
    depth_p = 0
    close_paren = -1
    for i in range(first_paren, len(header)):
        ch = header[i]
        if ch == "(":
            depth_p += 1
        elif ch == ")":
            depth_p -= 1
            if depth_p == 0:
                close_paren = i
                break
    if close_paren < 0:
        return False, info, "unbalanced_param_parens"
    tail = header[close_paren + 1:].strip()
    if tail:
        return False, info, "trailing_tokens_after_params"
    prefix = header[:first_paren].strip()
    if not prefix:
        return False, info, "empty_return_prefix"
    # declared name is last identifier token of prefix (before __cdecl etc.)
    toks = re.findall(r"[A-Za-z_?$@][\w?$@.]*", prefix)
    if not toks:
        return False, info, "no_declared_name"
    declared = toks[-1]
    if declared in ("int", "void", "char", "short", "long", "float", "double", "unsigned",
                    "signed", "bool", "__int64", "__int16", "__int8", "_BYTE", "_DWORD",
                    "_WORD", "_QWORD", "__m128"):
        return False, info, "fake_name_type_keyword"
    info["declared_name"] = declared
    info["params"] = header[first_paren + 1:close_paren].strip()
    info["signature"] = prefix + "(" + info["params"] + ")"
    # name consistency
    if declared == name or name in header:
        pass
    elif name.startswith("j_") and declared == name[2:]:
        pass
    else:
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
