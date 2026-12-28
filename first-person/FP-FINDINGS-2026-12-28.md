# First-person mode, findings 2026-12-28 (static only, nothing launched, AC4-MAIN untouched)
Source read: D:\Work\cp-ac4mods\source\Modules\FirstPerson\FirstPerson.cpp. Installed AC4-MAIN FirstPerson.dll (863244ec..) not byte-compared to it.
## How it works [V source + IDA 0x410070]
- Hook 0x4100FA, inside the per-frame camera copy (camera mgr +0x10 pos, +0x20 quat, then +0x34 FOV). F7 toggles.
- The stock third-person camera still runs; its position is replaced by the midpoint of the two eye bones, orientation is kept.
- Meshes whose bones are all < HeadCutoff (0.3 m) below the head become shadow-only. krys's log 00:13:05: 1 of 7 meshes.
## Faults [V in source; effect in game not observed by me]
1. Raw eye position, no smoothing: all head animation goes to the view.
2. FOV never set: third-person value stays (Ground Cam 0.80721 rad = 46.25 deg).
3. Fights: view slerps fully to the target in 0.2 s, player cannot look away; on target loss LockWeight decays but is not used -> snap.
4. No check for cinematic (m_CinematicMode) or menu (m_IsMenuCamera) cameras or for the game state. Only Freecam turns it off.
5. Deactivate forces HideMainCharacter = true; 5 of 55 decoded cameras ship with 0.
6. Stock camera logic still steers the look: return-to-default azimuth, collision prevention, slope compensation.
## Camera data [V decoded, 55 of 57 records with 0 bytes left; the 2 Diving Bell ones fail on class 66cf3f60]
DataPC.forge / Game Bootstrap Settings (embedded records; FcWheel, map pack, CombatPreset override records there too).
Ground Cam 0xdf2275e: DefaultFOV, ProceduralPolarCurve distances 1.5/3.325/4.2, angles -40..75, input damping 14, HideMainCharacter 1.
SpyGlassCamera 0x346436539 is the only AC2FirstPersonCamera. Decoder tools/camdec.py, output out/cam_*.txt.
COVERED: DataPC, extra, extra_chr, patch forges. Not scanned: world forges, dlc_*.
## Data vs code
- Data/config: FOV, look range, auto-recentre, input damping, eye offsets. Camera records are shared, so they change third person too.
- Code (the module): faults 1, 3, 4, 5 and FOV only while first person is on.
- Data-only first person would be always on and would not follow the head bone [no data route found; not exhaustively searched].

## Module 1.1.0, state at hand-over (2026-12-28)
Checked in game (hidden copy): module loads, all hook sites patched, first person starts with the game (StartEnabled), one frame standing still:
FOV 1.0472 rad (60 deg), pitch 0 at curve ratio 0.5, no body in the way, HUD intact (shots/a1.png).
Not checked: look up/down, walking, climbing, fights, aiming, helm, spyglass, cutscenes, toggling off. A measuring run was stopped at krys's request; krys tests by hand.

## 1.1.1: invisible body (krys's report, 1.1.0)
Cause (static, SP exe): SetCurrentCamera 0x420F30 -> 0x4FB590 -> 0x4F7800 puts the main character in the near-camera query if the camera has
HideMainCharacter at switch time. Every frame 0x63BBB0 -> 0x5062E0 -> 0x505FB0 re-hides (0x504F60 -> 0x50EA80 SetIsHidden 1) every character within
NPCHideDistance (camera+0x44). It overrides the module's own unhide, and a hidden entity also has no shadow. The stock module has the same fault.
Fix: hook 0x504F60 (ret 4), skip the player and what is attached while first person is on.
Second fault: head meshes were picked by height below the head at toggle time; krys's log alternates 1 of 7 / 5 of 7 shadow-only. Why the pose differed is
UNPROVEN. Now by 3D distance from the head, and never a mesh with hips/spine/leg/foot/forearm/hand bones. Each mesh is logged.
In-game result: not checked, krys tests.

## 1.2.0: first person in every in-world action (built and installed in game\, not checked in game)
krys's log 00:48 (1.1.1): "hidden 0 times", 2 of 7 meshes shown (body, 1.6 m), 5 are head/hair/hood within 0.31 m. So "5 of 7" is a correct pick, not a fault.
Regression of 1.1.0/1.1.1: they paused first person for every camera but free-roam/fight/lock, and for cameras with HideMainCharacter 0. The stock module never paused.
Now only: SceneManager (0x2AC0BA4) InCinematic +0x18 [set/cleared by counted enter 0xFFDF80 / leave 0xFFE030], Camera2 CinematicMode bit 1 of +0x64
[set at 0x7E8CB0, 0x169224F, 0x1A58F89, 0x7226B5], IsMenuCamera, polar distance >= 10 m (fast travel), AC2FirstPersonCamera family (spyglass, present day).
UNPROVEN: that every story cutscene sets one of these, and that no in-world action does. The log prints each camera change ("Camera: ...").
Combat: all near-camera hiding skipped while on (0x504F60), because NPCHideDistance 0.6 m hid enemies at grapple range; view follows FightManager target
(CombatFocus 0.8, also in finisher cameras, which have no PolarControls); +6 deg FOV; loot/switch cameras no longer zoom; aiming (0.5236) does.
Class check: vtable slot 5 of free/fight/lock/naval/spyglass/naval-cinematic returns the descriptor used in CameraClasses: PASS (tools/slot5.py).

## Installed in AC4-MAIN 2026-12-28 01:32
On krys's request. Backup: D:\AC4-MAIN\backup-pre-firstperson-20261228-013249.

## 1.3.0 (after krys's fight on 1.2.0; NOT seen in game yet)
- Aiming only up/down: CAUSE FOUND (log + code). Aiming uses the base LockingCamera (descriptor 0x279D6C0), missing from
  the table, so it was "scripted" and the yaw was forced to the body/enemy. Now yaw and pitch come from the game camera.
  Unknown camera classes default to the game camera's direction, not to scripted.
- FOV: 1.2.0 scaled the game's FOV by about 2 (FOV 80 + 6 in fights) up to 95 vertical, wrote it into the camera state
  and saved a stale camera FOV. Which of these made the picture flip is UNPROVEN. 0x40FE70 reseeds state+0xC8 from
  camera+0xB0 every update, so plain per-frame compounding is ruled out for normal cameras. Now the state is never
  written, FOV is a fixed value with only the aim zoom (x0.7), and the forced FOV (0x2ABEBE8) is cleared. CombatFOV removed.
- Tracking: state+0x18E (set by PolarControls 0x7EB6E0 after the dead zone) = player moves the look stick/mouse. The fight
  camera's own swinging is ignored unless that is set. Lock turns only beyond 6 degrees, speed limited, on the body, not the head bone.
- Backup: D:\AC4-MAIN\backup-pre-firstperson-1.3.0 (1.2.0 dll + ini), D:\AC4-FP\out\FirstPerson.1.2.0.dll

## 1.3.1 Templar scarf (NOT seen in game yet)
- Dark Templar hood (HoodUp, separate mesh) was already shadow only (log 03:54: 5 of 7). What stayed in view is the scarf:
  submesh 2 of Templar_LOD0 (964bf62c4), one connected piece of 549 triangles / 371 vertices, up to 1.70 m, 3 cm under the eyes.
- Same vertex buffer in the retail TemplarArmor and the DarkTemplarSlot pack: 281568 bytes, stride 32, FNV-1a 5A6062E8. Scarf vertices
  4345-4534, 4651-4674, 4889-5045, not shared with the chest straps.
- Call 0x8A8290 -> 0x8F9E50(render mesh, compiled mesh): vertex data compiled+0x20/+0x24, engine buffer at render mesh+0x34,
  D3D buffer at engine buffer+0xC (read at each bind, 0x873D30), reference count +4. A second D3D buffer is swapped in while FP is on.
- Offline views: tools\scarfvb.py -> out\templar_vb.png. Removing the scarf entirely shows the hollow coat, so it is lowered and closed.
- Other outfits with hood, hat or hair inside the body mesh (Altair, Ezio, Connor, Drake, Morgan, Legend, Whaler, Marooned) are not handled.
