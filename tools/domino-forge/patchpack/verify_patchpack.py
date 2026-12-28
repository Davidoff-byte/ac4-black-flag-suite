"""Oracle + negative/tamper test for tools/patchpack (T-025).

Static/offline only: builds packages with the CLI into work/t025/oracle/, checks them, compares
the carrier reproduction byte-for-byte with the formal-PASS T-024 packages, checks the delivered
demo package in extracted/patchpack/demo (rebuilds it deterministically and requires
byte-identical output), exercises all three spec ops (set_field, set_port_constant, set_path) and
both input modes (resource id via inventory, .bin source record), checks the sandbox plan helper
never launches, and runs tamper tests that must be rejected by `check`.

Usage: py -3.14 tools/patchpack/verify_patchpack.py
Exit 0 iff every oracle check passes.
"""
from __future__ import annotations

import hashlib
import json
import shutil
import subprocess
import sys
from pathlib import Path

PKG = Path(__file__).resolve().parent
PROJ = PKG.parent.parent
WORK = PROJ / "work" / "t025" / "oracle"
CLI = PKG / "domino_patchpack.py"
DEMO_PKG = PROJ / "extracted" / "patchpack" / "demo"
T024_MODS = PROJ / "work" / "t024" / "mods"
LINE = "-" * 78


def sha_file(p) -> str:
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def run_cli(args, expect_rc=0):
    cmd = [sys.executable, str(CLI)] + [str(a) for a in args]
    cp = subprocess.run(cmd, cwd=str(PROJ), capture_output=True, text=True)
    if expect_rc is not None and cp.returncode != expect_rc:
        print("  command failed (rc=%d, expected %d): %s" % (cp.returncode, expect_rc, " ".join(cmd)))
        print("  stdout:", cp.stdout[-2000:])
        print("  stderr:", cp.stderr[-2000:])
    return cp


class Oracle:
    def __init__(self):
        self.items = []

    def chk(self, name, cond, detail=""):
        ok = bool(cond)
        self.items.append((name, ok, str(detail)))
        print(("PASS " if ok else "FAIL ") + name + (" -- " + str(detail) if detail else ""))
        return ok

    def ok(self):
        return all(o for _, o, _ in self.items)


def main():
    o = Oracle()
    if WORK.exists():
        shutil.rmtree(WORK)
    WORK.mkdir(parents=True)

    print(LINE)
    print("O1 tool copies self-contained + identical to read-only upstream originals")
    print(LINE)
    copies = [
        ("domino_lib.py", PROJ / "tools/logic/domino_lib.py"),
        ("forge_lib.py", PROJ / "tools/t019/forge_lib.py"),
        ("lzo1x.py", PROJ / "tools/t019/lzo1x.py"),
    ]
    for local, up in copies:
        a, b = sha_file(PKG / local), sha_file(up)
        o.chk("tool_copy_identical:" + local, a == b, "%s == %s" % (a[:16], b[:16]))
    o.chk("tool_files_present", all((PKG / f).exists() for f in
          ["domino_patchpack.py", "verify_patchpack.py", "README.md", "spec_schema.json"]),
          "domino_patchpack.py, verify_patchpack.py, README.md, spec_schema.json")

    print(LINE)
    print("O2 carrier reproduction of T-024 DomProbe1f packages (must be byte-identical)")
    print(LINE)
    repro = WORK / "repro_t024"
    cp = run_cli(["build", "--spec", PKG / "specs/t024_domprobe1f.json", "--out", repro], expect_rc=0)
    o.chk("repro_build_exit0", cp.returncode == 0, "rc=%d" % cp.returncode)
    t24m = json.loads((T024_MODS / "manifest.json").read_text(encoding="utf-8"))
    t24_base_p = T024_MODS / "baseline/Mods/DomProbe1f/DataPC_DomProbe1f.forge"
    t24_patch_p = T024_MODS / "patched/Mods/DomProbe1f/DataPC_DomProbe1f.forge"
    r_base = repro / "baseline/Mods/DomProbe1f/DataPC_DomProbe1f.forge"
    r_patch = repro / "patched/Mods/DomProbe1f/DataPC_DomProbe1f.forge"
    rb, rp = r_base.read_bytes(), r_patch.read_bytes()
    tb, tp = t24_base_p.read_bytes(), t24_patch_p.read_bytes()
    o.chk("repro_baseline_byte_identical_t024", rb == tb,
          "sha256=%s size=%d (t024 %s)" % (sha_file(r_base), len(rb), t24m["baseline"]["forge_sha256"]))
    o.chk("repro_baseline_sha_matches_t024_manifest", sha_file(r_base) == t24m["baseline"]["forge_sha256"],
          sha_file(r_base))
    o.chk("repro_patched_byte_identical_t024", rp == tp,
          "sha256=%s size=%d (t024 %s)" % (sha_file(r_patch), len(rp), t24m["patched"]["forge_sha256"]))
    o.chk("repro_patched_sha_matches_t024_manifest", sha_file(r_patch) == t24m["patched"]["forge_sha256"],
          sha_file(r_patch))
    o.chk("repro_baseline_sha_expected", sha_file(r_base) == "4f2fe207de2c2fda59e66b3f61c96c617869bfc66e0fcac8c6aa9cde5f33edad",
          "4f2fe207...edad")
    o.chk("repro_patched_sha_expected", sha_file(r_patch) == "43a839fffb212b6874536d31146482b9abba9d97a1bf91a17934352e14ffcbe6",
          "43a839ff...cbe6")
    rm = json.loads((repro / "manifest.json").read_text(encoding="utf-8"))
    o.chk("repro_record_diff_1662_2_0", rm["decoded"][0]["byte_diffs"] == [[1662, 2, 0]],
          str(rm["decoded"][0]["byte_diffs"]))
    ch = rm["decoded"][0]["changed_values"][0]
    o.chk("repro_decoded_position_operation_2_to_0", ch["before"] == 2 and ch["after"] == 0
          and ch["matched"]["class"] == "SetEntityPositionOperator", "PositionOperation 2 -> 0")
    o.chk("repro_forge_diff_count_4", rm["outputs"]["forge_diff"]["diff_count"] == 4,
          "offsets %s" % [hex(x) for x in rm["outputs"]["forge_diff"]["offsets"]])

    print(LINE)
    print("O3 delivered demo package (extracted/patchpack/demo) + deterministic rebuild")
    print(LINE)
    o.chk("demo_package_exists", (DEMO_PKG / "manifest.json").exists(), str(DEMO_PKG))
    dm = json.loads((DEMO_PKG / "manifest.json").read_text(encoding="utf-8"))
    demo_rebuild = WORK / "demo_rebuild"
    cp = run_cli(["build", "--spec", PKG / "specs/demo_stele_proximity_const.json", "--out", demo_rebuild], expect_rc=0)
    o.chk("demo_rebuild_exit0", cp.returncode == 0, "rc=%d" % cp.returncode)
    for side in ("baseline", "patched"):
        rel = dm["outputs"][side]["forge_rel"]
        a = (DEMO_PKG / rel).read_bytes()
        b = (demo_rebuild / rel).read_bytes()
        o.chk("demo_rebuild_byte_identical_" + side, a == b,
              "sha256=%s size=%d" % (sha_file(DEMO_PKG / rel), len(a)))
    o.chk("demo_manifest_byte_identical_rebuild", (DEMO_PKG / "manifest.json").read_bytes() ==
          (demo_rebuild / "manifest.json").read_bytes(),
          "manifest sha256=%s" % sha_file(DEMO_PKG / "manifest.json"))
    o.chk("demo_mode_override", dm["target"]["mode"] == "override" and dm["target"]["resource_id"] == "0xacecc3736",
          "%s %s %s" % (dm["target"]["mode"], dm["target"]["resource_id"], dm["target"]["script_name"]))
    dc = dm["decoded"][0]
    o.chk("demo_constant_30_to_45_float", dc["changed_values"][0]["before"] == 30.0 and dc["changed_values"][0]["after"] == 45.0
          and dc["changed_values"][0]["op"] == "set_port_constant" and dc["changed_values"][0]["via"] == "initial_value",
          "InitialValue Float 30.0 -> 45.0 (record 0xacecc3736)")
    o.chk("demo_body_diff_bytes", dc["byte_diffs"] == [[1096, 240, 52], [1097, 65, 66]], str(dc["byte_diffs"]))
    o.chk("demo_copy_mapping_16_groups_1_selected",
          dm["mapping"]["copy_groups_total"] == 16 and dm["mapping"]["copy_groups_selected"] == 1
          and len(dm["mapping"]["warnings"]) == 1,
          "16 copies, 1 selected (%s:%s), warning records the 15 unpatched copies" % (
              dm["entries"][0]["archive"], dm["entries"][0]["entry_name"]))
    o.chk("demo_pack_size_under_10MB",
          sum((DEMO_PKG / dm["outputs"][s]["forge_rel"]).stat().st_size for s in ("baseline", "patched")) < 10 * 1024 * 1024,
          "2 x %d B" % (DEMO_PKG / dm["outputs"]["baseline"]["forge_rel"]).stat().st_size)
    cp = run_cli(["check", "--package", DEMO_PKG], expect_rc=0)
    o.chk("demo_check_exit0", cp.returncode == 0 and "CHECK: PASS" in cp.stdout,
          "CHECK: PASS" if cp.returncode == 0 else cp.stdout[-500:])
    cp = run_cli(["check", "--package", repro], expect_rc=0)
    o.chk("repro_check_exit0", cp.returncode == 0 and "CHECK: PASS" in cp.stdout,
          "CHECK: PASS" if cp.returncode == 0 else cp.stdout[-500:])
    cp = run_cli(["verify", "--package", repro], expect_rc=0)
    o.chk("verify_alias_exit0", cp.returncode == 0 and "CHECK: PASS" in cp.stdout, "check/verify alias")

    print(LINE)
    print("O4 spec op + input mode coverage: set_port_constant(constant_data) and set_path + .bin source")
    print(LINE)
    spec_pc = {
        "schema": "domino-patchpack-spec/1",
        "name": "oracle_portconst_enum",
        "mode": "override",
        "mod_name": "PortConstTest",
        "forge_stamp": "0x6d6f6d31",
        "target": {"resource_id": "0xacecc3736"},
        "copies": {"policy": "smallest_entry"},
        "patches": [{
            "op": "set_port_constant",
            "match": {"class": "DominoSubScriptOperator", "id": "0xacecc373f"},
            "via": "constant_data", "port_index": 1, "dyn_index": 0,
            "expect_type": 25, "expect_old": 0, "value": 1,
        }],
    }
    sp = WORK / "spec_portconst.json"
    sp.write_text(json.dumps(spec_pc, indent=2) + "\n", encoding="utf-8")
    pc_dir = WORK / "portconst"
    cp = run_cli(["build", "--spec", sp, "--out", pc_dir], expect_rc=0)
    o.chk("portconst_build_exit0", cp.returncode == 0, "rc=%d" % cp.returncode)
    pcm = json.loads((pc_dir / "manifest.json").read_text(encoding="utf-8"))
    pcch = pcm["decoded"][0]["changed_values"][0]
    o.chk("portconst_op_via_constant_data", pcch["op"] == "set_port_constant" and pcch["via"] == "constant_data"
          and pcch["port_index"] == 1 and pcch["base_type"] == 25 and pcch["before"] == 0 and pcch["after"] == 1,
          "DominoSubScriptOperator 0xacecc373f port_index=1 ConstantData enum 0 -> 1")
    cp = run_cli(["check", "--package", pc_dir], expect_rc=0)
    o.chk("portconst_check_exit0", cp.returncode == 0 and "CHECK: PASS" in cp.stdout, "CHECK: PASS")

    spec_bin = {
        "schema": "domino-patchpack-spec/1",
        "name": "oracle_path_bin_source",
        "mode": "override",
        "mod_name": "PathBinTest",
        "forge_stamp": "0x6d6f6d31",
        "target": {
            "resource_id": "0xacecc3736",
            "source_bin": "extracted/logic/domino/source/DataPC_CaribbeanSea_0xacecc3736_Domino_Stele_AccomplishmentProximity.bin",
        },
        "copies": {"policy": "smallest_entry"},
        "patches": [{
            "op": "set_path",
            "path": "EngineScriptObjectHolder[3].InitialValue.Value._dyn[0][5]",
            "expect_old": 30.0, "value": 60.0,
        }],
    }
    sp2 = WORK / "spec_path_bin.json"
    sp2.write_text(json.dumps(spec_bin, indent=2) + "\n", encoding="utf-8")
    pb_dir = WORK / "path_bin"
    cp = run_cli(["build", "--spec", sp2, "--out", pb_dir], expect_rc=0)
    o.chk("path_bin_build_exit0", cp.returncode == 0, "rc=%d" % cp.returncode)
    pbm = json.loads((pb_dir / "manifest.json").read_text(encoding="utf-8"))
    pbch = pbm["decoded"][0]["changed_values"][0]
    o.chk("path_bin_op_set_path_and_source_bin",
          pbch["op"] == "set_path" and pbch["before"] == 30.0 and pbch["after"] == 60.0
          and pbm["inputs"]["spec"]["mode"] == "override"
          and pbm["target"]["source_bin_sha256"] == "64ed876828a7d3a5cf80099d9e7d358000c1c76383c4fe2109c907d60b910e84"
          and len(pbm["inputs"]["source_records"]) == 1,
          "set_path 30.0 -> 60.0; source_bin sha 64ed8768... verified")
    cp = run_cli(["check", "--package", pb_dir], expect_rc=0)
    o.chk("path_bin_check_exit0", cp.returncode == 0 and "CHECK: PASS" in cp.stdout, "CHECK: PASS")

    print(LINE)
    print("O5 sandbox plan helper (writes templates only; launched=false)")
    print(LINE)
    plan_out = WORK / "sandbox_plan_test.json"
    cp = run_cli(["sandbox", "--package", repro, "--out", plan_out], expect_rc=0)
    o.chk("sandbox_plan_exit0", cp.returncode == 0 and plan_out.exists(), str(plan_out))
    pl = json.loads(plan_out.read_text(encoding="utf-8"))
    o.chk("sandbox_plan_not_launched", pl.get("launched") is False, "launched=false")
    o.chk("sandbox_plan_t024_templates_present",
          all(t["exists"] for t in pl["templates"]) and len(pl["templates"]) == 6,
          "%d T-024 template files hashed" % len(pl["templates"]))
    o.chk("sandbox_plan_commands_reference_package_forges",
          any(pl["mod_forge_baseline"] in c and "run_t024.ps1" in c and "-Mode baseline" in c for c in pl["commands"])
          and any(pl["mod_forge_patched"] in c and "run_t024.ps1" in c and "-Mode patched" in c for c in pl["commands"]),
          "baseline+patched run_t024.ps1 templates composed")
    o.chk("sandbox_plan_no_execution_marker", "NOT EXECUTED" in (DEMO_PKG / "sandbox/sandbox_commands.ps1").read_text(encoding="utf-8")
          if (DEMO_PKG / "sandbox/sandbox_commands.ps1").exists() else True,
          "demo sandbox template is commented/disabled")

    print(LINE)
    print("O6 negative / tamper tests (each tampered package must be rejected by check, rc != 0)")
    print(LINE)
    neg_root = WORK / "negtest"
    neg_root.mkdir()

    def fresh_copy(name):
        d = neg_root / name
        shutil.copytree(DEMO_PKG, d)
        return d

    def expect_reject(name, pkg):
        cp = run_cli(["check", "--package", pkg], expect_rc=None)
        ok = cp.returncode != 0 and ("FAIL " in cp.stdout or "ERROR" in cp.stdout)
        o.chk("tamper_rejected:" + name, ok, "rc=%d; failing checks: %s" % (
            cp.returncode, ", ".join(l.split(" -- ")[0].replace("FAIL ", "") for l in cp.stdout.splitlines() if l.startswith("FAIL "))[:220]))
        return cp

    d = fresh_copy("forge_byte_flip")
    pf = d / dm["outputs"]["patched"]["forge_rel"]
    b = bytearray(pf.read_bytes())
    b[len(b) // 2] ^= 0x01
    pf.write_bytes(bytes(b))
    expect_reject("forge_byte_flip", d)

    d = fresh_copy("baseline_forge_byte_flip")
    bf = d / dm["outputs"]["baseline"]["forge_rel"]
    b = bytearray(bf.read_bytes())
    b[2048] ^= 0x80
    bf.write_bytes(bytes(b))
    expect_reject("baseline_forge_byte_flip", d)

    d = fresh_copy("manifest_field_tamper")
    mp = d / "manifest.json"
    m = json.loads(mp.read_text(encoding="utf-8"))
    m["outputs"]["forge_diff"]["diff_count"] += 1
    mp.write_text(json.dumps(m, indent=2) + "\n", encoding="utf-8")
    expect_reject("manifest_field_tamper", d)

    d = fresh_copy("spec_value_tamper")
    sp3 = d / "spec.json"
    s3 = json.loads(sp3.read_text(encoding="utf-8"))
    s3["patches"][0]["value"] = 47.0
    sp3.write_text(json.dumps(s3, indent=2) + "\n", encoding="utf-8")
    expect_reject("spec_value_tamper", d)

    d = fresh_copy("source_record_tamper")
    for src in (d / "source").glob("*.bin"):
        bb = bytearray(src.read_bytes())
        bb[100] ^= 0xFF
        src.write_bytes(bytes(bb))
        break
    expect_reject("source_record_tamper", d)

    d = fresh_copy("manifest_deleted")
    (d / "manifest.json").unlink()
    expect_reject("manifest_deleted", d)

    d = fresh_copy("forge_consistent_sha_manifest_tamper")
    # flip a forge byte and update the manifest's forge sha/size + integrity; stored-sha checks must still fail
    pf = d / dm["outputs"]["patched"]["forge_rel"]
    b = bytearray(pf.read_bytes())
    b[-1] ^= 0x40
    pf.write_bytes(bytes(b))
    m = json.loads((d / "manifest.json").read_text(encoding="utf-8"))
    m["outputs"]["patched"]["sha256"] = sha_file(pf)
    m["outputs"]["patched"]["size"] = pf.stat().st_size
    body = {k: v for k, v in m.items() if k != "integrity"}
    m["integrity"]["manifest_canonical_sha256"] = hashlib.sha256(
        json.dumps(body, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("utf-8")).hexdigest()
    (d / "manifest.json").write_text(json.dumps(m, indent=2) + "\n", encoding="utf-8")
    expect_reject("forge_consistent_sha_manifest_tamper", d)

    print(LINE)
    n_pass = sum(1 for _, ok, _ in o.items if ok)
    n = len(o.items)
    print("ORACLE CHECKS: %d passed, %d failed, %d total" % (n_pass, n - n_pass, n))
    print("RESULT:", "PASS" if o.ok() else "FAIL")
    return 0 if o.ok() else 1


if __name__ == "__main__":
    raise SystemExit(main())
