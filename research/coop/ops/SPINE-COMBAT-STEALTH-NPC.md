# Combat / stealth / NPC — what the spine holds now (2026-11-08)

Written after registering the load-bearing functions of these three areas as spine units. Every row
below has a receipt; **none is a match** — the byte arm needs `cl 16.00.40219.01`, which is not
installed. Arm is `probe`, verdict `UNVERIFIED-EVIDENCE`, and `tools\decomp.py check` re-derives all
18 receipts from the pinned exe.

## Units added in this pass (12)

| VA | unit | area | what the receipt now pins |
|---|---|---|---|
| `0x01371140` | `GetService_CSrvNPCHealth` | combat | service lookup by class CRC `1475276487`, cached at `this+0x58`, walking `this[3]+0x70` / u16 count at `+0x76`; null when absent |
| `0x017106C0` | `DamageFilter` | combat | requires `(w&7)==2 && (w&0x1F8)==152` — **role 19 = Animal** — then switches on event kinds `{3,6,14}`/`{5,14,23,25,26}` and calls the death tick |
| `0x018B9EA0` | `DamageAmountCompute` | combat | resolves the per-attack damage fn from `dword_4E20544[+0x35]` through `(*(this+0x20)->vtbl+0x30)+4*i`; returns 3 when any link is null |
| `0x01A90920` | `DeathStateMachineTick` | combat | stack context + `sub_9F6260` loop, handler at `v4[0x30](v4[0x28])`, **2 = continue, 3 = stop** |
| `0x0066F630` | `ObserverListInsert` | stealth | list at `this+8`, u16 count `+0xE`, capacity `(this+0xC)&0x3FFF`, growth `sub_A09AB0(4-byte)`; notifies entries via `vtbl+0x54`, then `sub_45BED0` / `vtbl+0x48` |
| `0x00657BE0` | `FrameObserverPhase1` | stealth | phase 1 of 5: blind dispatch of `vtbl+0x3C` over every non-null entry — no type test |
| `0x006F5F70` | `GetEntityAI` | stealth/AI | `e ? *(*(e+0xE8)+0x1C) : 0` — **no fallback**: if `+0xE8` is clear the caller gets null |
| `0x009F0B50` | `GetObjectID` | identity | one-line wrapper: `sub_A200D0(this,0,1)`, `__int64` return (the EDX:EAX claim is now in the signature) |
| `0x00744CF0` | `GetUnusedPadID` | identity | returns 1 with the slot written to `*a2`, or **0 with `*a2` untouched** |
| `0x0079B8D0` | `SpawningRequestSpawn` | npc-spawn | predicate-gated; sets `+0x24=1,+0x20=1,+0x28=0,+0x2C=0`, `sub_48A390`, `vtbl+0xC`, `vtbl+0x88` |
| `0x005FD520` | `RowSelectorFactoryStage2` | npc-spawn | `sub_5FAC60` → `vtbl+0xC(0,0)` → `sub_526590` → `sub_A2E820`; returns the instance |
| `0x00A0BDE0` | `HandleManagerFindOrCreate` | identity | `(lo,hi)` → lock `+0x7C`, `sub_A0BBF0`, refcount++; `(0,0)` → **returns `&dword_4DD5F8C`, a singleton, not null** |

Already present from the earlier pass: `0x005FAC00`, `0x0054EC00`, `0x005FD730`, `0x00679220`,
`0x0073B4B0`, `0x019FB4C0`. Total 18 receipts.

## Three things these receipts already change

1. **`0x017106C0` is the animal path, not a generic damage filter.** `152 = 19 << 3`, and 19 is
   `EntityDescriptorNPC_Animal`. Reusing it for human NPCs filters on the wrong role. This is exactly
   the class of error that killed enemy sync before (`kind == 3`).
2. **`0x00A0BDE0`'s zero branch returns a singleton.** Code that treats "no handle" as `nullptr`
   misses every unregistered object; it must compare against `&dword_4DD5F8C`.
3. **`0x006F5F70` cannot fall back.** If `+0xE8` is cleared, `GetEntityAI` returns 0 and every write
   through it is silently skipped — the "host death is blind on the guest" suspicion now has a body.

## What the spine can work on next, and what it cannot

**Has a decompiled body (ready to register):** `0x00528200` (SetGlobalMatrixInternal), `0x0070E810` /
`0x0070E860` (World::GetPlayer / AddEntity), `0x006817C0`-family hosts of the deref sites (`0x00679750`,
`0x00681980`), `0x00733FB0`, `0x004054D0`, `0x00527BA0` (Instantiate), `0x0106ABF0` (domino spawn op),
`0x006608A0` / `0x006609A0` (strong-handle register/unregister), `0x01406C70` (name table),
`0x01978B50` (CrowdHerder update), `0x00504F60` / `0x005200C0` (component add/lookup — already seeded
units, still `unknown`).

**Cannot have a body, by construction:** interior patch addresses. The dump is keyed by function entry,
so `0x6797D6`, `0x6797E4`, `0x681AE7`, `0x681B61`, `0x681B23`, `0x681B49`, `0x6817FA`, `0x681817`,
`0x16FAACD`, `0x4065A0`, `0x7C9CAC`, `0x7C809C`, `0x7C85C5` must be registered against their **host**
function and cited as offsets inside it. Registering them as units would create a receipt nobody can
re-derive.

## Contradictions to settle before any of this becomes code

- **`+0x660`** has three incompatible meanings in the project (FocusFlags bitmask / pointer / "not a
  flags word" — the last is VERIFIED-BINARY in CLAIMS C20). The spine must not register it as
  FocusFlags; the name is still unearned.
- **`SpawningRequest::Spawn`** has two addresses in the docs (`0x39B8D0` RVA per HOOK-TABLE vs
  `0x5A8700` per SPAWN-RETHINK §11). The receipt above proves the *body at 0x79B8D0*, not the name.
- **`0x027106A8`** is both `WeaponComponent` vtable (COMBAT-RE §6) and an AI discriminator (C9). One of
  the two attributions is wrong and `phase1.cpp` relies on the second.
- **HOOK-TABLE arithmetic**: 21 rows, 3 proposed, but the summary says 17 implemented / 8 migrated.

## Second batch (8) — geometry, world, spawn plumbing

| VA | unit | what the receipt pins |
|---|---|---|
| `0x00528200` | `SetGlobalMatrixInternal` | `sub_63C2D0(matrix, updatePhysics)`, dirty `0x20000` at `+0x50`, `sub_520F80(+0xE1)`→`sub_423470`, `vtbl+0x80(this,flag)`, and **only when the flag is set** the child walk `sub_5269A0/sub_526A60` calling `vtbl+0xBC(child, this+0x10)` |
| `0x0070E810` | `WorldGetPlayer` | `sub_736540(*(*(world+0x7F8)+4))` — three reads, no local null checks |
| `0x0070E860` | `WorldAddEntity` | `sub_5A8A80(world,e,0xFFFF,0)` — the same call the domino op makes with flag **1** |
| `0x00733FB0` | `NullReturnSubject` | state at `+0xD4`: 4 → this, 5 → `sub_E10E50(*(this+0x230))` else `sub_4956E0`, anything else → 0 |
| `0x00527BA0` | `EntityBuilderInstantiate` | `vtbl+0xC(this,0,0)`, flags `4|8|0x800000` at `+0x50`, scale from `+0x728` (default 1.0) **squared** into `sub_522610` |
| `0x0106ABF0` | `DominoSpawnOp` | instantiate → `sub_431490` place → `sub_5A8A80(...,0xFFFF,1)` → `sub_5200C0` component → `sub_105AE30` attach, **skipped when the caller's handle is `&dword_4DD5F8C`** |
| `0x006608A0` | `StrongHandleRegister` | gate `*(obj+0x880) <= 1`; list at `this+8` (u16 `+0xE`); notify `vtbl+0x54` |
| `0x006609A0` | `StrongHandleUnregister` | array at `this+0x18` (u16 `+0x1E`), `sub_11B44C0(index)`; notify `vtbl+0x58` |

**26 receipts, 0 failing.** The two arrays being different (`+8` vs `+0x18`) is why register and unregister are
not symmetric — a caller that only implements register leaks the handle.

## Contradictions resolved (2026-11-08)

Recorded in `audit/ledger/contradictions.jsonl` as X-11 … X-14; `STATUS.md` shows them **resolved**.

| id | what was contradictory | resolution and evidence |
|---|---|---|
| X-11 | `+0x660`: "bitmask" vs "pointer" | **neither.** `.text` scan for every `test`/`and`/`or`/`xor` with disp `0x660` → **0 hits**; the decompiler renders `+0x660` in **0** of 128,340 bodies. Nothing reads it as a field. `FocusFlags`' offset stays unlocated |
| X-12 | `SpawningRequest::Spawn` at `0x39B8D0` vs `0x5A8700` | **two different real functions.** `0x79B8D0` prologue `56 8B F1 8B 06` matches the hook; `0x5A8700` is a 325-byte 64-byte-record queue insert. Address right, **name unearned** |
| X-13 | `0x027106A8`: `WeaponComponent` vtable vs AI discriminator | **component vtable.** `19E16E0` installs `&off_27106A8` in a destructor releasing handle refcounts at `+0x40..+0x50` + `sub_6F8E80(+0x60)`. The `phase1.cpp` discriminator therefore measures **component attachment**, not AI. Class name still unproven |
| X-14 | HOOK-TABLE "17 implemented, 3 proposed" | **21 rows, 3 proposed → 18 implemented**, 8 migrated / 13 not. Summary corrected |

## How to add the next one

```
py tools\decomp.py add    <VA> <size> <Name>
py tools\decomp.py claim  <VA> --owner <seat>
py tools\decomp.py submit <VA> C:\Users\Administrator\ac4-decomp\<VA>.c --evidence decomp\evidence\<VA8>.txt
py tools\decomp.py check
```

Candidates, evidence and receipts are versioned (`.gitattributes` keeps them byte-exact, because the
receipts hash those bytes). Objects stay ignored until the pinned compiler exists.
