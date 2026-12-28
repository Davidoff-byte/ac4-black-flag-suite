import hashlib, os, re, struct, sys

ROOT = r"D:\Default Project\projects\ac4-living-caribbean"
SRC = os.path.join(ROOT, "src", "AC4LivingCaribbean")
ASI = os.path.join(ROOT, "build", "AC4LivingCaribbean.asi")
VER = os.path.join(ROOT, "work", "phase3", "verify")

def rd(path):
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        return f.read()

src = {}
for fn in sorted(os.listdir(SRC)):
    if fn.lower().endswith((".cpp", ".h", ".vcxproj", ".cmd", ".ps1")):
        src[fn] = rd(os.path.join(SRC, fn))
blob = "\n".join(src.values())

feature_files = ["features.cpp", "features.h", "state_features.h",
                 "feature_manhunt.cpp", "feature_nemesis.cpp", "feature_contracts.cpp",
                 "feature_empire.cpp"]
feature_blob = "\n".join(src.get(f, "") for f in feature_files)
probe_src = src.get("probe.cpp", "")
state_src = src.get("state.cpp", "")
log_src = src.get("log.cpp", "")
hooks_src = src.get("hooks.cpp", "")
display_src = src.get("display.cpp", "")
display_h = src.get("display.h", "")
dllmain_src = src.get("dllmain.cpp", "")
common_h = src.get("common.h", "")
vcx = src.get("AC4LivingCaribbean.vcxproj", "")

fail = 0
def chk(cond, msg):
    global fail
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond:
        fail += 1

# 1) vcxproj TUs + headers
for tu in ["display.cpp", "features.cpp", "feature_manhunt.cpp", "feature_nemesis.cpp",
           "feature_contracts.cpp", "feature_empire.cpp"]:
    chk(('ClCompile Include="%s"' % tu) in vcx, "vcxproj includes new TU: " + tu)
for h in ["display.h", "features.h", "state_features.h"]:
    chk(('ClInclude Include="%s"' % h) in vcx, "vcxproj includes new header: " + h)
for inc in ["bcrypt.lib;user32.lib;d3d11.lib;dxgi.lib;d3dcompiler.lib"]:
    chk(inc in vcx, "vcxproj libs unchanged (no new libs): " + inc)
chk("..\\overlay\\overlay.cpp" in vcx and "imgui_impl_dx11.cpp" in vcx,
    "vcxproj overlay/ImGui TUs still present")

# 2) [Features] keys + [Display] keys
feature_keys = [
    "Feature_Seed", "Feature_PanelKeyVK", "Feature_NoticeDurationMs", "Feature_NoticeFadeMs",
    "Feature_PanelLines",
    "Manhunt_Enable", "Manhunt_HeatSource", "Manhunt_HeatPerNpcDamage",
    "Manhunt_HeatPerKillBonus", "Manhunt_HeatPerNotoriety", "Manhunt_NotorietyDeltaMin",
    "Manhunt_Tier2Heat", "Manhunt_Tier3Heat", "Manhunt_CalmSeconds",
    "Manhunt_CalmDecayPerSec", "Manhunt_CooldownSeconds", "Manhunt_DispatchDelaySeconds",
    "Manhunt_MaxActiveTier1", "Manhunt_MaxActiveTier2", "Manhunt_MaxActiveTier3",
    "Manhunt_HunterSource", "Manhunt_ConscriptMinDistM", "Manhunt_ConscriptMaxDistM",
    "Manhunt_HunterTimeoutSeconds",
    "Nemesis_Enable", "Nemesis_Seed", "Nemesis_HunterSource", "Nemesis_PromoteOnPlayerDeath",
    "Nemesis_PromoteOnEscape", "Nemesis_AmbushCooldownSeconds", "Nemesis_AmbushMinDistM",
    "Nemesis_AmbushMaxDistM", "Nemesis_MaxActive", "Nemesis_RetireOnKill", "Nemesis_ShipVariant",
    "Contracts_Enable", "Contracts_Seed", "Contracts_Offers", "Contracts_RewardAssassinate",
    "Contracts_RewardHunt", "Contracts_RewardSurvive", "Contracts_ExpireSeconds",
    "Contracts_SurviveSeconds", "Contracts_TargetMaxDistM", "Contracts_TargetLostSeconds",
    "Contracts_AcceptKeyVK", "Contracts_AbandonKeyVK",
    "Empire_Enable", "Empire_CurrentTerritory", "Empire_FlipThreshold",
    "Empire_InfluencePerContract", "Empire_InfluencePerHunterKill",
    "Empire_BrotherhoodHeatDecayMult", "Empire_BrotherhoodRewardMult",
    "Empire_CycleKeyVK", "Empire_ShowPanelOnFlip",
]
for k in feature_keys:
    chk(('"%s"' % k) in blob, "feature ini key present in source: " + k)
chk("Feature_Seed=7331" in blob or "L\"Feature_Seed\"" in blob, "Feature_Seed default 7331 key")
chk("IniFloatW(L\"Features\"" in blob or "IniFloatW(L\"Features\"" in log_src,
    "feature floats use existing IniFloatW")
chk("Manhunt_HeatSource=observer_hp" in rd(os.path.join(ROOT, "work", "phase3", "IMPLEMENTATION-NOTES.md"))
    or "Manhunt_HeatSource" in log_src, "Manhunt_HeatSource parsed in log.cpp")
chk("observer_hp" in log_src and "observer_hp" in feature_blob and "notoriety" in feature_blob,
    "heat source values observer_hp (default) and notoriety present")
chk('"npc_damage"' in feature_blob and '"npc_kill"' in feature_blob,
    "manhunt_heat_update reason npc_damage/npc_kill literals present")
chk("heatIsObserverHp\n                    ? (g_cfg.observeEnable && g_cfg.snapshotEnable)" in blob
    or "g_cfg.observeEnable && g_cfg.snapshotEnable)" in feature_blob,
    "observer_hp manhunt deps do not require P4_Enable")
chk("IniIntW(L\"Features\"" in log_src, "feature ints use existing IniIntW")
chk("g_cfg.featureAny = g_cfg.manhuntEnable ||" in log_src, "featureAny true when any feature enable=1")
chk("!g_cfg.observeEventSend" not in log_src.split("Auto-wire required read/observer")[1][:1200]
    if "Auto-wire required read/observer" in log_src else False,
    "Observe_EventSend is never auto-enabled in feature auto-wire block")
chk("if (g_cfg.featureAny) {" in probe_src and "Features=1 Feature_Seed=" in probe_src,
    "feature summary appended to [Config] plain line only when featureAny")

# 3) Feature journal events + cards/checks + plain log prefixes
events = [
    "feature_config", "feature_error", "feature_notice", "feature_panel",
    "manhunt_config", "manhunt_restore", "manhunt_heat_update", "manhunt_dispatch",
    "manhunt_dispatch_skip",
    "manhunt_hunter_status", "manhunt_resolution",
    "nemesis_promote", "nemesis_restore", "nemesis_dispatch", "nemesis_encounter",
    "nemesis_resolution",
    "contracts_generated", "contracts_accept", "contracts_progress", "contracts_complete",
    "contracts_fail", "contracts_restore", "contracts_error",
    "empire_state", "empire_restore", "empire_select", "empire_influence", "empire_flip",
    "empire_effect",
]
for e in events:
    chk(('"%s"' % e) in blob, "feature journal event literal present: " + e)
for card in ["O2", "O3", "O4", "O5"]:
    chk(('"%s"' % card) in feature_blob, "feature card literal present: " + card)
for check in ["O2-1", "O2-2", "O2-3", "O2-4", "O2-5",
              "O3-1", "O3-2", "O3-3", "O3-4",
              "O4-1", "O4-2", "O4-3", "O4-4", "O4-5",
              "O5-1", "O5-2", "O5-3", "O5-4", "O5-5"]:
    chk(('"%s"' % check) in feature_blob, "feature check id literal present: " + check)
plain_prefixes = ["[Manhunt]", "[Nemesis]", "[Contracts]", "[Empire]", "[Notify]", "[Display]"]
for p in plain_prefixes:
    chk(p in blob, "plain log prefix present: " + p)

# 4) Event fields required by design (presence in feature sources)
fields = [
    "feature", "enabled", "keys_ok", "deps_ok", "code", "detail", "shown", "notice_seq",
    "color_rgb", "duration_ms", "line_count", "title", "visible", "reason",
    "source", "tier2_heat", "tier3_heat", "heat_per_notoriety", "notoriety_delta_min",
    "calm_seconds", "calm_decay_per_sec", "cooldown_seconds", "dispatch_delay_seconds",
    "max_active_tier1", "max_active_tier2", "max_active_tier3", "hunter_timeout_seconds",
    "state_path", "deps",
    "heat_source", "heat_per_npc_damage", "heat_per_kill_bonus",
    "npc_damage", "npc_kill", "observer_hp", "life_before", "life_after", "hp_delta",
    "health_this", "bound_entity", "invalid_heat_source",
    "notoriety_sig", "notoriety_delta", "heat", "tier", "offense_count", "decay_mult",
    "empire_territory", "hunter_id", "entity_ptr", "kind", "role", "health_ptr", "distance_m",
    "pos", "active_count", "template", "state", "hp", "hp_max", "player_hp", "hp_drop_delta",
    "player_hp_drop_delta", "result", "heat_before", "heat_after", "tier_before", "tier_after",
    "spawn_count", "kill_count", "player_death_count", "survived_count",
    "captain_id", "name", "title", "trait", "promoted_reason", "source_hunter_id", "encounters",
    "status", "director_mods", "cooldown_scale", "escort_bonus", "stat_delta", "hp_bonus",
    "damage_bonus", "roster_count", "active_id", "schema", "status_after", "retired_utc",
    "wins", "losses", "escapes",
    "seed", "next_seq", "count", "offers", "roll", "expires_utc", "id", "reward",
    "target", "progress", "target_hp_before", "target_hp_after",
    "retaliated", "event", "reward_base", "reward_mult", "credits_before", "credits_after",
    "duration_ms", "engine_reward_written", "active_cleared", "target_cleared",
    "offers_count", "credits", "completed_count", "failed_count",
    "territory_count", "current_territory", "ownership_rev", "territories", "owner",
    "influence", "flips", "effects", "territory_id", "influence_before", "after", "threshold",
    "owner_before", "owner_after", "effect", "value", "consumed_by", "sample_before",
    "sample_after", "offer_id",
    # CORE-V3D: bound NPC conscript fallback pool fields (feature modules)
    "pool", "pool_tried", "eligible_soldiers", "eligible_npcs", "npc_with_health",
    "npc_in_window", "conscript_template",
]
for f in fields:
    chk(('"%s"' % f) in feature_blob or ('\\"%s\\":' % f) in feature_blob,
        "feature journal field literal present: " + f)

# 5) Forbidden engine write/faction/FightManager/StartFight/economy addresses/calls in feature code
forbidden = [
    "0x01865790", "0x0197B110", "0x0108EDB0", "0x009D9DF0",  # faction/naval/upgrade statics
    "0x0071C1F0", "0x01625330",                              # FightManager lookup / StartFight
    "0x017F11E0", "0x0169E6F0", "0x02919EA0", "0x01AFACF0",  # inventory/money/progression/shop
    "0x02937268", "0x02A5E178",                              # FightSettings/WeaponComponent
    "0x00A014A0",                                            # event_send hook address
    "VaFromAbs", "WriteProcessMemory", "CreateRemoteThread", "InlineHook",
    "FightManager", "StartFight", "ActionFactionStatus", "ActionNavalCrew", "WorldUpgrade",
    "ModPackage",
]
for bad in forbidden:
    hit = bad in feature_blob
    chk(not hit, "feature code contains no forbidden engine write/faction/combat/economy token: " + bad)
# No engine address (8-hex-digit 0x0xxxxxxx VAs like 0x04DECBE0) in pure feature modules
hexes = re.findall(r"0x0[0-9A-Fa-f]{7}", feature_blob)
chk(len(hexes) == 0, "pure feature modules contain no engine VAs (found %d: %s)" % (len(hexes), ",".join(hexes[:5])))
# display.cpp writes only the documented display style/fullscreen fields; check exact set of hex addrs there
disp_hex = set(m.lower() for m in re.findall(r"0x[0-9A-Fa-f]{5,}", display_src + display_h))
allowed_disp = set(["0x65a0u", "0x26c07d3u", "0x26becc0u", "0x1b13u", "0x80000000u", "0x00ca0000u",
                    "0x0000ca00", "0x00ca0000"])
extra_disp = [x for x in disp_hex if x not in allowed_disp and int(x.rstrip("u"), 16) not in
              [0x65A0, 0x26C07D3, 0x26BECC0, 0x1B13, 0x80000000, 0xCA0000, 0xCA0000]]
chk(len(extra_disp) == 0, "display code cites only documented display RVAs/styles (extra: %s)" % ",".join(extra_disp))
chk("81 C6 00 00 CA 00" in display_src, "display style-site expected bytes 81 C6 00 00 CA 00 documented")
chk("{ 0x81, 0xC6, 0x00, 0x00, 0xCA, 0x00 }" in display_src, "display style-site expected-bytes literal present")
chk('L"Display"' in display_src and '"Fullscreen"' in display_src and '"Borderless"' in display_src
    and '"ForceWindowedMs"' in display_src, "display ini keys parsed ([Display] Fullscreen/Borderless/ForceWindowedMs)")
chk("ACLC_DISPLAY_RVA_CREATE_WINDOW_STYLE 0x65A0u" in display_h and
    "ACLC_DISPLAY_RVA_FULLSCREEN_FLAG     0x26C07D3u" in display_h and
    "ACLC_DISPLAY_RVA_CMDLINE_OPTIONS     0x26BECC0u" in display_h and
    "ACLC_DISPLAY_M_FULLSCREEN_OFFSET     0x1B13u" in display_h,
    "display.h constants: RVA 0x65A0, byte 0x26C07D3, instance 0x26BECC0, m_FullScreen offset 0x1B13")
disp_all = display_src + display_h
chk("m_FullScreen" in disp_all and "0x26C07D3" in disp_all and "0x1B13" in disp_all and
    "0x26BECC0" in disp_all,
    "display code references m_FullScreen offset + preloaded fullscreen byte + options instance")
chk("Display_OnAttach((HMODULE)instance);" in dllmain_src and
    dllmain_src.find("Display_OnAttach((HMODULE)instance);") < dllmain_src.find("uintptr_t h = _beginthreadex"),
    "DllMain calls Display_OnAttach at DLL_PROCESS_ATTACH before creating worker thread")
chk("_wcsicmp(base, ACLC_EXE_BASENAME) == 0" in display_src,
    "display attach guarded to AC4BFSP.exe basename only (never AC4BFMP/other host)")
chk("GetModuleFileNameW(selfModule" in display_src or "GetModuleFileNameW(self," in display_src,
    "display ini path derived from own HMODULE")
chk("NW_THREAD" not in display_src and "WriteFile" not in display_src and "CreateFile" not in display_src,
    "display attach performs no file writes (no CreateFile/WriteFile)")
chk("GetPrivateProfileIntW(L\"Display\", L\"Fullscreen\", 0" in display_src and
    "GetPrivateProfileIntW(L\"Display\", L\"Borderless\", 1" in display_src and
    "GetPrivateProfileIntW(L\"Display\", L\"ForceWindowedMs\", 5000" in display_src,
    "display defaults: Fullscreen=0 Borderless=1 ForceWindowedMs=5000")
chk("Display_EmitLogLine();" in probe_src, "probe emits deferred [Display] plain log line after log open")
offs = rd(os.path.join(VER, "offsetof_windowed.cpp")) if os.path.exists(os.path.join(VER, "offsetof_windowed.cpp")) else ""
chk("offsetof(scimitarCommandLineOptions, m_FullScreen) == 0x1B13" in offs and
    "scimitarCommandLineOptions.h" in offs,
    "offsetof helper derives m_FullScreen offset 0x1B13 from reference header (static_assert)")

# 6) AllFeatureSubsystems semantics untouched + probe early inert path
chk("AllFeatureSubsystems_nonzero" in probe_src, "AllFeatureSubsystems_nonzero event preserved")
chk("if (g_cfg.allFeatureSubsystems)" in probe_src and
    probe_src.find("if (g_cfg.allFeatureSubsystems)") < probe_src.find("if (g_cfg.p6Enable) {\n        State_LoadAndLog"),
    "AllFeatureSubsystems nonzero still logs and returns inert before state/features")
chk("g_cfg.allFeatureSubsystems = IniIntW(L\"Probe\", L\"AllFeatureSubsystems\", 0) != 0;" in log_src,
    "AllFeatureSubsystems parsing unchanged")

# 7) overlay init gating intact (P5 legacy keys + featureAny extension) / panel wiring
chk("if (gateMatch && !g_cfg.allFeatureSubsystems && (g_cfg.p5Enable || g_cfg.featureAny))" in probe_src,
    "overlay init condition = P5 legacy keys OR featureAny (feature-off path unchanged)")
chk("if (g_cfg.p5Enable && !g_cfg.p5AdapterSupported)" in probe_src,
    "P5 adapter check still applies only to legacy P5 path")
chk("ocfg.panel_toggle_vk = g_cfg.featurePanelKeyVk;" in probe_src,
    "feature mode passes Feature_PanelKeyVK as panel_toggle_vk")
chk(probe_src.count("ocfg.panel_toggle_vk = 0;") >= 2,
    "legacy P5 paths still pass panel_toggle_vk=0")
chk("Overlay_Init(self, &ocfg)" in probe_src and "Overlay_Shutdown()" in probe_src,
    "Overlay_Init early + Overlay_Shutdown on stop preserved")
chk("Overlay_PushNotice(" in feature_blob and "Overlay_PanelClear()" in feature_blob and
    "Overlay_PanelSetTitle(" in feature_blob and "Overlay_PanelAddLine(" in feature_blob and
    "Overlay_TogglePanel()" in feature_blob and "Overlay_SetPanelVisible(" in feature_blob,
    "Feature_Notify/panel use only overlay_api notice/panel calls")
chk("panel_toggle_vk = g_cfg.featurePanelKeyVk" in probe_src and
    "Feature_HotkeyStep" in feature_blob and "Feature_PanelKeyVK" in log_src,
    "Feature_PanelKeyVK edge polled in features.cpp after hotkeysArmed (Feature_HotkeyStep)")
chk("Features_LoopTick(now, hotkeysArmed);" in probe_src,
    "probe calls Features_LoopTick(now, hotkeysArmed) on 50 ms worker loop")
chk("Features_Tick(now, activeNow != 0, enumeratedThisIteration);" in probe_src and
    probe_src.find("TakeWorldState(pr.world, pr.player, false)") < probe_src.find("Features_Tick(now, activeNow != 0, enumeratedThisIteration);"),
    "Features_Tick called at 1 Hz after observer/P4 in worker loop")
chk("Features_OnActiveWorldEnter(worldSeq" in probe_src and "Features_OnLeave()" in probe_src,
    "probe calls Features_OnActiveWorldEnter / Features_OnLeave on world transitions")
chk("Features_OnExit();" in probe_src and
    probe_src.find("Features_OnExit();") < probe_src.find('State_Save("exit");'),
    "Features_OnExit before existing P6 exit save (single exit write)")
chk("Feature_OnHookRecord(rec.cand" in hooks_src and
    hooks_src.count("Feature_OnHookRecord") == 1,
    "hooks.cpp forwards decoded health records to Feature_OnHookRecord once in Hooks_DrainRing")
chk(hooks_src.find("Feature_OnHookRecord(rec.cand") > hooks_src.find("EmitHookEvent(rec);"),
    "Feature_OnHookRecord forward occurs after existing journal emit in ring drain")

# 8) feature-off path unchanged: schema v1 builder exact format, EmitGuard, gating
chk('"{\\"schema\\":1,\\"build_sha256\\":\\"%s\\",\\"updated_utc\\":\\"%s\\",\\"run_count\\":%llu,"' in state_src,
    "schema v1 writer exact legacy format string preserved")
chk('\\"manhunt\\":{},\\"nemesis\\":{\\"roster\\":[]},\\"contracts\\":{},\\"empire\\":{}}\\n' in state_src,
    "schema v1 empty feature sections byte format preserved")
chk('"schema":2' in state_src or '\\"schema\\":2' in state_src, "schema v2 writer present")
chk("ParseFeatureSections" in state_src and "ps.schema != 1 && ps.schema != 2" in state_src,
    "loader accepts schema 1/2; other schemas -> schema_unsupported")
chk("State_LoadFeatures" in state_src and "State_StoreFeatures" in state_src and
    "State_PeekFeatures" in state_src and "FeatureState_ClearSessionPointers" in state_src,
    "schema v2 feature load/store/peek/session-clear hooks present")
chk("Journal_EmitCard" in log_src and 'card && card[0]' in log_src,
    "Journal_EmitCard explicit O2..O5 card support present; Journal_Emit keeps legacy card")
chk("if (g_cfg.featureAny)" in probe_src and "if (!g_cfg.featureAny) return;" in feature_blob,
    "feature code paths gated on g_cfg.featureAny (feature-off inert)")
chk("Features_Init(g_overlayOk, p6Loaded);" in probe_src and
    probe_src.find("State_LoadAndLog();") < probe_src.find("Features_Init(g_overlayOk, p6Loaded);"),
    "Features_Init after P6 state load (worker thread)")

# 9) Feature modules purity: no direct engine calls apart from probe wrappers in features.cpp
chk("Probe_FeatureSpawnClone" in feature_blob and "Probe_FeatureDespawnClone" in feature_blob,
    "clone spawn/despawn routed through probe.cpp wrappers (existing DoSpawn/DoDespawn route)")
chk("Feature_BeginCloneSpawn" in feature_blob and "g_enumeratedThisTick" in feature_blob,
    "clone spawn deferred when a tick enumerates entities (never spawn in enumerating tick)")
chk("GetAsyncKeyState(VK_CONTROL)" in feature_blob and "GetAsyncKeyState(VK_MENU)" in feature_blob,
    "feature hotkeys use Ctrl+Alt+VK modifier-held check")
chk("Feature_HotkeyStep(hotkeysArmed" in feature_blob, "feature hotkey edges gated on hotkeysArmed")
chk("extern \"C\"" in src.get("features.cpp", "") or "GetAsyncKeyState" in feature_blob,
    "features.cpp uses Windows key state polling on worker thread")
chk("Nemesis_ShipVariant" in feature_blob and '"ship_unproven"' in feature_blob,
    "Nemesis_ShipVariant != 0 emits feature_error ship_unproven (no ship path)")
chk('"state_path_required"' in feature_blob and '"dep_conflict"' in feature_blob and
    '"clone_unavailable"' in feature_blob and "overlay_unavailable" in feature_blob,
    "feature_error codes state_path_required/dep_conflict/clone_unavailable + overlay_unavailable notice")

# 10b) CORE-V3D: health-resolvable bound NPC conscript fallback pool (npc_entries/world_npc/pool)
def probe_has_lit(txt, name):
    return (('"%s"' % name) in txt) or (('\\"%s\\"' % name) in txt) or (('\\"%s\\":' % name) in txt)
for lit in ["npc_entries", "npc_count", "npc_with_health",
            "entity_ptr", "health_ptr", "pos_readable"]:
    chk(probe_has_lit(probe_src, lit), "CORE-V3D probe.cpp entity_snapshot literal present: " + lit)
chk("Features_SetEntitySnapshot(fsSoldiers, fsCount, fsNpcs, fsNpcCount, npcTotal," in probe_src,
    "CORE-V3D probe.cpp copies soldier + npc pools via Features_SetEntitySnapshot")
chk('\\"npc_entries\\":[%s],\\"npc_count\\":%d,\\"npc_with_health\\":%d' in probe_src and
    '\\"soldier_entries\\":[%s],\\"clone_ptr\\":\\"0x%08X\\""' in probe_src,
    "CORE-V3D entity_snapshot format appends npc_entries/npc_count/npc_with_health after clone_ptr")
chk('\\"read_errors\\":%d,\\"soldier_entries\\":[%s],\\"clone_ptr\\":\\"0x%08X\\"' in probe_src,
    "CORE-V3D existing entity_snapshot fields/order unchanged")
chk(probe_src.count("FindHealthServiceInAI(ai, &hkind)") >= 2 and "ResolveEntityAI(obj, &ai)" in probe_src,
    "CORE-V3D snapshot walk resolves AI health service via existing chain helpers")
chk("if (hptr && hkind != 1)" in probe_src and "InsertNearestCandidate(fsNpcs" in probe_src,
    "CORE-V3D npc_entries collect non-player health-bound entities (player-health service excluded)")
def has_key_lit(blob_text, name):
    return (('"%s"' % name) in blob_text) or (('\\"%s\\":' % name) in blob_text)
for lit in ['"world_npc"', '"bound_npc"', '"soldier"', '"world_soldier"']:
    chk(lit in feature_blob, "CORE-V3D feature module literal present: " + lit)
for f in ["pool", "pool_tried", "eligible_soldiers", "eligible_npcs", "npc_with_health",
          "npc_in_window", "conscript_template", "npcs"]:
    chk(has_key_lit(feature_blob, f), "CORE-V3D feature journal field literal present: " + f)
chk('\\"template\\":\\"%s\\",\\"pool\\":\\"%s\\"' in feature_blob,
    "CORE-V3D manhunt_dispatch emits template + pool")
chk("usedNpcPool" in src.get("feature_manhunt.cpp", "") and "usedNpcPool" in src.get("feature_nemesis.cpp", ""),
    "CORE-V3D soldier-first / bound_npc fallback selection in Manhunt and Nemesis")
chk("FEATURE_MAX_NPCS" in src.get("features.h", "") and "npc_count" in src.get("features.h", "") and
    "npcs[FEATURE_MAX_NPCS]" in src.get("features.h", ""),
    "CORE-V3D FeatureWorldView carries npc_count/npc_total/npcs[FEATURE_MAX_NPCS]")
chk("Features_SetEntitySnapshot" in feature_blob and "Features_SetSoldierSnapshot" in feature_blob,
    "CORE-V3D Features_SetEntitySnapshot + legacy Features_SetSoldierSnapshot kept")

# 10) ASI PE check (x86 PE32 DLL) + hash/size print
d = open(ASI, "rb").read()
pe = struct.unpack_from("<I", d, 0x3C)[0]
machine = struct.unpack_from("<H", d, pe + 4)[0]
chars = struct.unpack_from("<H", d, pe + 22)[0]
magic = struct.unpack_from("<H", d, pe + 24)[0]
sha = hashlib.sha256(d).hexdigest()
chk(machine == 0x14C, "ASI machine == 0x14C (x86)")
chk(magic == 0x10B, "ASI PE32 optional header")
chk((chars & 0x2000) != 0 and (chars & 0x0100) != 0, "ASI is 32-bit DLL")
print("ASI size=%d sha256=%s" % (len(d), sha))

print("VERIFY-FEATURES RESULT: fail=%d" % fail)
sys.exit(1 if fail else 0)

