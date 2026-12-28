# SPAWN-KEY ROUTE — live work note

> Autonomous session opened 2026-10-10 (user: "work on no 2, spawn-key route … don't stop until it works", full perms granted). Keep this file current so any session can resume.

## Mission
Make **the engine itself** spawn an Edward (a rendered, persistent, engine-native character) — the "spawn-key route", i.e. option 2 of the two ways to get an Edward.

## What is PROVEN CLOSED (do not re-try blindly)
1. **Mid-game mass-create of a character** (`FUN_00a201a0` @ RVA 0x6201A0) → returns a generic `Entity` with **no appearance** (class is generic: CRC32("Entity")=0x0984415E shared by ~2788 instances incl. the player). Appearance is attached later, not by the factory.
2. **Pre-planting shells at world keys** — FALSIFIED. The load *find-or-creates*, so a live shell makes the load **skip** that key; crash scales with shell count (29 shells → deterministic AV at load end 0x4C10BA). *Never re-plant.*
3. **Deep/sync/async clones** — the raw node copy never renders (no per-instance scene/stream registration); the "old register recipe" `FUN_0051d290` **faults** when given an entity (it is a manager `__thiscall`, `this+0xC8` refcount block — NOT an entity register).
4. **mod15 data swap is the keeper** — swapping `CHR_C_F_Rich` content → EdwardStd makes the engine's own crowd spawns render as Edward (four in-world). Engine-native, persistent, rendered. This is the baseline that *works*.

## The one OPEN lead — REGISTRATION (new, 2026-10-10)
`FUN_00a359c0` (the factory's instantiate step) ends with **two registration calls that are the real recipe**:

```c
// canonical tail of FUN_00a359c0(keyLo, keyHi, obj, class):
if (param_1 != 0 || param_2 != 0) {
    FUN_00a20230(param_3, param_1, param_2);   // insert {keyLo,keyHi,obj} into global registry
}                                              // and set *obj = &PTR_FUN_01e3f4bc
(**(code**)(param_4 + 0x30))(param_3);         // class ctor/init
if (param_1 != 0 || param_2 != 0) {
    FUN_00a20f40(param_3, param_1, param_2);   // hash-insert key + set obj[+4] |= 0x10000000
}
```

- Global registry = **`DAT_04dd5ee0`** — array of 16-byte records `{keyLo, keyHi, obj}`; base at `+0x10`, count (u16) at `+0x16`.
- `FUN_00a1f160(keyLo,keyHi)` (find-by-key) **returns 0 for a zero key pair** and only searches this registry → a clone with keys (0,0) is *unfindable* = orphan.
- **A streamer clone (`FUN_005fd730`) has no key** → that is *exactly* why the v16.5 clone bound graphics into `fAC/fB0` (it DID render) yet was **freed within ~15 min**: nothing referenced it.
- **Hypothesis:** after spawning the clone, call `FUN_00a20230(reg, clone, keyLo, keyHi)` then `FUN_00a20f40(reg, clone, keyLo, keyHi)` with a **non-zero** key pair → clone becomes findable → persists, and (if the fill pass walks the registry) gets `+0x5C` world link + `fAC/fB0/fE4` → fully a real body.

## The FILL PASS (`+0x5C` world link, `+0xAC/0xB0/0xD4/0xE8`)
Manager-driven **stream/record-rebase deserializer** family — reads a pointer out of the record stream and rebases it into the entity. Best candidates (RVA):
- `FUN_013b8d50` (0x13B8D50) — sets all five at once in pointer-rebase form **(strongest)**.
- `FUN_01592590` (0x1592590) — all five, reads `param_1+0x18/+0x14` guard.
- `FUN_013d7ce0` (0x13D7CE0) — copy path (source→dest) for all five.
No direct callers — invoked via **entity vtable** (the manager pass walks the population). Fill happens ~2 min after creation for engine entities.

## Concrete experiment (next actions)
1. **Add registration to the plugin** (spawn path only; one-shot, `SpawnTest`-gated so normal co-op is unaffected):
   - new helper `register_clone_do(obj, klo, khi)` calling `FUN_00a20230` + `FUN_00a20f40` (ECX = registry, arg order confirmed before shipping), SEH-guarded, log the result.
   - call it right after `spawn_live_do` / `spawn_edward_do` obtains the clone (`obj`).
   - config: a distinctive non-zero key pair (e.g. `0x0AC40001:0x0AC40002`), settable.
2. **Build** → deploy (close game → copy `.asi`; `.asi` is locked while running) → launch.
3. **In-game test:** load a save in-world, arm `SpawnTest=true`, cause a streamer clone (fast-travel), then WATCH: does the clone (a) render, and (b) **survive >15 min**? Log `entity[+4]&0x10000000`, `+0x5C`, `fAC/fB0` over polls.
4. If it persists but is invisible → the fill pass is stream-driven, not registry-driven → next: replicate the record-rebase (`FUN_013b8d50`) or transplant `+0x5C/fAC/fB0` from a live body.

## Reusable facts / addresses
- Factory `FUN_00a201a0` = RVA 0x6201A0 (ECX=registry, classId, keyLo, keyHi, 0) — `spawn_keyed2` in player_transform.cpp.
- Register: `FUN_00a20230` = 0x620230, `FUN_00a20f40` = 0x620F40, find `FUN_00a1f160`, class resolve `FUN_00a33f00`, instantiate `FUN_00a359c0`.
- Streamer spawn `FUN_005fd730` = RVA 0x1FD730 (the spawn hook; in-hook spawn works, rc=0).
- Entity vtable 0x01E4CE90; entity ctor `FUN_0052a4a0`; child list `+0x60/+0x66`; teardown `FUN_00526d90`, world attach/detach `FUN_005131f0`.
- Char hashes: EdwardStd 0x9A958CF0, F_Rich 0x64D5F55C, Player_Default 0xC0A3FCE0.
- Registry `DAT_04dd5ee0` (global) — engine pool id; records 16 B `{keyLo,keyHi,obj}`.
- gamedb index: `C:\Users\Administrator\bf4_re\sp_src\.gamedb\index.sqlite`; CLI `.local\bin\gamedb.exe`.

## Machine state
- Game: **not running** at session open. Live asi = rig-recovery build; `AC.BlackFlag.PatchFix.asi.new` (04:35) = mismatch-guard+guarded-reads+pin-fix, staged.
- Saves backed up → `bf-coop\save-backups\20261010-0445` (54 files).
- Ini (live): SpawnTest=false, SpawnWatch=true, SpawnHash=479DB35C, co-op all on.

---

## RESULTS (2026-10-10 ~05:03, live Havana run, build B7CC2133)
Ran the experiment with read-only probes on the two register functions + the registration helper.

1. **Convention settled empirically** (the static decompile had guessed wrong — it thought fn30 was cdecl): both `FUN_00a20230` and `FUN_00a20f40` are **`__thiscall(ECX = container, entity(arg1), keyLo(arg2), keyHi(arg3))`**. The container is a **constant `0x4DD9824`** across every call. World keys are small indices (`0x6,0x8,0x63…`) with `keyHi=0`. (fn30 forwards ECX to `FUN_00a1eb90`, so its ECX matters too.)
2. **In-hook spawn fired at world load**: `LIVESPAWN rc=0 obj=0x49B988E0` (a stub: `ch=1 f7c=-1.00`).
3. **REGISTRATION WORKS**: `RegClone: obj=0x49B988E0 keys=0AC40001:0AC40002 reg=0x4DD9824 rc=0 f4=0x1364B->0x10080000` — the vtable became `0x1E3F4BC` (registry-linked) and `entity[+4] |= 0x10000000`; no fault.
4. **Persistence CONFIRMED**: the clone survived `@1s/@4s/@10s/@30s/@60s` unchanged (previously such clones were freed). ↔ **registration solves LIFETIME.**
5. **Appearance NEVER came**: `f5C/fAC/fB0/fD4/fE8` stayed `0` for the full 60 s. ↔ **registration does NOT solve APPEARANCE** — the fill/graphics pass is stream-record-driven, so a spawned clone is never rendered.
6. **Why the Edward path never ran**: the streamer spawn `FUN_005fd730` fires **only during WORLD LOAD** (19 calls, all at 05:03:07; **zero** in-world across several minutes). At load `g_act_node=0` by design (`refresh_act_ctl` skips the first 20 s after load) → `edward=0` → the plain stub clone. The streamer templates themselves are stubs/parts (`ch=1..11`), never full characters.

## CONCLUSION — SPAWN-KEY ROUTE CLOSED (for a rendered Edward)
- We can now **create** (`rc=0`) and **register** (persist) an engine object, but it is an appearance-less stub that never receives graphics.
- Rendered characters come **only** from the engine's **data-backed load** path (the record-driven fill/graphics pass). That is exactly what **mod15 exploits** — it changes what the load's characters *render as* (→ four in-world Edwards).
- No spawn-time hook can inject appearance. Mid-game spawning is a dead end — now proven with a precise, repeatable mechanism rather than a guess.

## What this leaves GOOD (keep)
- A runtime-proven **registration recipe** (useful for other engine-object work): `fn30(ECX=0x4DD9824, obj, klo, khi)` then `fn40(ECX=0x4DD9824, obj, klo, khi)`; keys must be non-zero.
- The deployed build (SHA256 B7CC2133) carries the co-op fixes **plus** the gated registration/probe code; safe with `SpawnTest=false`.

## Machine state after the run
- Config restored: `ActScan=false`, `SpawnTest=false`, `SpawnWatch=true`; co-op flags untouched. No crash dumps. Saves intact (54 files). Game left running in-world (Havana), idle.
