import hashlib, os, re, struct, sys

ROOT = r"D:\Default Project\projects\ac4-living-caribbean"
SRC = os.path.join(ROOT, "src", "AC4LivingCaribbean")
ASI = os.path.join(ROOT, "build", "AC4LivingCaribbean.asi")
WORK = os.path.join(ROOT, "work", "phase2", "core")

def read_all_src():
    out = {}
    for fn in sorted(os.listdir(SRC)):
        if fn.lower().endswith((".cpp", ".h", ".vcxproj", ".cmd", ".ps1")):
            out[fn] = open(os.path.join(SRC, fn), "r", encoding="utf-8", errors="replace").read()
    return out

src = read_all_src()
blob = "\n".join(src.values())

ini_keys = ["ExpectedExeSha256", "ExpectedExeSha256Override", "GateTestMismatch", "LogDir",
            "Card", "P1_1_Enable", "P1_2_GateMismatch", "P1_3_Candidate", "P1_4_Enable",
            "AllFeatureSubsystems", "ActionKeyVK",
            # CORE-V2 keys
            "StatePath", "P2_Enable", "P2_AutoSpawn", "P2_SpawnKeyVK", "P2_DespawnKeyVK",
            "P2_OffsetX", "P2_OffsetY", "P2_OffsetZ", "Observe_Enable", "Observe_EventSend",
            "Snapshot_Enable", "P4_Enable", "P4_ReadKeyVK", "P6_Enable", "P6_AutoSave",
            "P6_SaveKeyVK", "P6_Note",
            # CORE-V2B P5 keys + aliases
            "P5_Adapter", "P5_Enable", "Overlay_Enable", "P5_1_AutoTriggerAtInWorldMs",
            "P5_TriggerKey", "P5_NoticeText", "P5_NoticeDurationMs", "P5_NoticeFadeMs",
            "P5_2_Cycles", "P5_2_NoticeDurationMs", "P5_2_NoticeFadeMs",
            # CORE-V2B frozen-card key aliases
            "P2_1_Route", "P2_1_RequestedOffset", "P2_1_HoldSeconds", "P2_2_FightSettingsProbe",
            "P2_3_Cycles", "LegacyPadIdHook", "P3_SpawnRoute", "P3_1_Enable", "P3_1_ObserveSeconds",
            "P3_2_ScriptedAggro", "P3_3_PatrolObserve", "P3_ObserveMethod",
            "P4_1_ReadNotoriety", "P4_2_WriteNotoriety", "P4_2_Delta", "P4_3_FactionRead",
            "P4_4_TimeRoundTrip", "P4_4_DeltaHours", "P6_SidecarPath", "P6_TriggerKey",
            "P6_1_StateWrite", "P6_2_FallbackCase", "P6_3_SaveSlotHint", "P6_4_HashOnly"]
events = ["module_loaded", "exe_gate", "gate_refused", "in_world_enter", "heartbeat",
          "hook_verify", "hook_installed", "hook_event", "health_crosscheck", "census",
          "scenario_action", "clean_exit", "error",
          # CORE-V2 events
          "world_transition", "active_world_enter", "pad_hook_verify", "pad_hook_installed",
          "pad_forced", "pad_forced_failed", "spawn_begin", "spawn_result", "clone_info",
          "spawn_error", "despawn_result", "observer_hooks_installed", "health_bind",
          "health_bind_unmatched", "entity_snapshot", "world_state", "p4_read_error",
          "state_load", "state_save", "state_corrupt_fallback", "state_error",
          # CORE-V2B P5 overlay + notices
          "overlay_capture", "overlay_init", "imgui_ready", "overlay_present_first_seen",
          "overlay_exception", "notice_show", "overlay_notice_push", "notice_fade_start",
          "notice_hide", "cycle_result", "input_probe", "notice_path", "cycle_input", "leak_check",
          # CORE-V2B frozen-card aliases
          "config_gap", "route_verify", "spawn", "actor_check", "p3_sample", "notoriety_sample",
          "sidecar_write", "sidecar_load", "sidecar_restore", "sidecar_path_check"]
fields = ["ts_utc", "pid", "module", "asi_sha256", "exe_sha256", "card", "check", "event",
          "outcome", "image_base", "sha_expected", "sha_actual", "verdict", "hooks_installed",
          "world_ptr", "player_ptr", "tick", "va", "bytes", "match", "stolen_len", "method",
          "source", "args", "player_hp", "npc_hp", "sample_index", "census_hc_count",
          "census_entity_list_count", "census_9c_classified_count", "counts_by_kind",
          "read_errors", "census_method", "writes", "action",
          # CORE-V2 fields
          "world_seq", "active_world", "start_world_ptr", "from_world_ptr", "to_world_ptr",
          "id_nonzero", "route", "entity_ptr", "dup_sel_ptr", "builder_ptr", "selector_ptr",
          "added", "vtable", "kind", "role", "pad_forced_slot", "slot", "health_ptr",
          "is_player", "soldiers", "civilians", "other", "soldier_entries",
          "notoriety_dword_4DECBE0", "tod_read", "schema", "run_count", "counter",
          "state_corrupt_fallback", "existed", "ok",
          # CORE-V2B P5 + alias fields
          "iat_slot", "patched", "real_ptr", "adapter", "factory_hooked", "swapchain_hooked",
          "present_seen", "imgui_ready", "notice_id", "text", "duration_ms", "fade_ms",
          "seconds", "elapsed_ms", "moved_m", "input_ok", "cycle", "show_ts", "hide_ts",
          "leak_check", "handle_count", "private_bytes", "imgui_context_count",
          "plugin_alloc_outstanding", "fallback", "warning", "state", "quarantine_path",
          "schema_version", "canonical_sha256", "temp_path", "after_state_valid",
          "sidecar_path", "inside_saves", "inside_game_dir", "sidecar_is_forge",
          "exact_roundtrip", "fields_compared", "value_raw", "singleton_ptr", "actor_state",
          "actor_component_nonzero", "human_or_ai_ptr", "begin_args_source", "t_s"]
candidates = ["event_send", "damage_reaction", "health_setter", "player_health_setter", "pad_hook"]
addrs = ["0x0054D4D0", "0x0070E810", "0x00A014A0", "0x0173E190", "0x019FB4C0", "0x0115ACC0",
         "0x009F0B50", "0x00A1F160", "0x04DD9824", "0x00A1C9A0", "0x009F0AB0", "0x0072B8E0",
         # CORE-V2 addresses
         "0x00A200D0", "0x00744CF0", "0x04DEEF90", "0x04DEEF94", "0x00A2D5A0", "0x007A3BD0",
         "0x00A2F320", "0x005FAC00", "0x0070E860", "0x0070E880", "0x00A0BE50", "0x00A2A6C0",
         "0x00A278F0", "0x04DD5FA0", "0x04DECBE0", "0x0071C160", "0x00409AC0", "0x0269BBF8",
         "0x02712F60",
         # CORE-V2B P5 overlay IAT slot
         "0x01E3A618"]

fail = 0
def chk(cond, msg):
    global fail
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond: fail += 1

for k in ini_keys: chk(k in blob, "ini key present: " + k)
for e in events: chk(('"' + e + '"') in blob, "journal event emitted: " + e)
for f in fields:
    chk((('"' + f + '"') in blob) or (('\\"' + f + '\\"') in blob), "journal field present: " + f)
for c in candidates: chk(('"' + c + '"') in blob, "candidate name present: " + c)
hex_vals = set(int(m, 16) for m in re.findall(r"0[xX][0-9A-Fa-f]+", blob))
for a in addrs:
    chk(int(a, 16) in hex_vals, "address cited in source: " + a)

# Forbidden writer calls must not exist as direct calls (VaFromAbs targets).
for bad in ["0x00A1C9A0", "0x009F0AB0", "0x0072B8E0", "0x0040D0C0", "0x0040D0C0"]:
    pat = re.compile(r"VaFromAbs\s*\(\s*" + bad, re.I)
    chk(not pat.search(blob), "no direct call to forbidden/write address " + bad)

# P1-4 fix checks: resolve via 0x00A200D0, registry 0x04DD9824, no thunk-as-this call.
chk("CallResolveObjectId" in blob and "0x00A200D0" in blob, "P1-4 uses CallResolveObjectId(0x00A200D0)")
chk("registry = (void*)VaFromAbs(0x04DD9824)" in blob, "P1-4 registry ECX = 0x04DD9824")
chk("active_world" in blob and "start_world_ptr" in blob, "active-world tracking present")
chk("obsNpcVr" in blob or "HT_NPC_HEALTH" in blob, "Observer health hooks present")
chk("HT_PAD" in blob, "pad hook target present")
chk("soldier_entries" in blob, "entity_snapshot soldier_entries present")
chk("state_corrupt_fallback" in blob and "MOVEFILE_REPLACE_EXISTING" in blob, "P6 atomic write + corrupt fallback")

# CORE-V2B overlay integration checks (vcxproj + probe.cpp)
vcx = src.get("AC4LivingCaribbean.vcxproj", "")
for inc in ["..\\overlay\\overlay.cpp", "..\\overlay\\imgui\\imgui.cpp", "..\\overlay\\imgui\\imgui_draw.cpp",
            "..\\overlay\\imgui\\imgui_tables.cpp", "..\\overlay\\imgui\\imgui_widgets.cpp",
            "..\\overlay\\imgui\\backends\\imgui_impl_dx11.cpp", "..\\overlay\\imgui",
            "d3d11.lib", "dxgi.lib", "d3dcompiler.lib"]:
    chk(inc in vcx, "vcxproj includes overlay TU/lib/include: " + inc)
chk("overlay_api.h" in blob, "core includes overlay_api.h")
chk("Overlay_Init(self, &ocfg)" in blob, "probe.cpp calls Overlay_Init(self, &ocfg) after gate MATCH")
chk("Overlay_Shutdown()" in blob, "probe.cpp calls Overlay_Shutdown() on graceful stop")
chk("P5_Tick(" in blob and "Overlay_PollStatus()" in blob, "P5 state machine + overlay status poll present")
for prog in ["overlay_capture", "overlay_init", "imgui_ready", "notice_fade_start", "notice_hide",
             "cycle_result", "input_probe", "notice_path", "cycle_input", "leak_check", "route_verify",
             "actor_check", "p3_sample", "notoriety_sample", "sidecar_write", "sidecar_load",
             "sidecar_restore", "sidecar_path_check", "config_gap"]:
    chk(('"' + prog + '"') in blob, "alias/P5 event literal present: " + prog)
chk("ExactRoundtrip" not in blob and "exact_roundtrip" in blob, "P6 alias exact_roundtrip field present")
chk("P5_Adapter" in blob and "P5_2_Cycles" in blob and "P5_NoticeText" in blob, "P5 card keys in source")

# CORE-V2C live-defect fixes: (1) route_verify must compare route-VA prologue bytes snapshotted
# BEFORE any hook is installed (pad hook patches 0x00744CF0 in place); (2) CORE-V2 hotkey edges
# must be gated on hotkeysArmed (armed at first successful in-world poll).
probe_src = src.get("probe.cpp", "")
chk("CaptureRouteVasBeforeHooks" in probe_src and "g_routePreCaptured" in probe_src and
    "if (g_routePreCaptured && g_routePre[i].captured)" in probe_src,
    "CORE-V2C: route VAs snapshotted pre-install and compared by VerifyRouteVas")
cap_idx = probe_src.find("CaptureRouteVasBeforeHooks();")
pad_install_idx = probe_src.find("Hooks_VerifyAndInstallTarget(HT_PAD)")
route_emit_idx = probe_src.find("VerifyRouteVas();")
chk(cap_idx > 0 and pad_install_idx > 0 and cap_idx < pad_install_idx,
    "CORE-V2C: CaptureRouteVasBeforeHooks() call precedes HT_PAD hook install")
chk(route_emit_idx > pad_install_idx,
    "CORE-V2C: VerifyRouteVas() emission stays after logs open (event order preserved)")
chk("hotkeysArmed = true;" in probe_src and
    "bool hotkeysArmed = false;" in probe_src and
    "if (hotkeysArmed && down && !p2SpawnKeyWasDown)" in probe_src and
    "if (hotkeysArmed && down && !p2DespawnKeyWasDown)" in probe_src and
    "if (hotkeysArmed && down && !p4KeyWasDown)" in probe_src and
    "if (hotkeysArmed && down && !p6KeyWasDown)" in probe_src and
    "if (hotkeysArmed && down && !keyWasDown)" in probe_src,
    "CORE-V2C: hotkey edges gated on hotkeysArmed (spawn/despawn/p4/p6/action)")
chk(probe_src.find("hotkeysArmed = true;") > probe_src.find("const bool inw = pr.ok"),
    "CORE-V2C: hotkeys armed inside first successful in-world poll")

# ASI PE check
d = open(ASI, "rb").read()
pe = struct.unpack_from("<I", d, 0x3C)[0]
machine = struct.unpack_from("<H", d, pe + 4)[0]
chars = struct.unpack_from("<H", d, pe + 22)[0]
magic = struct.unpack_from("<H", d, pe + 24)[0]
sha = hashlib.sha256(d).hexdigest()
chk(machine == 0x14C, "ASI machine == 0x14C (x86)")
chk(magic == 0x10B, "ASI PE32 optional header")
chk((chars & 0x2000) != 0, "ASI is DLL")
chk((chars & 0x0100) != 0, "ASI is 32-bit")
print("ASI size=%d sha256=%s" % (len(d), sha))

# exe prologue cross-check (expected table in hooks.cpp vs exe bytes)
exe = r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe"
ed = open(exe, "rb").read()
chk(hashlib.sha256(ed).hexdigest() == "bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150", "exe sha256 matches gate constant")
expected = {
    "event_send": (0x00A014A0, bytes.fromhex("558BEC83EC10")),
    "damage_reaction": (0x0173E190, bytes.fromhex("558BEC83EC24")),
    "health_setter": (0x019FB4C0, bytes.fromhex("558BEC568BF1")),
    "player_health_setter": (0x0115ACC0, bytes.fromhex("558BEC568BF1")),
    "pad_hook": (0x00744CF0, bytes.fromhex("558BEC83EC08")),
}
for name, (va, eb) in expected.items():
    off = va - 0x400000 - 0xC00
    got = ed[off:off + len(eb)]
    chk(got == eb, "exe prologue %s VA 0x%08X file 0x%X == %s" % (name, va, off, eb.hex().upper()))
# Pad hook RVA / file offset sanity (RVA 0x344CF0; file = RVA - 0xC00 = 0x3440F0)
chk((0x00744CF0 - 0x400000) == 0x344CF0, "pad hook RVA == 0x344CF0")
chk((0x344CF0 - 0xC00) == 0x3440F0, "pad hook file offset == 0x3440F0")

# Hooks expected table literal presence (little hex escape check for all 5 prologues)
for name, (va, eb) in expected.items():
    seq = ", ".join("0x%02X" % b for b in eb)
    chk(seq in blob, "hooks.cpp expected-byte literal present for %s (%s)" % (name, seq))

print("VERIFY RESULT: fail=%d" % fail)
sys.exit(1 if fail else 0)
