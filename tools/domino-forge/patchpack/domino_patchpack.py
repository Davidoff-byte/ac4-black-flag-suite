"""AC4 Domino patch-pack builder (reusable library + CLI, static/offline only).

Turns a declarative JSON patch spec for a `DominoScriptDefinition` record into baseline and
patched v27 Mods forges + a self-describing manifest with exact byte diffs, copy mapping and
static checks.

Modes
-----
* `override`  - arbitrary script resource id (~or a `.bin` source record) resolved through the
  T-020 inventory (`extracted/logic/inventory/domino_inventory.tsv`).  Every selected host
  entry datafile is overridden in the Mods forge (file id = retail entry id) with the target
  record body patched losslessly.  Baseline forge = same entry datafiles, unmodified.
* `carrier`   - the T-024 proven `DomProbe1f` carrier path: takes the prior-art carrier forge's
  stored datafile as baseline (read-only) and re-emits it with the pinned T-024 forge stamp
  after patching script `0x3fac4e0501` via the same spec ops.  Reproduces T-024 baseline/patched
  forges byte-identically (`4f2fe207...edad` / `43a839ff...cbe6`).

Spec ops (see README.md / spec_schema.json)
-------------------------------------------
* `set_field`         : selector -> object field = literal
* `set_port_constant` : selector -> operator `ConstantData.Arguments` port constant, or a
                        `DominoVariableDefinition.InitialValue` / object `_dyn` value
* `set_path`          : absolute tree path -> value (dict key or list index)

Everything is stdlib + local byte-identical copies of `domino_lib.py`, `forge_lib.py`,
`lzo1x.py` (originals under tools/logic, tools/t019 are read-only and never modified).
"""
from __future__ import annotations

import argparse
import copy
import hashlib
import json
import os
import re
import sys
from pathlib import Path

PKG_DIR = Path(__file__).resolve().parent
PROJ = PKG_DIR.parent.parent
if str(PKG_DIR) not in sys.path:
    sys.path.insert(0, str(PKG_DIR))

import forge_lib as FL  # noqa: E402
import domino_lib as DL  # noqa: E402

VERSION = "1.0.0"
SPEC_SCHEMA = "domino-patchpack-spec/1"
MANIFEST_SCHEMA = "domino-patchpack-manifest/1"
PACK_CHECK_SCHEMA = "domino-patchpack-check/1"

DEFAULT_GAME = Path(r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag")
DEFAULT_HASHES = Path(r"D:\AC4-RE\ac4tweaker\hashes\Hashes.hl")
DEFAULT_INVENTORY = PROJ / "extracted" / "logic" / "inventory" / "domino_inventory.tsv"
DEFAULT_TEMPLATE_DIR = PROJ / "tools" / "t024"
DEFAULT_STAMP = 0x6D6F6D31  # T-024 pinned forge info timestamp ('mom1')
DOMINO_SCRIPT_CLASS = 0xE802B9DA

UPSTREAM_COPIES = [
    ("domino_lib.py", "tools/logic/domino_lib.py"),
    ("forge_lib.py", "tools/t019/forge_lib.py"),
    ("lzo1x.py", "tools/t019/lzo1x.py"),
]

_PATCH_OPS = ("set_field", "set_port_constant", "set_path")
_MOD_NAME_RE = re.compile(r"^[A-Za-z0-9_.-]+$")
_PATH_TOKEN_RE = re.compile(r"\.([A-Za-z_][A-Za-z0-9_]*)|\[(-?\d+)\]")
_HEXINT_RE = re.compile(r"^[+-]?0[xX][0-9a-fA-F]+$")


class PatchPackError(Exception):
    """Deterministic build/check failure."""


# ---------------------------------------------------------------------------------------------
# small helpers
# ---------------------------------------------------------------------------------------------
def sha256_bytes(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def sha256_file(path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def parse_id(v) -> int:
    if isinstance(v, bool):
        raise PatchPackError("invalid id %r" % (v,))
    if isinstance(v, int):
        return v
    if isinstance(v, str):
        s = v.strip()
        if _HEXINT_RE.match(s):
            return int(s, 16)
        if s.isdigit():
            return int(s)
        if re.match(r"^[0-9a-fA-F]{6,16}$", s):
            return int(s, 16)
    raise PatchPackError("invalid id %r" % (v,))


def hexid(v: int) -> str:
    return "0x%x" % int(v)


def canon(v) -> str:
    """Type-preserving canonical JSON text (distinguishes 2 vs 2.0, tuples, bytes)."""
    return json.dumps(DL.to_json(v), sort_keys=True, separators=(",", ":"), ensure_ascii=True)


def values_equal(a, b) -> bool:
    return canon(a) == canon(b)


def json_to_value(v):
    """JSON value -> decoded-tree value; `{"$t":[...]}` -> tuple, `{"$b":"hex"}` -> bytes."""
    return DL.from_json(copy.deepcopy(v))


def resolve_path(p, base_dir=None) -> Path:
    p = str(p)
    q = Path(p)
    if q.is_absolute():
        return q
    if base_dir is not None:
        cand = Path(base_dir) / q
        if cand.exists():
            return cand
    return PROJ / q


def canonical_manifest_sha(manifest: dict) -> str:
    m = {k: v for k, v in manifest.items() if k != "integrity"}
    blob = json.dumps(m, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("utf-8")
    return sha256_bytes(blob)


def byte_diffs(a: bytes, b: bytes, max_list=None):
    """Exact byte diffs [[offset, before, after], ...] over the common prefix; plus lengths."""
    n = min(len(a), len(b))
    diffs = [[i, a[i], b[i]] for i in range(n) if a[i] != b[i]]
    out = {"len_before": len(a), "len_after": len(b), "diff_count": len(diffs), "diffs": diffs}
    if max_list is not None and len(diffs) > max_list:
        out["diffs"] = diffs[:max_list]
        out["truncated"] = True
    return out


def tree_summary(refl, tree) -> dict:
    counts = {}
    for obj, _path in iter_objects(tree):
        if isinstance(obj.get("_class"), int):
            cn = refl.nm(obj["_class"])
            counts[cn] = counts.get(cn, 0) + 1
    holders = []
    for h in tree.get("EngineScriptObjectHolder") or []:
        if isinstance(h, dict) and isinstance(h.get("_class"), int):
            holders.append({
                "class": refl.nm(h["_class"]),
                "id": hexid(h.get("_id", 0)),
                "text": h.get("Text", ""),
            })
    return {
        "root_class": refl.nm(tree.get("_class", 0)),
        "root_id": hexid(tree.get("_id", 0)),
        "object_count": sum(counts.values()),
        "object_counts_by_class": dict(sorted(counts.items())),
        "holder_count": len(holders),
        "holders": holders,
    }


def decode_checked(refl, body: bytes, what="record"):
    try:
        tree, rem = DL.decode_record(refl, body)
    except Exception as ex:
        raise PatchPackError("%s: decode failed: %s" % (what, ex))
    if rem != 0:
        raise PatchPackError("%s: decode left %d trailing bytes" % (what, rem))
    enc = DL.encode_record(refl, tree)
    if enc != body:
        raise PatchPackError("%s: lossless round-trip mismatch (encode(decode(x)) != x)" % what)
    return tree


def encode_checked(refl, tree, what="patched record"):
    enc = DL.encode_record(refl, tree)
    try:
        dec, rem = DL.decode_record(refl, enc)
    except Exception as ex:
        raise PatchPackError("%s: re-decode failed: %s" % (what, ex))
    if rem != 0:
        raise PatchPackError("%s: re-decode left %d trailing bytes" % (what, rem))
    if DL.encode_record(refl, dec) != enc:
        raise PatchPackError("%s: re-encode round-trip mismatch" % what)
    return enc, dec


# ---------------------------------------------------------------------------------------------
# reflection cache
# ---------------------------------------------------------------------------------------------
_REFL_CACHE = {}


def get_refl(game_dir, hashes_path):
    exe = Path(game_dir) / "AC4BFSP.exe"
    hashes = Path(hashes_path)
    key = (str(exe), str(hashes))
    if key not in _REFL_CACHE:
        if not exe.exists():
            raise PatchPackError("game exe not found: %s" % exe)
        if not hashes.exists():
            raise PatchPackError("Hashes.hl not found: %s" % hashes)
        _REFL_CACHE[key] = DL.DominoReflection(str(exe), str(hashes))
    return _REFL_CACHE[key]


def env_info(game_dir, hashes_path):
    exe = Path(game_dir) / "AC4BFSP.exe"
    hashes = Path(hashes_path)
    return {
        "game_dir": str(Path(game_dir)),
        "exe": str(exe),
        "exe_sha256": sha256_file(exe),
        "exe_bytes": exe.stat().st_size,
        "hashes": str(hashes),
        "hashes_sha256": sha256_file(hashes),
    }


# ---------------------------------------------------------------------------------------------
# tree traversal / selectors
# ---------------------------------------------------------------------------------------------
def iter_objects(o, path="$"):
    """Deterministic pre-order walk over every dict in the decoded tree."""
    if isinstance(o, dict):
        yield o, path
        for k, v in o.items():
            if isinstance(v, (dict, list, tuple)):
                yield from iter_objects(v, "%s.%s" % (path, k))
    elif isinstance(o, (list, tuple)):
        for i, v in enumerate(o):
            if isinstance(v, (dict, list, tuple)):
                yield from iter_objects(v, "%s[%d]" % (path, i))


def _class_ok(refl, obj, cls) -> bool:
    if not isinstance(obj.get("_class"), int):
        return False
    if isinstance(cls, bool):
        return False
    if isinstance(cls, int):
        return obj["_class"] == cls
    if isinstance(cls, str):
        if cls.lower().startswith("0x"):
            return obj["_class"] == int(cls, 16)
        return refl.nm(obj["_class"]) == cls
    raise PatchPackError("selector class must be a name, int or 0x-hex string")


def obj_matches(refl, obj, sel: dict) -> bool:
    if not isinstance(sel, dict):
        raise PatchPackError("selector must be an object")
    if "class" in sel and not _class_ok(refl, obj, sel["class"]):
        return False
    if "id" in sel:
        if obj.get("_id") != parse_id(sel["id"]):
            return False
    if "text" in sel:
        if obj.get("Text") != sel["text"]:
            return False
    for k, v in (sel.get("where") or {}).items():
        if k not in obj or not values_equal(obj[k], json_to_value(v)):
            return False
    for k, v in (sel.get("where_not") or {}).items():
        if k in obj and values_equal(obj[k], json_to_value(v)):
            return False
    return True


def select_one(refl, tree, sel: dict, ctx: str):
    if not isinstance(sel, dict) or not sel:
        raise PatchPackError("%s: patch needs a non-empty 'match' selector" % ctx)
    hits = [(o, p) for o, p in iter_objects(tree) if obj_matches(refl, o, sel)]
    if not hits:
        raise PatchPackError("%s: selector %s matched 0 objects" % (ctx, json.dumps(sel, sort_keys=True)))
    if "index" in sel:
        idx = int(sel["index"])
        if not (0 <= idx < len(hits)):
            raise PatchPackError("%s: selector index %d out of range (matched %d)" % (ctx, idx, len(hits)))
        return hits[idx]
    if len(hits) != 1:
        raise PatchPackError("%s: selector %s matched %d objects; refine with id/where/index"
                             % (ctx, json.dumps(sel, sort_keys=True), len(hits)))
    return hits[0]


def _match_brief(refl, obj, path) -> dict:
    cls = obj.get("_class")
    return {
        "class": refl.nm(cls) if isinstance(cls, int) else None,
        "class_crc": hexid(cls) if isinstance(cls, int) else None,
        "id": hexid(obj["_id"]) if isinstance(obj.get("_id"), int) else None,
        "text": obj.get("Text"),
        "path": path,
    }


def _handle_target(v):
    if isinstance(v, tuple) and len(v) >= 2 and v[0] in ("handle", "ptr", "ref"):
        return v[-1]
    return None


def _validate_typed(base_type, new, ctx):
    if base_type is None:
        return
    if base_type == 10:  # Float
        if isinstance(new, bool) or not isinstance(new, (int, float)):
            raise PatchPackError("%s: Float constant requires a JSON number, got %r" % (ctx, new))
    elif base_type in (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0x19):  # integer / bool-as-u8
        if isinstance(new, bool) or not isinstance(new, int):
            raise PatchPackError("%s: integer constant (BaseType %d) requires a JSON int, got %r"
                                 % (ctx, base_type, new))


def _set_dyn_slot(dyn, dyn_index, new, expect_old, ctx, base_type=None):
    if not isinstance(dyn, list) or not dyn:
        raise PatchPackError("%s: _dyn list missing/empty" % ctx)
    di = int(dyn_index)
    if di < 0:
        di += len(dyn)
    if not (0 <= di < len(dyn)):
        raise PatchPackError("%s: dyn_index %d out of range (len %d)" % (ctx, dyn_index, len(dyn)))
    slot = dyn[di]
    if not isinstance(slot, list) or len(slot) < 6:
        raise PatchPackError("%s: _dyn[%d] is not a 6-element property slot" % (ctx, di))
    before = slot[5]
    if expect_old is not None:
        exp = json_to_value(expect_old)
        if not values_equal(before, exp):
            raise PatchPackError("%s: expect_old mismatch: have %s, expected %s"
                                 % (ctx, canon(before), canon(exp)))
    _validate_typed(base_type if base_type is not None else (slot[3] & 0x3F), new, ctx)
    if values_equal(before, new):
        raise PatchPackError("%s: value unchanged (%s)" % (ctx, canon(before)))
    slot[5] = new
    return di, before


def parse_path(path: str):
    if not isinstance(path, str) or not path:
        raise PatchPackError("path must be a non-empty string")
    toks = []
    if path.startswith("$"):
        pos = 1
        if len(path) > 1 and path[1] not in ".[":
            raise PatchPackError("bad path %r (expected $.Field or $[i])" % path)
    else:
        m = re.match(r"^([A-Za-z_][A-Za-z0-9_]*)", path)
        if not m:
            raise PatchPackError("bad path %r (expected e.g. EngineScriptObjectHolder[0].Field or $.Field)" % path)
        toks.append(m.group(1))
        pos = m.end()
    while pos < len(path):
        m = _PATH_TOKEN_RE.match(path, pos)
        if not m:
            raise PatchPackError("bad path %r at offset %d" % (path, pos))
        if m.group(1) is not None:
            toks.append(m.group(1))
        else:
            toks.append(int(m.group(2)))
        pos = m.end()
    if not toks:
        raise PatchPackError("empty path %r" % path)
    return toks


def _traverse_parent(tree, toks, path):
    cur = tree
    for t in toks[:-1]:
        if isinstance(t, str):
            if not isinstance(cur, dict) or t not in cur:
                raise PatchPackError("path %r: missing key %r" % (path, t))
            cur = cur[t]
        else:
            if not isinstance(cur, (list, tuple)) or not (-len(cur) <= t < len(cur)):
                raise PatchPackError("path %r: bad index %d" % (path, t))
            cur = cur[t]
    return cur


def _path_get(tree, path):
    toks = parse_path(path)
    parent = _traverse_parent(tree, toks, path)
    last = toks[-1]
    if isinstance(last, str):
        if not isinstance(parent, dict) or last not in parent:
            raise PatchPackError("path %r: missing key %r" % (path, last))
        return parent[last]
    if not isinstance(parent, (list, tuple)) or not (-len(parent) <= last < len(parent)):
        raise PatchPackError("path %r: bad index %d" % (path, last))
    return parent[last]


def _path_set(tree, path, new, expect_old, ctx):
    toks = parse_path(path)
    parent = _traverse_parent(tree, toks, path)
    last = toks[-1]
    if isinstance(last, str):
        if not isinstance(parent, dict) or last not in parent:
            raise PatchPackError("%s: path %r missing key %r" % (ctx, path, last))
        before = parent[last]
        if expect_old is not None and not values_equal(before, json_to_value(expect_old)):
            raise PatchPackError("%s: path %r expect_old mismatch: have %s, expected %s"
                                 % (ctx, path, canon(before), canon(json_to_value(expect_old))))
        if values_equal(before, new):
            raise PatchPackError("%s: path %r value unchanged (%s)" % (ctx, path, canon(before)))
        parent[last] = new
        return before
    if not isinstance(parent, list):
        raise PatchPackError("%s: path %r cannot assign index %d into %s (tuple is immutable)"
                             % (ctx, path, last, type(parent).__name__))
    if not (-len(parent) <= last < len(parent)):
        raise PatchPackError("%s: path %r index %d out of range" % (ctx, path, last))
    before = parent[last]
    if expect_old is not None and not values_equal(before, json_to_value(expect_old)):
        raise PatchPackError("%s: path %r expect_old mismatch: have %s, expected %s"
                             % (ctx, path, canon(before), canon(json_to_value(expect_old))))
    if values_equal(before, new):
        raise PatchPackError("%s: path %r value unchanged (%s)" % (ctx, path, canon(before)))
    parent[last] = new
    return before


def apply_patch(refl, tree, patch: dict, idx: int):
    """Apply one declarative patch to the decoded tree; returns list of change records."""
    ctx = "patch[%d]" % idx
    if not isinstance(patch, dict):
        raise PatchPackError("%s: patch must be an object" % ctx)
    op = patch.get("op")
    if op not in _PATCH_OPS:
        raise PatchPackError("%s: unsupported op %r (supported: %s)" % (ctx, op, ", ".join(_PATCH_OPS)))
    if "value" not in patch:
        raise PatchPackError("%s: missing 'value'" % ctx)
    new = json_to_value(patch["value"])
    expect_old = patch.get("expect_old", None)
    changes = []

    if op == "set_field":
        target, path = select_one(refl, tree, patch.get("match"), ctx)
        field = patch.get("field")
        if not isinstance(field, str) or field not in target:
            raise PatchPackError("%s: field %r not present on matched object %s" % (ctx, field, path))
        before = target[field]
        if expect_old is not None and not values_equal(before, json_to_value(expect_old)):
            raise PatchPackError("%s: field %s expect_old mismatch: have %s, expected %s"
                                 % (ctx, field, canon(before), canon(json_to_value(expect_old))))
        if values_equal(before, new):
            raise PatchPackError("%s: field %s value unchanged (%s)" % (ctx, field, canon(before)))
        target[field] = new
        changes.append({
            "op": op, "path": "%s.%s" % (path, field), "matched": _match_brief(refl, target, path),
            "field": field, "before": DL.to_json(before), "after": DL.to_json(new),
        })
        return changes

    if op == "set_port_constant":
        target, path = select_one(refl, tree, patch.get("match"), ctx)
        via = patch.get("via", "constant_data")
        di_req = patch.get("dyn_index", 0)
        extra = {}
        if via == "constant_data":
            cd = target.get("ConstantData")
            if not isinstance(cd, dict):
                raise PatchPackError("%s: matched object has no ConstantData" % ctx)
            args = cd.get("Arguments") or []
            port_index = None
            arg_id = None
            if "constant_index" in patch:
                ci = int(patch["constant_index"])
                if not (0 <= ci < len(args)):
                    raise PatchPackError("%s: constant_index %d out of range (len %d)" % (ctx, ci, len(args)))
                ent_idx, entry = ci, args[ci]
                if "arg_id" in patch:
                    arg_id = parse_id(patch["arg_id"])
            else:
                if "arg_id" in patch:
                    arg_id = parse_id(patch["arg_id"])
                elif "port_index" in patch:
                    port_index = int(patch["port_index"])
                    op_args = target.get("Arguments") or []
                    hits = [a for a in op_args if isinstance(a, dict) and a.get("IndexInOperator") == port_index]
                    if len(hits) != 1:
                        raise PatchPackError("%s: port_index %d matched %d operator arguments"
                                             % (ctx, port_index, len(hits)))
                    arg_id = hits[0].get("_id")
                else:
                    raise PatchPackError("%s: set_port_constant needs port_index, arg_id or constant_index" % ctx)
                hits = [(i, a) for i, a in enumerate(args)
                        if isinstance(a, dict) and _handle_target(a.get("Arg")) == arg_id]
                if len(hits) != 1:
                    raise PatchPackError("%s: ConstantData.Arguments entry for arg %s matched %d (need 1)"
                                         % (ctx, hexid(arg_id) if arg_id is not None else None, len(hits)))
                ent_idx, entry = hits[0]
            if not isinstance(entry, dict):
                raise PatchPackError("%s: ConstantData argument entry is not an object" % ctx)
            dp = entry.get("Data") or {}
            value_node = dp.get("Value")
            if not isinstance(value_node, dict) or not isinstance(value_node.get("_dyn"), list):
                raise PatchPackError("%s: ConstantData entry has no Data.Value._dyn" % ctx)
            dyn = value_node["_dyn"]
            td = value_node.get("TypeData") or {}
            base_type = td.get("BaseType")
            sub = "ConstantData.Arguments[%d].Data.Value._dyn[%d][5]" % (ent_idx, int(di_req))
            extra = {"via": via, "constant_index": ent_idx,
                     "arg_id": hexid(_handle_target(entry.get("Arg"))) if _handle_target(entry.get("Arg")) is not None else None,
                     "port_index": port_index, "base_type": base_type}
        elif via == "initial_value":
            iv = target.get("InitialValue")
            if not isinstance(iv, dict) or not isinstance(iv.get("Value"), dict):
                raise PatchPackError("%s: matched object has no InitialValue.Value" % ctx)
            value_node = iv["Value"]
            dyn = value_node.get("_dyn")
            base_type = (value_node.get("TypeData") or {}).get("BaseType")
            sub = "InitialValue.Value._dyn[%d][5]" % int(di_req)
            extra = {"via": via, "base_type": base_type}
        elif via == "dyn":
            dyn = target.get("_dyn")
            base_type = None
            sub = "_dyn[%d][5]" % int(di_req)
            extra = {"via": via}
        else:
            raise PatchPackError("%s: unsupported via %r (constant_data, initial_value, dyn)" % (ctx, via))
        if "expect_type" in patch:
            if base_type != int(patch["expect_type"]):
                raise PatchPackError("%s: expect_type mismatch: have %r, expected %r"
                                     % (ctx, base_type, patch["expect_type"]))
        di, before = _set_dyn_slot(dyn, di_req, new, expect_old, ctx, base_type=base_type)
        ch = {
            "op": op, "path": "%s.%s" % (path, sub),
            "matched": _match_brief(refl, target, path),
            "before": DL.to_json(before), "after": DL.to_json(new),
            "base_type": base_type, "dyn_index": di,
        }
        ch.update(extra)
        changes.append(ch)
        return changes

    # set_path
    treepath = patch.get("path")
    before = _path_set(tree, treepath, new, expect_old, ctx)
    changes.append({
        "op": op, "path": treepath, "before": DL.to_json(before), "after": DL.to_json(new),
    })
    return changes


def edit_record(refl, body: bytes, patches, ctx="record"):
    """Decode -> verify lossless -> apply patches -> encode -> verify -> exact byte diffs."""
    tree_before = decode_checked(refl, body, ctx)
    tree = copy.deepcopy(tree_before)
    changes = []
    for i, patch in enumerate(patches):
        changes.extend(apply_patch(refl, tree, patch, i))
    if not changes:
        raise PatchPackError("%s: spec applied no changes" % ctx)
    enc, _dec2 = encode_checked(refl, tree, ctx)
    if enc == body:
        raise PatchPackError("%s: patched body is byte-identical to baseline body" % ctx)
    bd = byte_diffs(body, enc)
    return {
        "enc": enc,
        "summary_before": tree_summary(refl, tree_before),
        "summary_after": tree_summary(refl, tree),
        "changes": changes,
        "byte_diff": bd,
    }


# ---------------------------------------------------------------------------------------------
# spec validation / inventory mapping
# ---------------------------------------------------------------------------------------------
def validate_spec(spec: dict):
    if not isinstance(spec, dict):
        raise PatchPackError("spec root must be an object")
    if spec.get("schema") != SPEC_SCHEMA:
        raise PatchPackError("spec schema must be %r, got %r" % (SPEC_SCHEMA, spec.get("schema")))
    if not isinstance(spec.get("name"), str) or not spec["name"]:
        raise PatchPackError("spec.name (non-empty string) is required")
    mode = spec.get("mode")
    if mode not in ("override", "carrier"):
        raise PatchPackError("spec.mode must be 'override' or 'carrier', got %r" % (mode,))
    mod_name = spec.get("mod_name")
    if not isinstance(mod_name, str) or not _MOD_NAME_RE.match(mod_name):
        raise PatchPackError("spec.mod_name must match %s" % _MOD_NAME_RE.pattern)
    stamp = spec.get("forge_stamp", DEFAULT_STAMP)
    if isinstance(stamp, str):
        stamp = parse_id(stamp)
    if isinstance(stamp, bool) or not isinstance(stamp, int) or not (0 <= stamp <= 0xFFFFFFFF):
        raise PatchPackError("spec.forge_stamp must be a u32 (int or 0x-hex string)")
    patches = spec.get("patches")
    if not isinstance(patches, list) or not patches:
        raise PatchPackError("spec.patches must be a non-empty list")
    for i, p in enumerate(patches):
        if not isinstance(p, dict) or p.get("op") not in _PATCH_OPS:
            raise PatchPackError("spec.patches[%d]: op must be one of %s" % (i, _PATCH_OPS))
        if "value" not in p:
            raise PatchPackError("spec.patches[%d]: 'value' is required" % i)
        if p["op"] in ("set_field", "set_port_constant") and not isinstance(p.get("match"), dict):
            raise PatchPackError("spec.patches[%d]: 'match' selector object is required" % i)
        if p["op"] == "set_path" and not isinstance(p.get("path"), str):
            raise PatchPackError("spec.patches[%d]: 'path' string is required" % i)
    if mode == "override":
        t = spec.get("target")
        if not isinstance(t, dict) or (t.get("resource_id") is None and not t.get("source_bin")):
            raise PatchPackError("override spec needs target.resource_id and/or target.source_bin")
    else:
        c = spec.get("carrier")
        if not isinstance(c, dict) or not c.get("source_forge") or c.get("entry_id") is None or c.get("script_id") is None:
            raise PatchPackError("carrier spec needs carrier.{source_forge,entry_id,script_id}")


def load_inventory(inv_path) -> list:
    import csv
    p = Path(inv_path)
    if not p.exists():
        raise PatchPackError("inventory not found: %s" % p)
    with open(p, "r", encoding="utf-8", newline="") as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    need = {"archive", "entry_id", "entry_name", "entry_type_hash", "entry_size", "record_id_hex",
            "body_bytes", "body_sha256", "record_name", "record_index"}
    if not rows or not need.issubset(rows[0].keys()):
        raise PatchPackError("inventory %s lacks expected columns" % p)
    return rows


def rows_for_rid(rows, rid: int) -> list:
    target = hexid(rid).lower()
    out = []
    for r in rows:
        try:
            if int(r["record_id_hex"], 16) == rid:
                out.append(r)
        except Exception:
            continue
    return out


def _group_rows(rows):
    groups = {}
    for r in rows:
        key = (r["archive"], r["entry_id"])
        g = groups.get(key)
        if g is None:
            g = groups[key] = {
                "archive": r["archive"],
                "archive_kind": r.get("archive_kind", ""),
                "forge_version": r.get("forge_version", ""),
                "entry_id": hexid(parse_id(r["entry_id"])),
                "entry_name": r["entry_name"],
                "entry_type_hash": hexid(parse_id(r["entry_type_hash"])),
                "entry_type_name": r.get("entry_type_name", ""),
                "entry_size": int(r["entry_size"]),
                "instance_count": 0,
                "record_indices": [],
                "record_names": [],
                "body_bytes": sorted({int(r["body_bytes"]) for r in rows if (r["archive"], r["entry_id"]) == key}),
                "body_sha256s": sorted({r["body_sha256"] for r in rows if (r["archive"], r["entry_id"]) == key}),
                "selected": False,
                "reason": "",
            }
        g["instance_count"] += 1
        g["record_indices"].append(int(r["record_index"]))
        if r["record_name"] not in g["record_names"]:
            g["record_names"].append(r["record_name"])
        groups[key] = g
    out = sorted(groups.values(), key=lambda g: (g["archive"], parse_id(g["entry_id"])))
    return out


def select_copies(rows, rid: int, cfg: dict):
    """Resolve inventory rows -> deterministic per-(archive, entry) copy groups + selection."""
    cfg = cfg or {}
    policy = cfg.get("policy", "all_non_backup")
    if policy not in ("all_non_backup", "all", "first_non_backup", "first", "smallest_entry"):
        raise PatchPackError("copies.policy unsupported: %r" % (policy,))
    exclude_backup = cfg.get("exclude_backup_archives", True)
    archives = cfg.get("archives")
    entries = cfg.get("entries")
    exclude_archives = set(cfg.get("exclude_archives") or [])
    max_copies = cfg.get("max_copies")
    groups = _group_rows(rows)
    warnings = []
    eligible = []
    for g in groups:
        if g["archive"] in exclude_archives:
            g["reason"] = "archive excluded by copies.exclude_archives"
            continue
        if archives is not None and g["archive"] not in archives:
            g["reason"] = "archive not in copies.archives allowlist"
            continue
        if entries is not None and g["entry_name"] not in entries:
            g["reason"] = "entry not in copies.entries allowlist"
            continue
        if exclude_backup and (g["archive_kind"] == "backup" or Path(g["archive"]).name.startswith("_DataPC")):
            g["reason"] = "backup archive excluded by copies.exclude_backup_archives"
            continue
        eligible.append(g)
    if not eligible:
        raise PatchPackError("no eligible copies of %s after filters (total groups %d)"
                             % (hexid(rid), len(groups)))
    if policy in ("all_non_backup", "all"):
        chosen = list(eligible)
    elif policy in ("first_non_backup", "first"):
        chosen = sorted(eligible, key=lambda g: (g["archive"], parse_id(g["entry_id"])))[:1]
    else:  # smallest_entry
        chosen = sorted(eligible, key=lambda g: (g["entry_size"], g["archive"], parse_id(g["entry_id"])))[:1]
    if max_copies is not None:
        mc = int(max_copies)
        if mc < 1:
            raise PatchPackError("copies.max_copies must be >= 1")
        keep = {(g["archive"], g["entry_id"]) for g in sorted(chosen, key=lambda g: (g["archive"], parse_id(g["entry_id"])))[:mc]}
        chosen = [g for g in chosen if (g["archive"], g["entry_id"]) in keep]
    chosen_keys = {(g["archive"], g["entry_id"]) for g in chosen}
    for g in eligible:
        if (g["archive"], g["entry_id"]) in chosen_keys:
            g["selected"] = True
            g["reason"] = "selected (policy=%s)" % policy
        else:
            g["reason"] = "eligible but not selected (policy=%s)" % policy
    # deduplicate by entry file_id: one forge entry per file_id
    by_eid = {}
    final_chosen = []
    for g in chosen:
        eid = g["entry_id"]
        prev = by_eid.get(eid)
        if prev is None:
            by_eid[eid] = g
            final_chosen.append(g)
                # keep archive order
        else:
            if sorted(prev["body_sha256s"]) != sorted(g["body_sha256s"]):
                raise PatchPackError(
                    "entry file_id %s appears in %s and %s with different record bodies; a Mods forge "
                    "can override a file_id only once (narrow copies.archives/entries)"
                    % (eid, prev["archive"], g["archive"]))
            g["selected"] = False
            g["reason"] = "duplicate file_id %s already overridden from %s" % (eid, prev["archive"])
            warnings.append("entry_id %s appears in multiple archives with identical body; overridden once from %s (skipped %s)"
                            % (eid, prev["archive"], g["archive"]))
    final_chosen.sort(key=lambda g: (parse_id(g["entry_id"]), g["archive"]))
    # warnings
    skipped = [g for g in groups if not g["selected"]]
    backup_skipped = [g for g in skipped if g["reason"].startswith("backup archive")]
    if backup_skipped:
        warnings.append("%d backup-archive copy group(s) skipped (not loaded from retail): %s"
                        % (len(backup_skipped), ", ".join("%s:%s" % (g["archive"], g["entry_name"]) for g in backup_skipped)))
    not_overridden = [g for g in skipped if not g["reason"].startswith("backup archive")]
    if not_overridden:
        warnings.append("%d retail copy group(s) NOT overridden; unpatched copies remain in the install: %s"
                        % (len(not_overridden), "; ".join("%s:%s" % (g["archive"], g["entry_name"]) for g in not_overridden[:12])
                           + (" ..." if len(not_overridden) > 12 else "")))
    if len(final_chosen) > 1:
        warnings.append("%d host entries overridden (file_ids: %s); all must be loaded for the patch to be complete"
                        % (len(final_chosen), ", ".join(g["entry_id"] for g in final_chosen)))
    all_shas = sorted({s for g in final_chosen for s in g["body_sha256s"]})
    if len(all_shas) > 1:
        warnings.append("selected copies carry %d distinct target-record bodies; each copy is patched independently"
                        % len(all_shas))
    if len(rows) != sum(g["instance_count"] for g in groups):
        raise PatchPackError("inventory row accounting mismatch")
    return final_chosen, groups, warnings


def _check_df_pair(df0, df1, target_indices):
    if len(df0.records) != len(df1.records):
        raise PatchPackError("datafile record count changed %d -> %d" % (len(df0.records), len(df1.records)))
    tset = set(target_indices)
    for j, (a, b) in enumerate(zip(df0.records, df1.records)):
        if (a.id, a.cls, a.name, a.name_len_raw, a.prefix, a.extra) != (b.id, b.cls, b.name, b.name_len_raw, b.prefix, b.extra):
            raise PatchPackError("non-body record metadata changed at index %d" % j)
        if j in tset:
            if a.body == b.body:
                raise PatchPackError("target record index %d body unchanged" % j)
        else:
            if a.body != b.body:
                raise PatchPackError("non-target record index %d body changed" % j)


def _make_target_record_entry(refl, idx, rec, res, patches):
    return {
        "record_index": idx,
        "record_id": hexid(rec.id),
        "record_class": hexid(rec.cls),
        "record_name": rec.name,
        "source_body": {"bytes": len(rec.body), "sha256": sha256_bytes(rec.body)},
        "baseline_body": {"bytes": len(rec.body), "sha256": sha256_bytes(rec.body)},
        "patched_body": {"bytes": len(res["enc"]), "sha256": sha256_bytes(res["enc"])},
        "byte_diffs": res["byte_diff"]["diffs"],
        "byte_diff_count": res["byte_diff"]["diff_count"],
        "len_before": res["byte_diff"]["len_before"],
        "len_after": res["byte_diff"]["len_after"],
        "decoded_before": res["summary_before"],
        "decoded_after": res["summary_after"],
        "patch_results": res["changes"],
    }


def _base_entry_meta(recs_total, target_records):
    return {"records_total": recs_total, "target_record_count": len(target_records)}


# ---------------------------------------------------------------------------------------------
# build: override mode
# ---------------------------------------------------------------------------------------------
def _build_override(spec, spec_dir, refl, game_dir, inv_path):
    target = spec.get("target") or {}
    copies_cfg = spec.get("copies") or {}
    patches = spec["patches"]
    warnings = []
    inv_rows = load_inventory(inv_path)
    src_body = None
    src_path = None
    if target.get("source_bin"):
        src_path = resolve_path(target["source_bin"], base_dir=spec_dir)
        if not src_path.exists():
            raise PatchPackError("target.source_bin not found: %s" % src_path)
        src_body = src_path.read_bytes()
        src_tree = decode_checked(refl, src_body, "source_bin %s" % src_path)
        root_id = src_tree.get("_id")
        rid = parse_id(target["resource_id"]) if target.get("resource_id") is not None else root_id
        if root_id != rid:
            raise PatchPackError("source_bin root _id %s != target.resource_id %s" % (hexid(root_id), hexid(rid)))
        if target.get("source_body_sha256") and sha256_bytes(src_body) != target["source_body_sha256"]:
            raise PatchPackError("source_bin sha256 %s != target.source_body_sha256" % sha256_bytes(src_body))
    else:
        rid = parse_id(target["resource_id"])
    rows = rows_for_rid(inv_rows, rid)
    if not rows:
        raise PatchPackError("resource id %s not found in inventory %s" % (hexid(rid), inv_path))
    selected, groups, sel_warnings = select_copies(rows, rid, copies_cfg)
    warnings.extend(sel_warnings)
    if src_body is not None:
        src_sha = sha256_bytes(src_body)
        for g in selected:
            if src_sha not in g["body_sha256s"]:
                if not target.get("allow_source_body_mismatch"):
                    raise PatchPackError("source_bin body sha %s is not among the selected copy bodies %s (%s:%s)"
                                         % (src_sha, g["body_sha256s"], g["archive"], g["entry_name"]))
                warnings.append("source_bin body sha %s differs from selected copy %s:%s; retail body patched"
                                % (src_sha, g["archive"], g["entry_name"]))
    entries_json = []
    forge_entries = []
    source_records = {}

    for g in selected:
        archive_rel = g["archive"].replace("\\", "/")
        forge_path = Path(game_dir) / archive_rel
        if not forge_path.exists():
            raise PatchPackError("retail archive not found: %s" % forge_path)
        eid = parse_id(g["entry_id"])
        try:
            e = FL.find_entry_by_id(str(forge_path), eid)
        except Exception as ex:
            raise PatchPackError("entry %s not found in %s: %s" % (g["entry_id"], forge_path, ex))
        if e.name != g["entry_name"]:
            raise PatchPackError("entry %s name mismatch: retail %r vs inventory %r"
                                 % (g["entry_id"], e.name, g["entry_name"]))
        raw = e.read()
        if len(raw) != g["entry_size"]:
            raise PatchPackError("entry %s size mismatch: retail %d vs inventory %d"
                                 % (g["entry_id"], len(raw), g["entry_size"]))
        try:
            df0 = FL.Datafile(raw)
        except Exception as ex:
            raise PatchPackError("entry %s datafile parse failed: %s" % (g["entry_id"], ex))
        recs_idx = [i for i, r in enumerate(df0.records) if r.id == rid]
        if len(recs_idx) != g["instance_count"]:
            raise PatchPackError("entry %s has %d target record instance(s), inventory says %d"
                                 % (g["entry_id"], len(recs_idx), g["instance_count"]))
        actual_shas = sorted({sha256_bytes(df0.records[i].body) for i in recs_idx})
        if actual_shas != sorted(g["body_sha256s"]):
            raise PatchPackError("entry %s target body sha mismatch: retail %s vs inventory %s"
                                 % (g["entry_id"], actual_shas, sorted(g["body_sha256s"])))
        baseline_stored = df0.serialize()
        df1 = FL.Datafile(raw)
        target_records = []
        for i in recs_idx:
            body = df0.records[i].body
            res = edit_record(refl, body, patches, "%s:%s record %d" % (g["archive"], g["entry_name"], i))
            df1.records[i].body = res["enc"]
            target_records.append(_make_target_record_entry(refl, i, df0.records[i], res, patches))
            source_records.setdefault(sha256_bytes(body), {"bytes": body, "origin": "%s:%s[%d]" % (g["archive"], g["entry_name"], i)})
        patched_stored = df1.serialize()
        chk0 = FL.Datafile(baseline_stored)
        chk1 = FL.Datafile(patched_stored)
        _check_df_pair(chk0, chk1, recs_idx)
        for i in recs_idx:
            if chk0.records[i].body != df0.records[i].body:
                raise PatchPackError("baseline reserialize changed target body at %d" % i)
        for tr, i in zip(target_records, recs_idx):
            if chk1.records[i].body != df1.records[i].body:
                raise PatchPackError("patched stored body mismatch at record %d" % i)
            if sha256_bytes(chk1.records[i].body) != tr["patched_body"]["sha256"]:
                raise PatchPackError("patched stored body sha mismatch at record %d" % i)
        stored_pair_diff = byte_diffs(baseline_stored, patched_stored)
        entries_json.append({
            "entry_id": g["entry_id"],
            "entry_name": e.name,
            "root_class": hexid(e.cls),
            "archive": g["archive"],
            "archive_kind": g["archive_kind"],
            "retail_entry_size": len(raw),
            "retail_entry_sha256": sha256_bytes(raw),
            "records_total": len(df0.records),
            "datafile": {
                "baseline": {
                    "stored_bytes": len(baseline_stored),
                    "stored_sha256": sha256_bytes(baseline_stored),
                    "retail_stored_sha256": sha256_bytes(raw),
                    "retail_stored_matches": baseline_stored == raw,
                    "records_equal_retail": True,
                },
                "patched": {
                    "stored_bytes": len(patched_stored),
                    "stored_sha256": sha256_bytes(patched_stored),
                    "records_equal_retail_except_targets": True,
                },
                "baseline_vs_patched_diff": {
                    "diff_count": stored_pair_diff["diff_count"],
                    "diffs": stored_pair_diff["diffs"],
                    "len_before": stored_pair_diff["len_before"],
                    "len_after": stored_pair_diff["len_after"],
                },
            },
            "target_records": target_records,
        })
        forge_entries.append({
            "entry_id": eid, "root_cls": e.cls, "entry_name": e.name, "archive": g["archive"],
            "baseline_stored": baseline_stored, "patched_stored": patched_stored,
        })

    mapping = {
        "kind": "override",
        "inventory": str(inv_path),
        "policy": copies_cfg.get("policy", "all_non_backup"),
        "policy_config": copies_cfg,
        "inventory_rows_for_target": len(rows),
        "copy_groups_total": len(groups),
        "copy_groups_selected": sum(1 for g in groups if g["selected"]),
        "groups": groups,
        "warnings": warnings,
    }
    target_info = {
        "resource_id": hexid(rid),
        "script_name": selected[0]["record_names"][0] if selected and selected[0]["record_names"] else None,
        "mode": "override",
        "mod_name": spec["mod_name"],
        "source_bin": str(src_path) if src_path is not None else None,
        "source_bin_sha256": sha256_bytes(src_body) if src_body is not None else None,
    }
    return {
        "rid": rid,
        "target_info": target_info,
        "mapping": mapping,
        "entries": entries_json,
        "forge_entries": forge_entries,
        "source_records": source_records,
        "warnings": warnings,
        "inventory_info": {"path": str(inv_path), "sha256": sha256_file(inv_path), "rows_for_target": len(rows)},
    }


# ---------------------------------------------------------------------------------------------
# build: carrier mode (T-024 DomProbe1f path)
# ---------------------------------------------------------------------------------------------
def _build_carrier(spec, spec_dir, refl):
    c = spec["carrier"]
    patches = spec["patches"]
    src_forge = resolve_path(c["source_forge"], base_dir=spec_dir)
    if not src_forge.exists():
        raise PatchPackError("carrier.source_forge not found: %s" % src_forge)
    entry_id = parse_id(c["entry_id"])
    script_id = parse_id(c["script_id"])
    try:
        e = FL.find_entry_by_id(str(src_forge), entry_id)
    except Exception as ex:
        raise PatchPackError("carrier entry %s not found in %s: %s" % (hexid(entry_id), src_forge, ex))
    if c.get("entry_name") and e.name != c["entry_name"]:
        raise PatchPackError("carrier entry name %r != spec %r" % (e.name, c["entry_name"]))
    if c.get("root_class") and e.cls != parse_id(c["root_class"]):
        raise PatchPackError("carrier entry class %s != spec %s" % (hexid(e.cls), c["root_class"]))
    raw = e.read()
    df0 = FL.Datafile(raw)
    recs_idx = [i for i, r in enumerate(df0.records) if r.id == script_id]
    if len(recs_idx) != 1:
        raise PatchPackError("carrier script %s found %d times in entry %s (need 1)"
                             % (hexid(script_id), len(recs_idx), hexid(entry_id)))
    i0 = recs_idx[0]
    base_body = df0.records[i0].body
    if c.get("source_body_sha256") and sha256_bytes(base_body) != c["source_body_sha256"]:
        raise PatchPackError("carrier source body sha %s != spec %s"
                             % (sha256_bytes(base_body), c["source_body_sha256"]))
    res = edit_record(refl, base_body, patches, "carrier %s record %d" % (hexid(script_id), i0))
    df1 = FL.Datafile(raw)
    df1.records[i0].body = res["enc"]
    baseline_stored = raw
    patched_stored = df1.serialize()
    chk1 = FL.Datafile(patched_stored)
    _check_df_pair(df0, chk1, [i0])
    if sha256_bytes(chk1.records[i0].body) != sha256_bytes(res["enc"]):
        raise PatchPackError("carrier patched stored body mismatch")
    stored_pair_diff = byte_diffs(baseline_stored, patched_stored)
    tr = _make_target_record_entry(refl, i0, df0.records[i0], res, patches)
    entries_json = [{
        "entry_id": hexid(entry_id),
        "entry_name": e.name,
        "root_class": hexid(e.cls),
        "archive": None,
        "source_forge": str(src_forge),
        "source_forge_sha256": sha256_file(src_forge),
        "retail_entry_size": len(raw),
        "retail_entry_sha256": sha256_bytes(raw),
        "records_total": len(df0.records),
        "datafile": {
            "baseline": {
                "stored_bytes": len(baseline_stored),
                "stored_sha256": sha256_bytes(baseline_stored),
                "retail_stored_sha256": sha256_bytes(raw),
                "retail_stored_matches": baseline_stored == raw,
                "records_equal_retail": True,
            },
            "patched": {
                "stored_bytes": len(patched_stored),
                "stored_sha256": sha256_bytes(patched_stored),
                "records_equal_retail_except_targets": True,
            },
            "baseline_vs_patched_diff": {
                "diff_count": stored_pair_diff["diff_count"],
                "diffs": stored_pair_diff["diffs"],
                "len_before": stored_pair_diff["len_before"],
                "len_after": stored_pair_diff["len_after"],
            },
        },
        "target_records": [tr],
    }]
    forge_entries = [{
        "entry_id": entry_id, "root_cls": e.cls, "entry_name": e.name, "archive": None,
        "baseline_stored": baseline_stored, "patched_stored": patched_stored,
    }]
    source_records = {sha256_bytes(base_body): {"bytes": base_body, "origin": "%s:%s[%d]" % (str(src_forge), hexid(entry_id), i0)}}
    mapping = {
        "kind": "carrier",
        "carrier": {
            "source_forge": str(src_forge),
            "source_forge_sha256": sha256_file(src_forge),
            "entry_id": hexid(entry_id),
            "entry_name": e.name,
            "root_class": hexid(e.cls),
            "script_id": hexid(script_id),
            "note": "T-024 proven DomProbe1f carrier path; baseline stored datafile is the carrier forge entry, "
                    "re-emitted through forge_lib.write_forge with pinned stamp; inventory mapping not used",
        },
        "policy": "carrier",
        "groups": [{
            "archive": str(src_forge), "archive_kind": "carrier_source", "entry_id": hexid(entry_id),
            "entry_name": e.name, "entry_type_hash": hexid(e.cls), "entry_size": len(raw),
            "instance_count": 1, "record_indices": recs_idx, "record_names": [df0.records[i0].name],
            "body_bytes": [len(base_body)], "body_sha256s": [sha256_bytes(base_body)],
            "selected": True, "reason": "selected (mode=carrier)",
        }],
        "copy_groups_total": 1,
        "copy_groups_selected": 1,
        "warnings": [],
    }
    target_info = {
        "resource_id": hexid(script_id),
        "script_name": df0.records[i0].name,
        "mode": "carrier",
        "mod_name": spec["mod_name"],
        "source_bin": None,
        "source_bin_sha256": None,
    }
    return {
        "rid": script_id,
        "target_info": target_info,
        "mapping": mapping,
        "entries": entries_json,
        "forge_entries": forge_entries,
        "source_records": source_records,
        "warnings": [],
        "inventory_info": None,
    }


# ---------------------------------------------------------------------------------------------
# tool provenance
# ---------------------------------------------------------------------------------------------
def generator_files():
    out = []
    for p in sorted(PKG_DIR.rglob("*")):
        if not p.is_file():
            continue
        rel = p.relative_to(PKG_DIR).as_posix()
        if "__pycache__" in rel or rel.endswith(".pyc"):
            continue
        out.append({"path": rel, "sha256": sha256_file(p), "bytes": p.stat().st_size})
    return out


def upstream_copies():
    out = []
    for local, upstream_rel in UPSTREAM_COPIES:
        lp = PKG_DIR / local
        up = PROJ / upstream_rel
        lsha = sha256_file(lp)
        usha = sha256_file(up) if up.exists() else None
        out.append({"copy": "tools/patchpack/" + local, "source": upstream_rel,
                    "copy_sha256": lsha, "source_sha256": usha, "identical": lsha == usha})
    return out


# ---------------------------------------------------------------------------------------------
# manifest assembly + build
# ---------------------------------------------------------------------------------------------
def _forge_entries_info(path):
    return [{
        "id": hexid(e.id), "name": e.name, "class": hexid(e.cls),
        "offset": e.offset, "size": e.size, "timestamp": e.timestamp,
    } for e in FL.forge_entries(str(path))]


def _compute_diff_bound(entries):
    """Generous sanity bound for forge byte diffs: body diffs + <=4 adler bytes per block + 16."""
    body_diff = 0
    blocks = 0
    for e in entries:
        for tr in e["target_records"]:
            body_diff += tr["byte_diff_count"]
            blocks += max(1, (tr["len_after"] + 0x7FFF) // 0x8000)
    return body_diff + 4 * blocks + 16


def build_package(spec_path, out_dir, inventory_path=None, game_dir=None, hashes_path=None,
                  write_sandbox=False, sandbox_dir=None, template_dir=None, verbose=True):
    spec_path = Path(spec_path).resolve()
    out_dir = Path(out_dir)
    inv_path = Path(inventory_path) if inventory_path else DEFAULT_INVENTORY
    game_dir = Path(game_dir) if game_dir else DEFAULT_GAME
    hashes_path = Path(hashes_path) if hashes_path else DEFAULT_HASHES
    if not spec_path.exists():
        raise PatchPackError("spec not found: %s" % spec_path)
    spec_bytes = spec_path.read_bytes()
    try:
        spec = json.loads(spec_bytes.decode("utf-8"))
    except Exception as ex:
        raise PatchPackError("spec JSON parse failed: %s" % ex)
    validate_spec(spec)
    out_dir.mkdir(parents=True, exist_ok=True)
    refl = get_refl(game_dir, hashes_path)
    mode = spec["mode"]
    mod_name = spec["mod_name"]
    raw_stamp = spec.get("forge_stamp", DEFAULT_STAMP)
    stamp = parse_id(raw_stamp) if isinstance(raw_stamp, str) else raw_stamp

    if mode == "override":
        built = _build_override(spec, spec_path.parent, refl, game_dir, inv_path)
    else:
        built = _build_carrier(spec, spec_path.parent, refl)

    # write package artifacts
    (out_dir / "spec.json").write_bytes(spec_bytes)
    source_meta = []
    source_dir = out_dir / "source"
    source_dir.mkdir(parents=True, exist_ok=True)
    for sha, info in sorted(built["source_records"].items()):
        fname = "source/%s_%s.bin" % (built["target_info"]["resource_id"].replace("0x", ""), sha[:16])
        (out_dir / fname).write_bytes(info["bytes"])
        source_meta.append({
            "file": fname, "sha256": sha, "bytes": len(info["bytes"]),
            "resource_id": built["target_info"]["resource_id"], "origin": info["origin"],
        })

    forge_entries = built["forge_entries"]
    outputs = {}
    for side in ("baseline", "patched"):
        rel = "%s/Mods/%s/DataPC_%s.forge" % (side, mod_name, mod_name)
        fpath = out_dir / rel
        entries_arg = [(e["entry_id"], e["root_cls"], e["entry_name"], e[side + "_stored"], None) for e in forge_entries]
        FL.write_forge(str(fpath), str(game_dir), entries_arg, stamp=stamp)
        fe = FL.forge_entries(str(fpath))
        if len(fe) != len(forge_entries) + 1 or fe[0].id != 16 or fe[0].name != "GlobalMetaFile":
            raise PatchPackError("forge %s structure unexpected" % fpath)
        for e, real in zip(forge_entries, fe[1:]):
            if (real.id, real.cls, real.name) != (parse_id(e["entry_id"]), e["root_cls"], e["entry_name"]):
                raise PatchPackError("forge %s override entry mismatch" % fpath)
            if real.read() != e[side + "_stored"]:
                raise PatchPackError("forge %s stored bytes mismatch for entry %s" % (fpath, e["entry_id"]))
        outputs[side] = {
            "forge_rel": rel,
            "size": fpath.stat().st_size,
            "sha256": sha256_file(fpath),
            "forge_entries": _forge_entries_info(fpath),
            "records_total": built["entries"][0]["records_total"] if built["entries"] else None,
        }
        # verify real stored bytes sha matches manifest entries datafile stored sha
        for e, real in zip(built["entries"], fe[1:]):
            if sha256_bytes(real.read()) != e["datafile"][side]["stored_sha256"]:
                raise PatchPackError("stored datafile sha mismatch in %s" % fpath)

    b_path = out_dir / outputs["baseline"]["forge_rel"]
    p_path = out_dir / outputs["patched"]["forge_rel"]
    bb, pb = b_path.read_bytes(), p_path.read_bytes()
    fdiff = byte_diffs(bb, pb)
    bound = _compute_diff_bound(built["entries"])
    outputs["forge_diff"] = {
        "size_baseline": len(bb), "size_patched": len(pb), "size_equal": len(bb) == len(pb),
        "diff_count": fdiff["diff_count"], "offsets": [d[0] for d in fdiff["diffs"]],
        "diffs": fdiff["diffs"], "max_allowed": bound, "within_bound": fdiff["diff_count"] <= bound,
    }

    decoded = []
    for e in built["entries"]:
        for tr in e["target_records"]:
            decoded.append({
                "entry_id": e["entry_id"], "record_id": tr["record_id"],
                "before": tr["decoded_before"], "after": tr["decoded_after"],
                "changed_values": tr["patch_results"],
                "byte_diffs": tr["byte_diffs"],
            })

    inputs = {
        "spec": {
            "file": "spec.json", "sha256": sha256_bytes(spec_bytes),
            "source_path": str(spec_path), "name": spec["name"], "mode": mode,
        },
        "inventory": built["inventory_info"],
        "carrier_source_forge": (built["mapping"]["carrier"] if mode == "carrier" else None),
        "source_records": source_meta,
    }

    manifest = {
        "schema": MANIFEST_SCHEMA,
        "generator": {
            "name": "domino_patchpack.py", "version": VERSION, "spec_schema": SPEC_SCHEMA,
            "tool_dir": str(PKG_DIR), "files": generator_files(),
            "upstream_copies": upstream_copies(),
        },
        "environment": env_info(game_dir, hashes_path),
        "inputs": inputs,
        "target": built["target_info"],
        "target_meta": {"forge_stamp": "0x%08x" % stamp, "mod_name": mod_name},
        "mapping": built["mapping"],
        "entries": built["entries"],
        "decoded": decoded,
        "outputs": outputs,
        "patches": spec["patches"],
        "warnings": built["warnings"],
        "static_check": "PENDING",
        "checks": [],
    }

    # self-check before writing integrity
    manifest["checks"] = run_content_checks(out_dir, manifest, refl)
    ok = all(c["ok"] for c in manifest["checks"])
    manifest["static_check"] = "PASS" if ok else "FAIL"
    manifest["integrity"] = {"algorithm": "sha256", "canonical": "json sort_keys compact without integrity",
                             "manifest_canonical_sha256": canonical_manifest_sha(manifest)}
    (out_dir / "manifest.json").write_text(json.dumps(manifest, indent=2, sort_keys=False) + "\n", encoding="utf-8")

    # re-read + full check (integrity included)
    res = check_package(out_dir, refl=refl, verbose=False)
    if verbose:
        print("== domino_patchpack build ==")
        print("spec       :", spec_path)
        print("mode       :", mode, "| mod_name:", mod_name, "| stamp: 0x%08x" % stamp)
        print("target     : rid=%s script=%s" % (built["target_info"]["resource_id"], built["target_info"]["script_name"]))
        print("mapping    : copy groups total=%d selected=%d warnings=%d"
              % (built["mapping"]["copy_groups_total"], built["mapping"]["copy_groups_selected"], len(built["warnings"])))
        for w in built["warnings"]:
            print("WARN       :", w)
        for side in ("baseline", "patched"):
            o = outputs[side]
            print("%-10s : %s  %d B  sha256=%s" % (side, o["forge_rel"], o["size"], o["sha256"]))
        print("forge diff : %d byte(s) (bound %d), offsets=%s"
              % (fdiff["diff_count"], bound, [hex(x) for x in outputs["forge_diff"]["offsets"][:12]]))
        for d in decoded:
            print("diff       : record %s body changes=%d %s"
                  % (d["record_id"], len(d["byte_diffs"]), d["byte_diffs"][:8]))
        print("manifest   :", out_dir / "manifest.json")
        print("static     :", "PASS" if (ok and res["ok"]) else "FAIL", "(%d checks)" % len(res["checks"]))
    if write_sandbox:
        write_sandbox_plan(out_dir, sandbox_dir=sandbox_dir, template_dir=template_dir, verbose=verbose)
    if not (ok and res["ok"]):
        raise PatchPackError("static check failed: " + "; ".join(c["name"] + ": " + c["detail"] for c in res["checks"] if not c["ok"]))
    return {"manifest": manifest, "check": res, "out_dir": str(out_dir)}


# ---------------------------------------------------------------------------------------------
# static checks (content; used by build and check --package)
# ---------------------------------------------------------------------------------------------
def _safe_rel(pkg_dir: Path, rel: str) -> Path:
    p = (pkg_dir / rel).resolve()
    root = pkg_dir.resolve()
    if root != p and root not in p.parents:
        raise PatchPackError("path escapes package dir: %r" % rel)
    return p


def run_content_checks(pkg_dir: Path, manifest: dict, refl) -> list:
    """Return [{name, ok, detail}] recomputing every claim from files in pkg_dir."""
    pkg_dir = Path(pkg_dir)
    checks = []

    def chk(name, cond, detail=""):
        checks.append({"name": name, "ok": bool(cond), "detail": str(detail)})
        return bool(cond)

    # --- generator + environment -----------------------------------------------------------
    try:
        gdir = Path(manifest["generator"]["tool_dir"])
        bad = []
        for f in manifest["generator"]["files"]:
            p = gdir / f["path"]
            if not p.exists() or sha256_file(p) != f["sha256"]:
                bad.append(f["path"])
        chk("generator.files", not bad, "all %d tool file sha256 match" % len(manifest["generator"]["files"])
            if not bad else "mismatch/missing: %s" % bad)
    except Exception as ex:
        chk("generator.files", False, repr(ex))
    try:
        ups = manifest["generator"]["upstream_copies"]
        chk("generator.upstream_copies_identical", all(u["identical"] for u in ups),
            "; ".join("%s==%s" % (u["copy"], u["source"]) for u in ups))
    except Exception as ex:
        chk("generator.upstream_copies_identical", False, repr(ex))
    try:
        env = manifest["environment"]
        exe_ok = Path(env["exe"]).exists() and sha256_file(env["exe"]) == env["exe_sha256"]
        hs_ok = Path(env["hashes"]).exists() and sha256_file(env["hashes"]) == env["hashes_sha256"]
        chk("environment.exe_sha256", exe_ok, env["exe"])
        chk("environment.hashes_sha256", hs_ok, env["hashes"])
    except Exception as ex:
        chk("environment.exe_sha256", False, repr(ex))
        chk("environment.hashes_sha256", False, repr(ex))

    # --- spec + inputs ---------------------------------------------------------------------
    spec = None
    try:
        sp = _safe_rel(pkg_dir, manifest["inputs"]["spec"]["file"])
        sb = sp.read_bytes()
        spec = json.loads(sb.decode("utf-8"))
        chk("inputs.spec_sha256", sha256_bytes(sb) == manifest["inputs"]["spec"]["sha256"],
            "%s sha256=%s" % (sp.name, sha256_bytes(sb)))
        validate_spec(spec)
        chk("inputs.spec_valid", True, "schema=%s mode=%s patches=%d" % (spec["schema"], spec["mode"], len(spec["patches"])))
    except Exception as ex:
        chk("inputs.spec_sha256", False, repr(ex))
        chk("inputs.spec_valid", False, repr(ex))
    try:
        inv = manifest["inputs"]["inventory"]
        if inv is None:
            chk("inputs.inventory_sha256", True, "n/a (carrier mode)")
        else:
            p = Path(inv["path"])
            ok = p.exists() and sha256_file(p) == inv["sha256"]
            chk("inputs.inventory_sha256", ok, inv["path"])
    except Exception as ex:
        chk("inputs.inventory_sha256", False, repr(ex))
    src_by_sha = {}
    try:
        bad = []
        for s in manifest["inputs"]["source_records"]:
            p = _safe_rel(pkg_dir, s["file"])
            if not p.exists():
                bad.append(s["file"] + " missing")
                continue
            b = p.read_bytes()
            if len(b) != s["bytes"] or sha256_bytes(b) != s["sha256"]:
                bad.append(s["file"] + " sha/bytes mismatch")
                continue
            src_by_sha[s["sha256"]] = b
        chk("inputs.source_records", not bad and bool(src_by_sha),
            "%d stored source record(s) verified" % len(src_by_sha) if not bad else "; ".join(bad))
    except Exception as ex:
        chk("inputs.source_records", False, repr(ex))

    # --- load forge outputs ----------------------------------------------------------------
    sides = {}
    for side in ("baseline", "patched"):
        o = manifest["outputs"][side]
        info = {"ok": True, "stored": {}, "entries": {}}
        try:
            fp = _safe_rel(pkg_dir, o["forge_rel"])
            if not fp.exists():
                chk("outputs.%s.forge_exists" % side, False, o["forge_rel"])
                continue
            chk("outputs.%s.forge_exists" % side, True, o["forge_rel"])
            chk("outputs.%s.forge_size" % side, fp.stat().st_size == o["size"], "%d == %d" % (fp.stat().st_size, o["size"]))
            sha = sha256_file(fp)
            chk("outputs.%s.forge_sha256" % side, sha == o["sha256"], sha)
            fe = FL.forge_entries(str(fp))
            chk("outputs.%s.forge_parses_v27" % side, True,
                "%d forge entries (GlobalMetaFile + %d override)" % (len(fe), len(fe) - 1))
            exp_fe = o["forge_entries"]
            same = len(fe) == len(exp_fe) and all(
                (hexid(a.id), a.name, hexid(a.cls), a.offset, a.size) == (b["id"], b["name"], b["class"], b["offset"], b["size"])
                for a, b in zip(fe, exp_fe))
            chk("outputs.%s.forge_entries" % side, same, "%d entries match manifest" % len(fe))
            chk("outputs.%s.global_metafile_first" % side, bool(fe) and fe[0].id == 16 and fe[0].name == "GlobalMetaFile",
                "id=%s name=%s" % (hexid(fe[0].id) if fe else None, fe[0].name if fe else None))
            stored = {hexid(e.id): e.read() for e in fe[1:]}
            info["stored"] = stored
            info["entries"] = {hexid(e.id): e for e in fe}
            sides[side] = info
        except Exception as ex:
            chk("outputs.%s.forge_parses_v27" % side, False, repr(ex))
            sides[side] = info

    # --- per side: stored bytes, datafile parse, record bodies -----------------------------
    parsed_dfs = {"baseline": {}, "patched": {}}
    for side in ("baseline", "patched"):
        info = sides.get(side) or {}
        for e in manifest["entries"]:
            eid = e["entry_id"]
            key = "%s.entry_%s" % (side, eid)
            try:
                stored = info.get("stored", {}).get(eid)
                if stored is None:
                    chk(key + ".override_entry_present", False, "forge entry %s missing" % eid)
                    continue
                exp = e["datafile"][side]
                chk(key + ".stored_sha", sha256_bytes(stored) == exp["stored_sha256"] and len(stored) == exp["stored_bytes"],
                    "%d B sha256=%s" % (len(stored), sha256_bytes(stored)))
                df = FL.Datafile(stored)
                parsed_dfs[side][eid] = df
                chk(key + ".records_total", len(df.records) == e["records_total"], "%d == %d" % (len(df.records), e["records_total"]))
                # baseline/reference record bodies: compare against stored source records
                for tr in e["target_records"]:
                    ri = tr["record_index"]
                    if not (0 <= ri < len(df.records)):
                        chk(key + ".target_index", False, "record_index %d out of range" % ri)
                        continue
                    rec = df.records[ri]
                    tr_meta_ok = (hexid(rec.id) == tr["record_id"] and hexid(rec.cls) == tr["record_class"]
                                  and rec.name == tr["record_name"])
                    chk(key + ".target_meta_%d" % ri, tr_meta_ok,
                        "id=%s cls=%s name=%s" % (hexid(rec.id), hexid(rec.cls), rec.name))
                    bexp = tr["%s_body" % side]
                    chk(key + ".target_body_%d" % ri, len(rec.body) == bexp["bytes"] and sha256_bytes(rec.body) == bexp["sha256"],
                        "%d B sha256=%s" % (len(rec.body), sha256_bytes(rec.body)))
            except Exception as ex:
                chk(key + ".parse", False, repr(ex))

    # --- cross-side + round-trip + spec recomputation --------------------------------------
    for e in manifest["entries"]:
        eid = e["entry_id"]
        key = "entry_%s" % eid
        try:
            dfb = parsed_dfs["baseline"].get(eid)
            dfp = parsed_dfs["patched"].get(eid)
            if dfb is None or dfp is None:
                chk(key + ".cross_side", False, "missing parsed datafile")
                continue
            chk(key + ".record_count_equal", len(dfb.records) == len(dfp.records), "%d" % len(dfb.records))
            tset = {tr["record_index"] for tr in e["target_records"]}
            other_ok = True
            other_detail = []
            for j, (a, b) in enumerate(zip(dfb.records, dfp.records)):
                meta_eq = (a.id, a.cls, a.name, a.name_len_raw, a.prefix, a.extra) == (b.id, b.cls, b.name, b.name_len_raw, b.prefix, b.extra)
                if not meta_eq:
                    other_ok = False
                    other_detail.append("idx %d metadata differs" % j)
                elif j in tset:
                    if a.body == b.body:
                        other_ok = False
                        other_detail.append("idx %d target body unchanged" % j)
                elif a.body != b.body:
                    other_ok = False
                    other_detail.append("idx %d non-target body differs" % j)
            chk(key + ".only_target_records_differ", other_ok,
                "unchanged records=%d, targets=%d" % (len(dfb.records) - len(tset), len(tset)) if other_ok else "; ".join(other_detail[:5]))
            # stored datafile diff
            exp_dd = e["datafile"]["baseline_vs_patched_diff"]
            dd = byte_diffs(e and sides["baseline"]["stored"][eid], sides["patched"]["stored"][eid])
            chk(key + ".datafile_diff", dd["diff_count"] == exp_dd["diff_count"] and dd["diffs"] == exp_dd["diffs"]
                and dd["len_before"] == exp_dd["len_before"] and dd["len_after"] == exp_dd["len_after"],
                "%d datafile byte(s) differ" % dd["diff_count"])
            # spec recomputation + round-trip
            spec_patches = spec["patches"] if spec else []
            for tr in e["target_records"]:
                ri = tr["record_index"]
                k2 = key + ".rec%d" % ri
                bbody = dfb.records[ri].body
                pbody = dfp.records[ri].body
                rtb = decode_checked(refl, bbody, k2 + " baseline")
                chk(k2 + ".baseline_roundtrip", True, "%d B lossless round-trip" % len(bbody))
                rtp = decode_checked(refl, pbody, k2 + " patched")
                chk(k2 + ".patched_roundtrip", True, "%d B lossless round-trip" % len(pbody))
                chk(k2 + ".baseline_from_source", sha256_bytes(bbody) in src_by_sha,
                    "baseline body sha256 %s present in stored source records" % sha256_bytes(bbody))
                res = edit_record(refl, bbody, spec_patches, k2 + " recompute")
                chk(k2 + ".spec_recompute", res["enc"] == pbody, "apply(spec, baseline) == patched body")
                chk(k2 + ".byte_diff_exact", res["byte_diff"]["diffs"] == tr["byte_diffs"]
                    and res["byte_diff"]["diff_count"] == tr["byte_diff_count"],
                    "%d diff(s): %s" % (res["byte_diff"]["diff_count"], tr["byte_diffs"][:6]))
                chk(k2 + ".decoded_before_summary", values_equal(res["summary_before"], tr["decoded_before"]), "matches manifest")
                chk(k2 + ".decoded_after_summary", values_equal(res["summary_after"], tr["decoded_after"]), "matches manifest")
                chk(k2 + ".changed_values", values_equal(res["changes"], tr["patch_results"]),
                    "%d change(s)" % len(res["changes"]))
        except Exception as ex:
            chk(key + ".cross_side", False, repr(ex))

    # --- forge diff ------------------------------------------------------------------------
    try:
        b_path = _safe_rel(pkg_dir, manifest["outputs"]["baseline"]["forge_rel"])
        p_path = _safe_rel(pkg_dir, manifest["outputs"]["patched"]["forge_rel"])
        bb, pb = b_path.read_bytes(), p_path.read_bytes()
        dd = byte_diffs(bb, pb)
        fd = manifest["outputs"]["forge_diff"]
        chk("outputs.forge_diff",
            dd["diff_count"] == fd["diff_count"] and dd["diffs"] == fd["diffs"]
            and [x[0] for x in dd["diffs"]] == fd["offsets"] and dd["len_before"] == fd["size_baseline"]
            and dd["len_after"] == fd["size_patched"],
            "%d byte(s) differ (baseline %d B, patched %d B)" % (dd["diff_count"], len(bb), len(pb)))
        chk("outputs.forge_diff_within_bound", dd["diff_count"] <= fd["max_allowed"] and fd["within_bound"],
            "%d <= %d" % (dd["diff_count"], fd["max_allowed"]))
    except Exception as ex:
        chk("outputs.forge_diff", False, repr(ex))
        chk("outputs.forge_diff_within_bound", False, repr(ex))

    # --- decoded top-level summary shape ---------------------------------------------------
    try:
        chk("decoded.summary_present", len(manifest.get("decoded") or []) == sum(len(e["target_records"]) for e in manifest["entries"]),
            "%d decoded before/after entr(ies)" % len(manifest.get("decoded") or []))
    except Exception as ex:
        chk("decoded.summary_present", False, repr(ex))

    return checks


def check_package(pkg_dir, refl=None, game_dir=None, hashes_path=None, verbose=True):
    pkg_dir = Path(pkg_dir)
    manifest_path = pkg_dir / "manifest.json"
    checks = []

    def chk(name, cond, detail=""):
        checks.append({"name": name, "ok": bool(cond), "detail": str(detail)})
        if verbose:
            print(("PASS " if cond else "FAIL ") + name + (" -- " + str(detail) if detail else ""))
        return bool(cond)

    try:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    except Exception as ex:
        chk("manifest.readable", False, repr(ex))
        return {"ok": False, "checks": checks, "errors": ["manifest unreadable: %r" % ex]}
    chk("manifest.readable", True, str(manifest_path))
    chk("manifest.schema", manifest.get("schema") == MANIFEST_SCHEMA, str(manifest.get("schema")))
    # integrity
    try:
        integ = manifest.get("integrity") or {}
        got = canonical_manifest_sha(manifest)
        chk("manifest.integrity_sha256", integ.get("manifest_canonical_sha256") == got,
            "stored=%s recomputed=%s" % (integ.get("manifest_canonical_sha256"), got))
    except Exception as ex:
        chk("manifest.integrity_sha256", False, repr(ex))
    try:
        if refl is None:
            env = manifest.get("environment") or {}
            gd = game_dir or env.get("game_dir") or DEFAULT_GAME
            hp = hashes_path or env.get("hashes") or DEFAULT_HASHES
            refl = get_refl(gd, hp)
        content_checks = run_content_checks(pkg_dir, manifest, refl)
        for c in content_checks:
            chk(c["name"], c["ok"], c["detail"])
        stored_checks = manifest.get("checks") or []
        same = len(stored_checks) == len(content_checks) and all(
            a.get("name") == b["name"] and bool(a.get("ok")) == b["ok"] for a, b in zip(stored_checks, content_checks))
        chk("manifest.checks_consistent", same, "%d stored vs %d recomputed" % (len(stored_checks), len(content_checks)))
        chk("manifest.static_check_pass", manifest.get("static_check") == "PASS" and all(c["ok"] for c in content_checks),
            "static_check=%s" % manifest.get("static_check"))
    except Exception as ex:
        chk("content_checks", False, repr(ex))
    ok = all(c["ok"] for c in checks)
    if verbose:
        npass = sum(1 for c in checks if c["ok"])
        print("CHECK: %s (%d passed, %d failed)" % ("PASS" if ok else "FAIL", npass, len(checks) - npass))
    return {"ok": ok, "checks": checks, "errors": [c["name"] + ": " + c["detail"] for c in checks if not c["ok"]],
            "manifest": manifest}


# ---------------------------------------------------------------------------------------------
# sandbox plan helper (composes T-024 invocations; NEVER launches anything)
# ---------------------------------------------------------------------------------------------
T024_TEMPLATE_FILES = ["run_t024.ps1", "make_sandbox.ps1", "witness.py", "prelaunch_state.ps1",
                       "retail_hashes.ps1", "evaluate.py"]


def write_sandbox_plan(pkg_dir, sandbox_dir=None, template_dir=None, out_file=None, verbose=True):
    pkg_dir = Path(pkg_dir)
    manifest = json.loads((pkg_dir / "manifest.json").read_text(encoding="utf-8"))
    tdir = Path(template_dir) if template_dir else DEFAULT_TEMPLATE_DIR
    sb_root = sandbox_dir or r"D:\AC4DOM5-sandbox"
    tpl = []
    for name in T024_TEMPLATE_FILES:
        p = tdir / name
        tpl.append({"file": name, "path": str(p), "exists": p.exists(),
                    "sha256": sha256_file(p) if p.exists() else None})
    mod_name = manifest["target_meta"]["mod_name"]
    b_forge = str((pkg_dir / manifest["outputs"]["baseline"]["forge_rel"]).resolve())
    p_forge = str((pkg_dir / manifest["outputs"]["patched"]["forge_rel"]).resolve())
    mode = manifest["target"]["mode"]
    notes = [
        "PLAN ONLY: domino_patchpack.py never launches a game process; this plan was written without launching.",
        "LIVE-PENDING: running sandbox_commands.ps1 would launch AC4BFSP.exe in the sandbox; requires explicit human/PM approval, a fresh sandbox on D:, and a frozen pre-written numbered oracle before any launch.",
        "T-024 style protocol: 2 runs only (baseline then patched), fresh/restored save for each run, exactly one installed mod forge, witness invoked synchronously with $LASTEXITCODE, retail 15-file hashes before/after.",
    ]
    if mode == "carrier":
        notes.append("carrier mode reproduces the proven T-024 DomProbe1f carrier path (mod name DomProbe1f).")
    else:
        notes.append("override mode: the mod name is %r and the forge overrides %d retail entry file_id(s); "
                     "which copy actually loads in a given save world is UNVERIFIED (static build only)."
                     % (mod_name, len(manifest["entries"])))
    plan = {
        "schema": "domino-patchpack-sandbox-plan/1",
        "package": str(pkg_dir.resolve()),
        "mode": mode,
        "mod_name": mod_name,
        "mod_forge_baseline": b_forge,
        "mod_forge_patched": p_forge,
        "baseline_forge_sha256": manifest["outputs"]["baseline"]["sha256"],
        "patched_forge_sha256": manifest["outputs"]["patched"]["sha256"],
        "sandbox_root": sb_root,
        "sandbox_game_dir": str(Path(sb_root) / "game"),
        "template_dir": str(tdir),
        "templates": tpl,
        "launched": False,
        "notes": notes,
        "commands": [
            "powershell -NoProfile -ExecutionPolicy Bypass -File \"%s\\make_sandbox.ps1\" -Dest \"%s\\game\" -ModForge \"%s\" -ModName \"%s\""
            % (tdir, sb_root, b_forge, mod_name),
            "powershell -NoProfile -ExecutionPolicy Bypass -File \"%s\\retail_hashes.ps1\" -Out \"%s\\retail_baseline.tsv\"" % (tdir, sb_root),
            "powershell -NoProfile -ExecutionPolicy Bypass -File \"%s\\run_t024.ps1\" -Mode baseline -ModForge \"%s\" -Sandbox \"%s\\game\" -ModName \"%s\" -Witness \"%s\\witness.py\" -LogDir \"%s\\logs\" -ShotsDir \"%s\\shots\" -TmpDir \"%s\\tmp\""
            % (tdir, b_forge, sb_root, mod_name, tdir, sb_root, sb_root, sb_root),
            "# between runs: restore save3dmgames from D:\\AC4-MAP\\save-sea and replace Mods\\<mod>\\DataPC_<mod>.forge with the patched forge (see run_t024.ps1 -ModForge)",
            "powershell -NoProfile -ExecutionPolicy Bypass -File \"%s\\run_t024.ps1\" -Mode patched -ModForge \"%s\" -Sandbox \"%s\\game\" -ModName \"%s\" -Witness \"%s\\witness.py\" -LogDir \"%s\\logs\" -ShotsDir \"%s\\shots\" -TmpDir \"%s\\tmp\""
            % (tdir, p_forge, sb_root, mod_name, tdir, sb_root, sb_root, sb_root),
        ],
    }
    if out_file:
        out_path = Path(out_file)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(json.dumps(plan, indent=2) + "\n", encoding="utf-8")
    else:
        sdir = pkg_dir / "sandbox"
        sdir.mkdir(parents=True, exist_ok=True)
        (sdir / "sandbox_plan.json").write_text(json.dumps(plan, indent=2) + "\n", encoding="utf-8")
        lines = [
            "#requires -Version 5.1",
            "# GENERATED by domino_patchpack.py --sandbox: T-024-style invocation templates. NOT EXECUTED by the builder.",
            "# " + notes[0],
            "# " + notes[1],
            "",
        ]
        for c in plan["commands"]:
            if c.startswith("#"):
                lines.append(c)
            else:
                lines.append("# LIVE command template (disabled in this generated file until operator enables it):")
                lines.append("# " + c)
        (sdir / "sandbox_commands.ps1").write_text("\n".join(lines) + "\n", encoding="utf-8")
    if verbose:
        print("sandbox    : plan written (NOT launched) ->",
              (str(out_file) if out_file else str(pkg_dir / "sandbox")))
    return plan


# ---------------------------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------------------------
def main(argv=None):
    ap = argparse.ArgumentParser(description="AC4 Domino patch-pack builder (static/offline; never launches the game)")
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build", help="build baseline/patched forge package + manifest + static checks")
    b.add_argument("--spec", required=True, help="patch spec JSON")
    b.add_argument("--out", required=True, help="output package directory")
    b.add_argument("--inventory", default=None, help="T-020 domino_inventory.tsv (override mode)")
    b.add_argument("--game", default=None, help="game install dir (read-only)")
    b.add_argument("--hashes", default=None, help="Hashes.hl path (read-only)")
    b.add_argument("--sandbox", action="store_true", help="also write sandbox plan/template (never launches)")
    b.add_argument("--sandbox-dir", default=None, help="sandbox root for the plan (default D:\\AC4DOM5-sandbox)")
    b.add_argument("--template-dir", default=None, help="T-024 template script dir (default tools/t024)")
    c = sub.add_parser("check", aliases=["verify"], help="static verify an existing package + manifest")
    c.add_argument("--package", required=True, help="package dir containing manifest.json")
    c.add_argument("--game", default=None)
    c.add_argument("--hashes", default=None)
    s = sub.add_parser("sandbox", help="write sandbox plan/command templates from a package (never launches)")
    s.add_argument("--package", required=True)
    s.add_argument("--sandbox-dir", default=None)
    s.add_argument("--template-dir", default=None)
    s.add_argument("--out", default=None)
    a = ap.parse_args(argv)

    try:
        if a.cmd == "build":
            build_package(a.spec, a.out, inventory_path=a.inventory, game_dir=a.game, hashes_path=a.hashes,
                          write_sandbox=a.sandbox, sandbox_dir=a.sandbox_dir, template_dir=a.template_dir)
            return 0
        if a.cmd in ("check", "verify"):
            res = check_package(a.package, game_dir=a.game, hashes_path=a.hashes, verbose=True)
            return 0 if res["ok"] else 1
        if a.cmd == "sandbox":
            write_sandbox_plan(a.package, sandbox_dir=a.sandbox_dir, template_dir=a.template_dir, out_file=a.out)
            return 0
    except PatchPackError as ex:
        print("ERROR:", ex)
        return 2
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
