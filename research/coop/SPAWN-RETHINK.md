# SPAWN — the complete map, the walls, and the next experiments

> Written 2026-10-10 after a marathon session. Purpose: let a fresh, focused session finish the
> job without re-deriving anything. Everything here is either **verified live** or explicitly
> flagged as unverified. Read §5 first if you only want the next actions.
>
> **SUPERSEDED IN PART (2026-10-12):** this file was written 2026-10-10, before §15. The §1 verdict
> ("not achieved") and §12–§14 are the **retracted naive-route dead ends**; **§15 is the answer — the
> spawn IS achieved** (credit `Kamzik123/AC4Coop`). Jump to §15 for the working route.

---

## 1. Objective and honest verdict

**Goal:** make AC4 Black Flag (SP, `AC4BFSP.exe`) render a **character we control** in the
single-player open world — any humanoid model is fine, as long as we can drive its **position,
animations and combat**. The user explicitly does **not** want the existing "ghost" hack (snatch a
streamed crowd NPC + data-swap a class's look) because it is inconsistent.

**Verdict:** not achieved, and not achievable by the routes attempted. But the **entire engine
spawn architecture is now decoded**, and two doors are *unfinished*, not closed:

- **Data route** — the engine's own load-time placement. We can read/write the format; the open
  question is *which field the loader actually keys off* (see §5-B).
- **Runtime route** — the engine's live actor spawn-request queue. Hookable in principle; the
  sites we tried crash (see §5-C).

Everyone reading this should know up front what is **dead**: runtime entity creation via the
low-level factory (§3-1), the MP avatar/netcode in SP (§2-k), and the plugin's mid-hook on
`0x5A8700` (§3-5).

---

## 2. The engine's spawn architecture (decoded — reference)

Address convention: gamedb `FUN_xxxx` = **runtime VA** with image base `0x400000`; the plugin uses
`RVA = VA − 0x400000`.

- **Entity class** = `crc32("Entity")` = **`0x0984415E`** (shared by ~2788 instances incl. the
  player). Entity vtable **`0x01E4CE90`**; marker `+0x68 == 0x04DD5F8C`; humanoid flag
  `+0x7C ≈ −0.5`; children count `+0x66`; the "c14" walk-child vt **`0x01E41E58`** with its local
  skeleton at **`c14+0x134`**; skeleton `+0x90` mode / `+0xA0` hier (bones at `+0x3E`) / `+0xA4`
  pose.
- **Mass-create factory `FUN_00a201a0` (RVA `0x6201A0`)**: find-or-create by
  `(classId, keyLo, keyHi)` → a generic, **appearance-less** `Entity` node. `FUN_00a33f00` resolves
  class, `FUN_00a1f160` finds by key, `FUN_00a359c0` instantiates + registers.
- **The fill/scene pass** attaches the visual: `entity+0x5C` (world link), `+0xAC` (fAC),
  `+0xB0` (fB0), `+0xD4`, `+0xE8` (controller). It is **stream-record driven** and only fills the
  world's own data-backed population. A runtime-created/cloned node never enters it (§3-1).
- **Keyed registry**: container struct at **VA `0x4DD9824`** (i.e. `base + 0x49D9824`; **NOT**
  `+0xDD9824` — that subtraction bit several builds). Layout: `+0x10` = record-array base,
  `+0x16`/`+0x18` = count, records **16 B `{keyLo, keyHi, obj, pad}`**. Find-by-key
  `FUN_00a1f160` (RVA `0x61F160`); registration `FUN_00a20230` (`0x620230`) + `FUN_00a20f40`
  (`0x620F40`) — both **`__thiscall(ECX = container 0x4DD9824, entity, keyLo, keyHi)`** (verified
  live). `entity[+4] |= 0x10000000` = "registered".
- **World data / placements**: cell resources are `Cell#####_DataBlock` (class
  `crc32("GridCellDataBlock")` = `0xAC2BBF68`). Payload = `[u8 tag][u64 datablockId][u32
  0xAC2BBF68][u32 memberCount]` then at `+0x11` a `memberCount`× **10-byte membership list**
  `[u16 marker=1][u32 keyLo][u32 keyHi]`. The cell also contains `Entity` records; each has an
  inline 4×4 transform at `payload+0x0E` (**row3 translation at `+0x3E`, w=1.0**).
- **Character binding** = a serialized **`DynamicReference`** (class hash
  `crc32("DynamicReference")` = **`0x9F1640AF`**), signature bytes `AF 40 16 9F 01 03`, with the
  character's **`.EntityBuilder` u64 at sig+6** and a duplicate at **sig+15** (must match).
  Assassin ids: **Ah Tabai `0x062EA6444C`**, Adéwalé `0x048915F8FF`, Duncan Walpole `0x0751BAB7D4`,
  generic Assassin `0x07815F7672`.
- **The load reader `FUN_009f55c0` (RVA `0x5F55C0`)** — *this is the key one*. Signature
  **`__thiscall(ECX = Reader*, uint32 targetClassHash, void** ppField, void* ctx)`** (`ret 0xC`).
  It reads `[u8 flag][u64 fileId]` **from the reader's byte stream at `reader+0x14`** (the cursor),
  NOT from `&field`; `flag==0` → `*ppField = FUN_00a0bde0(id_lo, id_hi)`
  (file-reference find-or-create). Sibling `FUN_009f54f0` does the array-element form. Others:
  `FUN_009fc0b0` (tag-dispatched), `FUN_009fbda0` (`[u8 flag][u64 key][u32 classHash]` = inline
  sub-object/component reader), `FUN_009fbcb0` (`[u64 key][u32 classId]`), `FUN_009fdbb0`.
- **The `DynamicReference` deserializer `FUN_00637f70` (RVA `0x237F70`)** = DR object `vtable+8`.
  Body: `FUN_009fc0b0(0xBB96607D, this+4, ctx)` (primary) then `FUN_009f55c0(0xBB96607D, this+8,
  ctx)` (dup). At the cursor, a **filled** slot = `01 03 <u64 primary> 00 <u64 dup>` (primary at
  cursor+2, dup at cursor+11); a **null** slot = `03 00…`. Class hashes are `0xBB96607D`
  (`ManagedObject`), which is why `0x9F1640AF` never shows in the reader's args.
- **The spawner component** = `SpawningSpecification` (crc32 = **`0xFC668456`**) embedded inside an
  `Entity`, containing `SpawnNPCParams` (`0x94D05600`) whose `DynamicReference` sub-object is the
  **"which NPC to spawn"** slot. In `Cell01364`: `GEN_CityEvent_Courier_001` (Entity
  `0xACB37DB45`) embeds one; `NAV_UNI_SCH_AFleet_TheRevenge_001` embeds another.
- **The live spawn-request queue** (the engine's real free-roam actor spawner):
  `FUN_005a8700` (builds a 0x40-byte request) → enqueue `FUN_005a8a80` / `FUN_005a7f20` → drain
  `FUN_00455240` (`Ai::SpawningManagerUpdate1`, `world+0x924`) → attach `FUN_0043a190` →
  graphics attach `FUN_004a75b0`.
- **MP infra is compiled OUT of SP**: `NetPlayer`, `CharacterSkinsComponent`, `HIJACK_SKIN`,
  replication strings/classes do not exist in `AC4BFSP.exe` (proven by raw string + class scan of
  both exes). Porting it is a recompile-scale project, not a mod.

---

## 3. Routes tried, and exactly why each failed (all evidence-backed)

1. **Runtime creation via the factory — CLOSED.** In-hook `FUN_00a201a0` + registration
   (`FUN_00a20230`/`FUN_00a20f40`, `entity[+4]|=0x10000000`) → the node **persists** but stays
   `f5C/fAC/fB0 = 0` for 60 s → never renders. The fill is stream-driven (§2).
2. **Data — brand-new record (P3/P3b).** Appended a new `Entity` + a membership entry with a
   **fabricated** key `0xBF4D0001`/`0xBF4D0002`. Forge loads safely; **nothing appears** — a
   fabricated id does not resolve (`atkbf resolve64 0xBF4D0001` → not in the FileList).
3. **Data — real-id repurpose (P4).** Repurposed `GEN_MapIcon_Shop_001` (real id `0x829B22E11`),
   kept its id + membership, replaced the payload with a character payload (Ah Tabai + transform).
   Loads safely; **not visible**. Debugger showed the loader materialises cell members **by KEY**
   and our ids never appear (§4).
4. **Data — spawner fill (P5/P5c).** Filled the courier's `SpawnNPCParams → DynamicReference` with
   `CHR_U_AhTabai.EntityBuilder` (`0x062EA6444C`) and moved the spawn position onto the player.
   Loads safely; **not visible**.
5. **Live spawn hook via the plugin.** Mid-hook on `FUN_005a8700` (RVA `0x5A8700`) →
   `VEH: ACCESS_VIOLATION ... at AC4BFSP.exe+0x5A8701`, `Current: E9 A3 7C 8D 04` → the **install
   itself** faults (a page-write failure at that address), regardless of a fault-proof callback.
6. **Debugger (Frida).** Hooks armed on REF/DR/ENQ/ATTACH/GFXATT (and `0x5A8700`). `0x5A8700`
   **also crashed Frida** ("unable to intercept" class failure on `0x455240`; `0x5A8700` faulted a
   call). With `0x5A8700` removed, the 6-hook set still **crashed the game during load**, before any
   hook fired. So: Frida can hook the engine (proven), but the deep set destabilises it.

---

## 4. The debugger harness (Frida) — working, reusable

- **Frida 17.23.3** installed via pip (`C:\Users\Administrator\AppData\Local\Python\pythoncore-3.14-64\python.exe`).
  Works on the 32-bit game (attach, module base `0x400000`, Interceptor.attach).
- Scripts (in `bf-coop\tools\`):
  - `frida_watch.py` — first attempt (wrong offsets).
  - `frida_watch2.py` — REF hook on `0x5F55C0` + CTOR `0x52A4A0` + MASS `0x6201A0` (the REF id
    column is misaligned — see the fix below).
  - `frida_dr.py` — the corrected hooks: REF (`0x5F55C0`, reading the **cursor** at `ECX+0x14`),
    DR (`0x237F70`, primary at cursor+2 / dup at cursor+11), plus ENQ/ENQ7F/GFXATT/ATTACH.
- **Corrected reader snippet (use this):**
  ```js
  Interceptor.attach(base.add(0x5F55C0), { onEnter(a){
    const reader = this.context.ecx;
    const cur = reader.add(0x14).readPointer();
    const flag = cur.readU8();
    const id = cur.add(1).readU64();
    send(`REF cls=0x${a[0].toString(16)} flag=${flag} id=0x${id.toString(16)}`);
  }});
  Interceptor.attach(base.add(0x237F70), { onEnter(a){       // DynamicReference vt+8
    const cur = a[0].add(0x14).readPointer();
    const tag = cur.readU8();
    if (tag === 1) send(`DR pri=0x${cur.add(2).readU64().toString(16)} dup=0x${cur.add(11).readU64().toString(16)}`);
  }});
  ```
- **Findings:**
  - At a world load (`16:36:42`) the engine materialises the cell's members **by KEY** through the
    factory (`MASS classId=0x984415e kLo=0xf31997e4 kHi=0x7`, `…:0xc`, `…:0xd`, …; the `Entity`
    class fired 3,699 times).
  - **None of our ids ever appeared** (`829b22e11`, `acb37db45`, `62ea6444c`, `4915f8ff` → 0).
  - The `DynamicReference` class never appears in `FUN_009f55c0`'s args because it is read by
    `FUN_00637f70` with `0xBB96607D`.
  - `0x5A8700` cannot be hooked (plugin **or** Frida); `0x455240` Frida cannot intercept.
  - ≤2 hooks are stable; the 6-hook set crashes the game at load.

---

## 5. The exact next experiments (ranked)

**A. Confirm whether our edited binding is even READ (decisive, cheap).**
Run Frida with **ONLY** the DR hook (`0x237F70`). Fast-travel / reload a Havana save. Look for
`primary=0x62ea6444c` (our Ah Tabai id from the P5c forge). If it appears → the loader *does* read
our edited binding → the failure is downstream (the spawner honouring `SpawnNPCParams`). If it does
not → our edit is in a record the loader never reads, and the whole approach must key off the
**member key**, not a record id.

**B. Find the courier's MEMBER KEY and check it against the captured load.**
From the P5c forge, decode `GEN_CityEvent_Courier_001`'s membership entry (its `[u32 keyLo][u32
keyHi]` at `+0x11 + idx*10`). Then grep the captured `MASS` log for that exact `(keyLo, keyHi)`.
If present → the record IS instantiated; the spawn is failing at the `SpawningSpecification`
level (compare a *filled* spawner the engine honours — e.g. the Revenge's). If absent → the loader
skips it and **the data route must edit the key'd records the loader does read**.

**C. Capture a live actor spawn through a SAFE single hook, then replay it.**
Hook **only** `FUN_0043a190` (`0x43A190`, attach) via Frida (one hook — stable). Walk Havana; log
`ECX`, the 3 args, and `[esp]` (return RVA). Then replay that exact call from Frida
(`NativeFunction(base.add(0x43A190), 'void', ['pointer','pointer','pointer','pointer'])`) on a
keypy press. This is the runtime "engine spawns an actor" path, and it bypasses the crashing
`0x5A8700`. If a replay renders, supplying an **Edward/assassin template** to the request is the
final step (which the mod15 data swap already proves is possible).

**D. The data route, done the right way (follow from A/B).**
Edit a record the loader demonstrably reads (key-based), not by id. The transform move is already
proven writable (P1); the binding is the DynamicReference sig `AF40169F0103` (primary sig+6, dup
sig+15).

**E. Escape hatch:** play the real **MP co-op (Wolfpack)** over Radmin — works today, wrong game.

---

## 6. Tools, forges, ids (all on disk)

- Forge pipeline (`bf-coop\tools\`): `forge_toc.py`, `anvil.py` (in `ac-rogue\`), `make_hv_place.py`,
  `make_hv_spawn.py` (P3, fabricated key — do not reuse), `make_hv_spawnp5.py` (P5, spawner fill),
  `make_hv_repurpose.py` (P4, real-id repurpose).
- Forges: pristine `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\DataPC_Havana.forge.pristine`;
  builds `D:\bf4_mod\DataPC_Havana_modP{4,5,5b,5c,5d}.forge`. **The live game forge currently holds
  P5c** (restore from `.pristine` to undo).
- Assassin `.EntityBuilder` ids: Ah Tabai `0x062EA6444C`, Adéwalé `0x048915F8FF`,
  Duncan Walpole `0x0751BAB7D4`, generic Assassin `0x07815F7672`, Edward
  `CHR_P_EdwardKenway_Default` `0x2C0A3FCE0`/`CHR_U_EdwardKenwayStandard` `0x99A958CF0`.
- Debugger: `bf-coop\tools\frida_*.py` + their logs.
- Decompile: `C:\Users\Administrator\.local\bin\gamedb.exe -r C:\Users\Administrator\bf4_re\sp_src`.

---

## 7. Honest odds

- Data route (A+B+D): **unknown → maybe.** The machinery is decoded and writable; the open question
  is purely which field the loader keys on — one debugger run answers it.
- Runtime route (C): **plausible** if a *single* attach hook is stable and a replay renders.
- The ghost body: **works today** (you dislike it).
- MP Wolfpack: **works today** (wrong game).

---

## 8. The 60-second recap

We decoded the whole spawn system but every *create-a-new-character* door is shut:
runtime creation (appearance-less), data placement (not materialised), live spawn hook (crashes),
MP infra (absent). The two **unfinished** doors are (1) the engine's **key-based** data placement
and (2) a **single-hook Frida replay** of the actor attach. The debugger harness is built and
working; the next session starts at §5-A with no re-derivation needed.

---

## 9. UPDATE � �5-A RESULT (2026-10-10, later): the loader DOES read our edit

Live Frida DR-only hook (single hook `FUN_00637f70` @ `0x237F70`), during a Havana load:

```
16:56:11 DR tag=1 pri=0x62ea6444c dup=0x62ea6444c      <- OUR EDITED Ah Tabai binding, READ
16:56:12 DR tag=1 pri=0x83f1052a1 dup=0x83f1052a1      (Anne Bonny quartermaster)
16:56:12 DR tag=1 pri=0x64aa82ab1 dup=0x64aa82ab1
16:56:14 DR tag=1 pri=0x7815f7672 dup=0x7815f7672      (generic Assassin)
16:56:15 DR tag=1 pri=0x7815f7672 dup=0x7815f7672
```
(`DR total=1032`, only ~4 non-null � the rest are null DR slots.)

**Conclusion:** the data edit IS consumed � the loader reads our Ah Tabai binding. The failure is
**downstream of the read**, and the prime suspect is the **host spawner trigger**: `GEN_CityEvent_
Courier_001` is an **event-gated city-event courier** and almost certainly never fires at the dock,
so the engine reads the binding but never spawns the NPC.

**Revised next experiment (this is task 1):** repoint a spawner that **fires reliably in free-roam**
(a guard patrol / dock worker / ambient NPC spawner � a `SpawningSpecification` that runs during
normal play, not an event) at **Ah Tabai** via the same `SpawnNPCParams ? DynamicReference` fill.
The loader already reads these bindings; if the spawner fires, he appears.

**State at compaction:** Frida single-hook = stable (the =2-hook rule holds; `0x5A8700` is
un-hookable by both frameworks). Game forge = P5c. Pristine backed up. `frida_dr_only.py` is the
working single-hook script.

---

## 10. UPDATE � P6 result: the spawner's character is chosen by a SELECTOR, not the DR

Deployed P6 (5 ambient dock spawners `Cell00435`/`00434` with their `SpawnNPCParams ? DynamicReference`
filled to Ah Tabai). Live DR hook during the load:

```
17:07:35 DR tag=1 pri=0x62ea6444c   (OUR Ah Tabai binding � read, x6)
17:07:35 DR tag=1 pri=0x7815f7672   (the engine's own pick: generic Assassin)
```

**Finding:** our bindings ARE read, but **no Ah Tabai appears** � because the scan showed *all 1573
spawners have a NULL character DR*; the actual NPC is chosen at **runtime by the sibling
`ProgressionCharacterSelector` (class `0x9F1F876B`)**. Filling the spawner's DR is read but
**overridden by the selector** (which is picking `CHR_G_M_Assassin` `0x7815F7672`).

**Corrected next experiment:** make the **`ProgressionCharacterSelector`** yield Ah Tabai (edit its
character list / entry), *or* bypass/zero it so the filled DR wins. Only then will a spawner produce
Ah Tabai. This is a small, targeted decode of one component class � much closer than any prior step.

**Everything else stands:** the loader materialises cell members by KEY; it reads our bindings; the
data route is alive and this is the last component between us and a spawned assassin.

---

## 11. Night #11 � runtime spawn via the engine's own path (verified RE, no guessing)

Methodology switched to **oracle-first** (`AI-AGENT-ORCHESTRATION.md`): every engine address/signature
verified byte-level against AC4BFSP.exe before use. Oracle: `bf-coop\tools\verify_rvas.py` (8/8 PASS).

### CRITICAL BUG FIXED � address convention
The plugin's spawn probes used **VAs where RVAs were required**. RVA = VA - 0x400000. Corrected:
`spawnreq 0x5A8700->0x1A8700`, `spawnenq 0x5A8A80->0x1A8A80`, `spawnenq7f 0x5A7F20->0x1A7F20`,
`attach 0x43A190->0x3A190`, `gfxattach 0x4A75B0->0x0A75B0`, `spawndrain 0x455240->0x55240`,
`k_handle_mgr_rva 0x0DD5FA0->0x49D5FA0`. The prior "0x5A8700 is un-hookable / crashes" was purely the
wrong address. Same class of error is the likeliest source of several earlier "dead ends" � re-check any
old conclusion that an engine site "can't be hooked".

### Spawn path decoded (all RVAs verified)
- `FUN_00a0bde0` (RVA 0x60BDE0) = `HandleManager::find-or-create(fileIdLo,fileIdHi,0)`; **__thiscall
  ECX = HandleManager**; returns a **HANDLE** `{obj@0, refcount@4, status@8, nameId@0xC}` in EAX;
  null sentinel obj `0x04DD5F8C`. HandleManager singleton is the fixed global **VA 0x04DD5FA0**.
- The DynamicReference reader `FUN_009f55c0` (RVA 0x5F55C0) calls it with the fixed ECX=0x4DD5FA0;
  id form = `[flag u8][u32 lo][u32 hi]`, id = `(hi<<32)|lo`. Assassin = `(0x815F7672, 7)`.
- `FUN_00527ba0` (RVA 0x127BA0) = `EntityBuilder::Instantiate(void** out)`, `__thiscall(ECX=builder)`;
  body `mov eax,[ecx]; mov edx,[eax+0xC]; call edx` = `builder->vtbl[3](0,0)` (slot3 = clone
  `FUN_00600CA0`), then sets flags, then `FUN_00522610`.
- `FUN_005a8a80` (RVA 0x1A8A80) = enqueue/register, `__thiscall(ECX = spawn mgr)` + 4 args
  `(world, instance, 0xFFFF, 1)` -> `FUN_005a7f20` (RVA 0x1A7F20).
- `FUN_0106ABF0` (RVA 0x106ABF0) = the domino op: gates on a world-ready bit, `Instantiate`, position
  (`FUN_00431490`), then `FUN_005a8a80(*[this+8], out, 0xFFFF, 1)`, then selector attach. This is the
  full "spawn a character" recipe.
- Class registry: vtable -> class descriptor (CRC32(name)). Confirmed: `0x1E57790`=**EntityBuilder**,
  `0x1E577E0`=**EntityGroupBuilder**, entity node vt `0x1E4CE90`. Names via CRC match.

### What we got working (live, in-game, no crash)
- Hotkey `]` -> `spawn_builder_spawn` runs, logs, SEH-guarded.
- **Captured the assassin's builder handle live** (hook inside FUN_00a0bde0 at RVA 0x60BE2A, when args =
  `(0x815F7672,7)`): `captured builder handle=0x3B703A68`. Works.
- Pre-call state + fault-EIP instrumentation added.

### The wall (localised, not guessed)
1. The captured file-id object is the **template** `EntityBuilder`; its member list `+0x60` (+count +0x66)
   is **NULL**, so `FUN_00527ba0` faults at `0x519E63` (`mov ecx,[ebx+esi*4]`, ebx=0; chain
   `527ba0 -> 522610 -> 520f80 -> 520020 -> 519e40`). The engine uses a **populated live** EntityBuilder.
2. The engine's live builder comes from the world: `world = FUN_0193D8F0(pawn)`, then
   `builder = Ref::get(*(u32*)(world+0xA48))` (fallback `+0xA44`). A global world ptr exists at
   **VA 0x04E2439C** (created by `FUN_0193D890`), but it reads **0 in free-roam** and the lazy create
   returned 0 � so we have not yet obtained a world in this state.
3. Even then, `world+0xA48` is the world's *current* builder � **not necessarily the assassin's**. The
   assassin's populated EntityBuilder is what the mission holds; the file-id resolve only yields the
   empty template.

### Next (in order)
1. Obtain a live **world** (global 0x4E2439C, or the plugin's existing AI-world object, or
   `FUN_0193D8F0(playerEntity)`), then read `+0xA48`.
2. Find where the **populated** assassin EntityBuilder comes from at the mission's create site
   (`FUN_010914B0 -> FUN_0106ABF0`), i.e. how the builder's `+0x60/+0x80/+0x84/+0x8C` get filled
   (`FUN_00527cc0`?) � OR capture a mission's live builder and cache that instance.
3. Then `FUN_0106ABF0(builder, transform, 1)` (or `Instantiate` + `FUN_005a8a80(*(u32*)(builder+8),�)`).
4. Instrument `out+0x5C/0xAC/0xB0` to test the appearance streaming as before.

### State
Plugin built `AC.BlackFlag.PatchFix.asi` (1,557,504 B, 2026-10-10 21:20). Forge = P12
(`DataPC_Havana.forge`, hash 9CD2B10A). Save snapshots in `D:\bf4_mod\_SAVESNAP_*`; the earlier
"save reset" was the AC4 **prologue-from-a-stale-profile** scare � all saves intact (folder `66088`,
+ `437` restored from backup). Config: `[Coop] SpawnBuilder=true`, `SpawnBuilderSource=live`.

---

## 12. DEFINITE ANSWER (night #11/12, deep RE) � can BF SP spawn a visible new character?

**No.** A new, visible, engine-owned character cannot be created at runtime in AC4 BF SP. Evidence, all byte-verified:

1. **Appearance is stream-only.** A character node renders only if its model/child list `node+0x60`
   (count `+0x66`) is populated, and the ONLY filler is `FUN_0070d3e0` (RVA 0x30D3E0), which reads a
   **streamed descriptor** (`ref+0x10` ids / `ref+0x16` count). Runtime factories (`EntityBuilder::
   Instantiate` 0x127BA0, `FUN_00a38120`, the actor factories) produce entities with an EMPTY list ->
   appearance-less shells. This is the wall behind every failed attempt.
2. **The debug/cheat spawn system is non-functional in SP.** The "Spawn Follow/Fight/Still/RedBall Dude"
   cheats post a `NavigationDudeEvent` (class 0x2A02EA8, type id `0x5B446C0C`) to the global deferred
   event queue (`Channel @ DAT_02abe8bc`, drainer `FUN_00455AC0`). The queue IS drained, the dispatcher
   `FUN_00796470` binary-searches the listener table for the type id -> **no listener exists**: the id
   `0x5B446C0C` occurs EXACTLY ONCE in the whole exe, inside its own class descriptor. The event is
   dropped silently (matches in-game: no body, no crash). "Spawn Ship Dude" posts `ShipInfoEvent`
   (class 0x299CFA0, size 0xdd0) to the same dead queue. The consumers were stripped from the SP build.
3. **The three "large actor factories" are event classes, not actors:** 0xdd0=`ShipInfoEvent`,
   0x170=`FightDamageEvent` (0x2A23C20), 0x160=`ShipDamageEvent` (0x28F1978).
4. **The player system supports >1 structurally** � player array `DAT_02ac16a0` (+count `DAT_02ac16a4`,
   active idx `DAT_02767724`), append `FUN_00557580` (0x157580), register-component `FUN_018317f0`
   (0x14317f0, vt 0x026FA968 slot[4]), session ctor `FUN_00565540` builds **10** player slots (0xC4
   stride). Live capture: PLAYER_APPEND fires at load, count briefly 2 then back to 1. But a 2nd player
   object still needs a fully rendered character (wall #1).
5. **Real humanoid class exists** � `Human` size 0xe30, ctor 0x1704890 (from the new `classinfo.txt`,
   all 1376 classes). Generic instantiate = `FUN_00a38120(ClassInfo,0)`. Still wall #1 for its model.

**Only rendered path:** the **loader** materialising cell entities. Crowd-life hosts take their model
from the crowd system (ignore character overrides); only **mission (domino) spawners** render a chosen
character, and they are mission-gated, not free-roam.

### Recommended completion (what IS achievable)
- **Co-op body = an existing, already-rendered NPC** (the plugin's body/hijack system), driven with the
  CORRECT render transform: `acc-coop/RE-NOTES.md �10` � the old avatar-hijack failed because it wrote
  `+0x800` (ghost-mode), not the component **interface id 0xD** `vfunc+0x18` (set world transform).
  A corrected hijack gives a properly-moving, rendered, animated body.
- **The look** = pick a donor / use the data-side skin pipeline (`BonusEntityBuilderSkin` setter
  `FUN_012b3d60` -> `builder+0x30`; `ActionSetPlayerEntityBuilder`) on an EXISTING entity, which the
  loader respects.

### Artifacts produced
`%TEMP%\opencode\classinfo.txt` (all 1376 classes: name/size/ctor/ClassInfo VA), `verify_rvas.py`
(oracle, 8/8), plus the RVA tables in this doc. Ghidra ACU (Unity) import is useless � ACU.exe is packed
(Ubisoft UBX); Unity RE needs a runtime dump (`bf-coop/tools/frida_dump_module.py`).

---

## 13. Render path CORRECTED + streamed-spawn RE (night #12/13)

**Correction to �12 (important):** `FUN_0070D3E0` is the **`FXInstance`** descriptor filler, NOT the
character appearance filler. �12's *conclusion* stands (appearance comes from a world/loader-held
template) but the named function was wrong.

### The real visibility model (verified by disasm)
- `node+0x60/+0x66` = the node's **`Visual` child list**; appended by **`Entity::addVisual(ref)` =
  `FUN_00528300`, Entity vtable slot `+0x70`** (also reached as `[vt+0x1C]` in some tables � the table is
  34 slots, not 6; `+0x1C` is the child-release path). `addVisual` type-checks `ref` (must be class
  `GraphicObject`, ClassInfo `0x27E5D10`), builds a 0x24 `Visual`, binds the ref, then `Node::addChild`
  (`FUN_00527CC0`).
- `node+0x5C` = the **scene link**; `Node::addChild` registers the child with the scene only when it is set.
- `node+0xB0` = the **graphics/anim interface pointer**: the per-frame pass reads a render record via
  `FUN_00423260` (0x23260) whose record is dispatcher-consumed (`FUN_008ECC20`, table `DAT_04dcf1a0`,
  kind = `*(*(node+0xB0)+0x24)&0xf`). A clone/factory node has `+0xB0 == 0` ? no record ? invisible.
- `node+0xAC` is **NOT** a graphic pointer � `+0xA8/+0xAC` are one 64-bit flag word (`FUN_0052CEF0`).
  �12's "clone fAC==0 ? no graphic" was a **red herring**.
- `Entity::clone` (`FUN_0052A980`) copies `+0x50,+0x60/+0x66,+0x70,+0x78,+0x7C,+0x9C,+0xA0` � **not**
  `+0x5C` (scene) and **not** `+0xB0` (graphic iface). Those two are the blockers.
- A `GraphicObject` ref **is plugin-obtainable** (HandleManager resolve `FUN_00A0BDE0/00A0BE50`, or copy a
  live entity's `Visual` handle), and `addVisual` is a **plain callable**.
? The minimal render bind = copy `src+0x5C` to the clone, `Entity::addVisual(clone, <source's ref>)`, and
bind `+0xB0` (borrow the source's record ptr + its `+0xB4` version / `+0xB8` index). Implemented in the
`CloneBody` path (one-shot, SEH + `readable`-guarded) � **live verdict pending**.

### Streamed-spawn RE answers
1. **SpawningManager workers** (`FUN_00455240`/`FUN_00455310`): the per-request call at vtable `+0x70` is
   **`Entity::addVisual`** itself; failure falls to `FUN_0044cf70` (`+0x6C`/`+0x74`). The concrete request
   class is still unnamed (its vtable is a sub-object vtable shifted by `+0x1C`). Note: `FUN_005a8a60` is
   the **event-post** wrapper, not a spawn.
2. **`PlayerSpawnActivatorComponent`** (ctor `FUN_005d8780` 0x1d8780; `FUN_005d4e20` 0x5d4e20) = an
   **activation/UI-state** fold (6 statements, touches `+0x8fc`, `FUN_007346a0`, `FUN_00739f30`,
   `FUN_0073c0f0`), **not** a spawner � hard negative. It is the AC1 `PlayerSpawner` analogue in name only.
3. **`FUN_004b7c70` = the renderable-body builder**: alloc 0x100 `Entity` (`FUN_0052A4A0`), then for each
   template in `owner[+0x3c]?+0x14` (u16 count `+0x1a`): `element->vtbl[+0xC]` clone + `FUN_00527CC0`.
   Single caller `FUN_004c58b0` ? `FUN_004a75b0` ? `FUN_004c2d10` ? `FUN_005a8a80(node+0x5C, body, �)`.
   **Who populates `[+0x3c]+0x14` is still untraced** � that is the injection point for "engine spawns a
   rendered character".
4. **`SpawnCharacterParams`** (size 0xe4, ctor **`FUN_0189DE50`** � not 0x149DE50) is a `SpawnNPCParams`
   subclass and embeds a **`ProgressionCharacterSelector`** sub-descriptor (`0x9F1F876B`) � independent
   confirmation of the �10 "selector chooses the character" finding.

### Class-name oracle
New reliable method: for each ClassInfo ctor, find the `mov [reg], imm32` vtable store and match the
immediate to the vtable ? name (1547 vtables mapped). Confirmed: `0x01E4A278`=SpawningSpecification,
`0x01E4CE90`=Entity, `0x01E609E8`=Spawner, `0x026FD4F0`=SpawnCharacterParams, `0x01E41E58`=SkeletonComponent.

### Next
- Trace the writer of `owner[+0x3c]?+0x14` (the template array) � the injection point.
- Live-verify the `CloneBody` render bind (copy `+0x5C`, `addVisual`, borrow `+0xB0`): if it draws, the
  second character is a **real Edward**.

---

## 14. Streamed-spawn RE, final answers (night #13)

- **Q3 (the "[owner+0x3c]+0x14 template array" route) is a DEAD END � it is the destruction/debris
  builder, not a character spawner.** Owner of `FUN_004b7c70` is an anonymous 0x70-byte helper
  (vt `0x1E46C60`, ctor `FUN_0049E7E0`); `owner[+0x3c]` = a **`DestructionComponent`** (vt `0x1E6F208`);
  its `+0x14` array = a **streamed `Component`/`Visual` list** populated ONLY by the stream reader
  `FUN_007b8770` � **no runtime writer exists** (only writer site in the whole decompile). Not injectable.
  The built body is debris enqueued to the spawn manager, not a driven humanoid.
- **Q4 � the character reference is `SpawnCharacterParams+0xa0`** (ManagedObject handle, class hash
  `0x406089a4`; resolved by `FUN_009f55c0` ? `FUN_00A0BDE0` find-or-create). `+0xac` = the embedded
  `ProgressionCharacterSelector` (`0x9F1F876B`) that selects which progression character. Ctor is
  **`FUN_0189DE50`** (a prior "0x149DE50" was the VA/RVA-class error). File-read slots:
  `+0x98,+0xa0,+0xa4,+0xac,+0xfc`; runtime-only (ctor-zeroed): `+0xc4,+0xcc,+0xd4,+0xdc`.
  `0x9F1640AF` (DynamicReference) belongs to the derived `SpawnEntityParams`, not this class.
  The ClassInfo `+0x4C/+0x50` pair (`FUN_014e52f0`/`FUN_00a27040`) are generic reflection thunks, not
  per-field readers.

### Net state of the "engine spawns a rendered character" question
There is **no freely-callable spawn** that both (a) names a chosen character *and* (b) binds a streamed
appearance, in BF SP. Character bodies come from the **loader** (crowd/mission data) or the **mission
domino op** (`FUN_0106ABF0`, requires a populated builder). Everything else yields
appearance-less shells. The routes tried and closed: data spawner edits (�12), the debug dudes (�12),
raw factories, the memory clone (�13), and now the destruction/debris template list (�14).

### Live bets currently in the build
- `CloneBody` render bind (�13): clone the player node, copy `+0x5C` (scene), `Entity::addVisual` with
  the source's `Visual` ref, borrow `+0xB0`. **Unverified live** � this is the one open shot at a real
  Edward body. Test: `[Coop] CloneBody=true` + `SoloMirror`, load in, read
  `CloneBody: bind scene �` / `addVisual ref=� ok=�` / `+B0 route=copy � fAC/fB0`.

---

## 15. RESOLVED � the working spawn route (credit: Kamzik123/AC4Coop)

**The spawn is possible and now implemented.** Method from **`Kamzik123/AC4Coop`**
(https://github.com/Kamzik123/AC4Coop � the AnvilToolkit author's PC co-op mod). All credit to him;
our �12��14 "cannot spawn" conclusion was wrong (it was the naive routes that fail, not the engine).

### The route (verified + running on our build)
```
world  = GetCurrentWorld()                         // cdecl  RVA 0x14D4D0   (VA 0x0054D4D0)
player = world->GetPlayer()                        // thiscall RVA 0x30E810  (VA 0x0070E810)
selector  = *(void**)0x04DEEF90                    // PlayerProgression cached RowSelector
builderHC = *(void**)0x04DEEF94                    // cached EntityBuilder HandleContainer
builder   = handleDeref(builderHC)                 // + if released, reload by builderHC->m_ObjectID
DuplicationManager::Begin(1,0)  // cdecl RVA 0x62D5A0 (VA 0x00A2D5A0)
dupSel = ((RowSelector*)selector)->Duplicate(0,0)  // RVA 0x3A3BD0 (VA 0x007A3BD0)
DuplicationManager::End()       // cdecl RVA 0x62F320 (VA 0x00A2F320)  � must run even on fault
rc = ((EntityBuilder*)builder)->BuildEntityWithSelector(&entity, dupSel)  // thiscall RVA 0x1FAC00 (VA 0x005FAC00)
g_blockReg = entity;  world->AddEntity(entity)     // thiscall RVA 0x30E860 (VA 0x0070E860)
// pad: hook PlayerPadManager::GetUnusedPadID (RVA 0x344CF0) -> force an empty pad while g_blockReg
```
- The **populated builder is the PLAYER'S CACHED BUILDER** � the thing �12��14 never found. `PlayerProgression`
  caches the RowSelector + builder handle when the player spawns. If the builder object is released,
  reload it by id via `HandleManager::CreateReference` (RVA 0x60BE50) + `LoadingThread::AddLoadTask_Callback`
  (RVA 0x62A6C0) + `GetWaitTasks` (RVA 0x6278F0).
- The **`GetUnusedPadID` hook** is the friend's "patch BhvAssassin / don't enroll the 2nd player, or you
  lose inventory" fix: force the puppet onto an empty pad slot so it doesn't steal the real player's pad+gamer.

### Verified in game (2026-10-11, our build)
`SpawnBody: builderID=0x2C0A3FCE0` (Edward) ? `rc=0 entity=0x46F18070 added=1` ? `pad forced to empty
slot 1 (player pad kept)` ? `entity adopted as the driven body` ? **a second rendered Edward on the
Havana dock** (`bf-coop/dist/spawnbody-v1/EVIDENCE-two-edwards.png`).

### What our own RE still contributes (independent of the spawn)
The class registry (1376 classes + vtable?name resolver), the appearance/render model
(`Entity::addVisual` RVA 0x128300, the `+0xB0` render record, why a memory clone is graphic-less),
the spawner/data-format / event / debug-cheat dead ends, the byte-level RVA oracle, and the KB note.

### Note on AC4Coop's addresses
AC4Coop's literals are **VAs** (`Hook::CallCdeclMethod` calls the absolute address), so the true RVAs
are `VA - 0x400000`. Our `tools/verify_rvas.py` byte-verified all 16 spawn addresses against this exe.
