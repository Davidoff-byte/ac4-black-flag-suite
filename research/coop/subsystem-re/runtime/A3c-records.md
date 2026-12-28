# A3c — the 13 Universe records, named; and where an entity is actually ticked

**Status:** RESOLVED for the container's ownership (13/13) and for the entity path.
**7 of 13** record handlers recovered with instruction-level proof; the other **6 have no
writer anywhere in the image** (4 independent scans + corpus) — reported as
`ABSENT FROM CORPUS`, with the live probe that settles them (§6).

Everything below is disassembly-derived. Verifier: `runtime/a3c_verify.py` (exit 0).

```
py bf-coop\subsystem-re\runtime\a3c_verify.py
```

---

## 0. One correction to A3b that changes how the handlers are read

A3b called `record+8` the "flags" dword. It is **`{owner self-pointer | 2 flag bits}`**.
Every ctor that fills a record does:

```
0061C78D  mov  ecx,[ebp-8]      ; uninitialised temp
0061C790  and  ecx,3            ; keep 2 low bits
0061C793  or   ecx,esi          ; OR in `this`
0061C7C1  mov  [ebp-8],ecx
0061C7CB  movq xmm0,[ebp-8]
0061C7D0  movq [eax+8],xmm0     ; record+8 = this|bits , record+0xC = 0x011A3180
```

and the dispatcher then does `mov edx,[e+8]; and edx,0xFFFFFFFC; push edx; ... call [e+0xC]`,
while the thunk `0x011A3180` is
`mov eax,[ebp+8]; mov ecx,[ebp+0xC]; mov edx,[eax]; jmp edx` — i.e. the handler is entered with
**`ecx` = owner object (low 2 bits cleared), `[esp+4]` = the record pointer**. So every handler is
an ordinary **member function of the owning subsystem**, not a `(record*)` callback. This is what
makes handler `0x01712240` (`mov eax,[ecx]; jmp [eax+0x5C]`) meaningful at all.

**Consequence for A3b §4:** membership is still ctor-time and component-granular, but the record is
a *self-delegate*, so "which record is the entity tick" = "which subsystem's per-frame step is it".

---

## 1. The 13 append sites, re-derived (oracle: 13 of 13)

Independent scan (function-aligned, `call 0x65C570` preceded by `mov ecx,[0x2ac1f70]`): **13 sites**,
offsets identical to `data/a3b_elements.tsv`:

`0x0C 0x10 0x14 0x18 0x3C 0x70 0x90 0x124 0x22C 0x58C 0x980 0xBA8 0xD80`

**One row of A3b is a boundary artefact.** `0x017CC7F0` is a 7-byte ctor stub
(`mov [ecx],0x26F6628; jmp 0x6C6CB0`); the real append for offset `0x18` is the separate
7-instruction helper **`0x017CC870`** (`add ecx,0x18; push ecx; mov ecx,[0x2ac1f70]; call 0x65C570;
ret 4`), with find twin `0x017CC890`. The owning class's ctor is **`0x017CC7D0`**
(`call 0x6C80D0; mov [esi],0x26F6628; mov word [esi+0x20],0`) — note `+0x20` is `record+8`,
i.e. the ctor zeroes the flags half of the record.

## 2. Owner attribution (oracle: 13 of 13)

Method: each registerer appears **exactly once** in `.rdata` (12/13) as **vtable slot 14**, the
constructor slot of a standard AC4 vtable (slot 0 dtor, 1 `0x009F0AB0`, 4/6/8..13 shared stubs).
Cross-check: `id_names.tsv` class-record `size >= record_offset + 0x10` (9/9 named classes pass;
the two candidates that failed the size test — `CheatManagerDLCAddon` 0x14, `GcLConcreteMilitaryTrap`
0x60 — are **rejected**, which is how the two unnamed heads were found).

| offset | registerer | vtable | class | class id | rec size check |
|---|---|---|---|---|---|
| `0x0C` | `0x0134D1F0` | `0x026B6058` | **unnamed head** | – | – |
| `0x10` | `0x017C47C0` | `0x026F4F20` | `AssassinSoundManager` | `9432706E` | 0x800 |
| `0x14` | `0x012B4520` | `0x026AF6B0` | `SoundAmbiencePlayer` | `0750F4EA` | 0x64 |
| `0x18` | `0x017CC870` | `0x026F6628` | **unnamed head** (ctor `0x017CC7D0`) | – | – |
| `0x3C` | `0x0100E9B0` | `0x0268CE38` | `PlayModeComponentManager` | `11055335` | 0x4C |
| `0x70` | `0x006E7480` | `0x01E648F8` | `LoadingScreenComponent` | `4F2559FF` | 0xA0 |
| `0x90` | `0x010C3E40` | `0x026954C8` | `FightClubManager` | `3BCA6981` | 0xA0 |
| `0x124` | `0x0061C740` | `0x01E58B98` | `WhiteRoomManager` | `DC648C1F` | 0x168 |
| `0x22C` | `0x01526400` | `0x026D1420` | `GameStatsManager` | `F05C4CDC` | 0x550 |
| `0x58C` | `0x01802040` | `0x026F96A4` | **unnamed head** | – | – |
| `0x980` | `0x014F7770` | `0x026CE5B0` | **unnamed head** (base ctor `0x014F7730`) | – | – |
| `0xBA8` | `0x01034AC0` | `0x0268D2E8` | `MenuManager` | `99712CA9` | 0xC50 |
| `0xD80` | `0x01A5B0B0` | `0x02717300` | `FleetManager` | `5F90876E` | 0xD90 = 0xD80+0x10 |

The four unnamed heads (`0x026B6058`, `0x026F6628`, `0x026F96A4`, `0x026CE5B0`) are **ABSENT FROM
CORPUS** as named classes: they appear in `vt_slots.tsv`/`other.vtables.tsv` zero times, and
`id_names.tsv` has no record whose factory or name maps to them. Their vtables are still fully
recovered by immediate-install sites (`0x0137AF6C`, `0x017CC7DA`, `0x014F7741`, …), so they can be
identified again at runtime by `[obj] == head`.

## 3. The seven handlers, and what each one walks

| handler | owner | one-line body |
|---|---|---|
| `0x0061A3A0` | WhiteRoomManager | releases a shared asset handle at `this+0x164` (sentinel `0x4DD5F8C`, `lock xadd` refcount, `0xA094D0` free). **No loop.** |
| `0x006E3BA0` | LoadingScreenComponent | game-state gate (`[esi+0xC]`, `0xA26F70`, `0x7190D0`), then fires the delegate pair at `[esi+0x38]/[esi+0x3C]` and notifies `[0x2ABE524]->vtbl+0x58`. **No loop.** |
| `0x01712240` | PlayModeComponentManager | pure virtual forwarder `mov eax,[ecx]; jmp [eax+0x5C]` → slot 23 = `0x01037000`. |
| `0x01712240` | FightClubManager | same forwarder → slot 23 = `0x010D7080`: switch on `[esi+0x8C]`, walks handle `[esi+0x10]`→`[+0x50]`, `0x70E810`/`0x6F5F70`/`0x19DB9B0`, resets `[esi+0x8C]`. |
| `0x01712240` | MenuManager | same forwarder → slot 23 = `0x01030E70`: menu/UI update, event cursor `+0xC10..+0xC28`, `0x1018DB0`, `0x13481C0`. |
| `0x0151F2C0` | GameStatsManager | stat flush: gate `+0x438`, compares timestamp pair `+0x428/+0x42C` vs `+0x430/+0x434`, builds two values with `0x151D200`, calls `0x14F7400`, posts via `[0x2AC40F0]->vtbl+0x14`. |
| `0x014E56F0` | head `0x026CE5B0` | `add ecx,0x10; jmp 0x17E0680` → scope-lock construct (`0xA00CB0`) then a **drain loop**: `while (0x9F6260(lock)) { r = call [ebp-0x10]; if (r != 2) break; }`. |

**Only one handler reaches a container loop, and it is not entities:**

```
01037016  movzx eax, word ptr [esi + 0xE]      ; PlayModeComponentManager count  (u16)
01037031  mov  ecx, dword ptr [esi + 8]        ; base
01037037  mov  ebx, dword ptr [ecx + eax*4]    ; elem = 4-byte pointer, stride 4
0103703D  call 0x10345F0                       ; is-done?
0103704F  call 0xA04C80                        ; RemoveAt(index)
01037057  mov  eax, dword ptr [ebx]            ; elem->vtable
01037061  call dword ptr [eax + 0xB0]          ; elem virtual
```

Element type = **pointer to a vtable object** (play-mode component), list = `PlayModeComponentManager+0x08`
(count `+0x0E`) with a second list at `+0x14` (`&0x3fff` cap, `+0x16` count — the same header shape
as Universe). This is the falsifier case for "handler iterates entities": it walks a **subsystem
component array**, not the Universe entity list.

## 4. Verdict — no record is the entity/NPC tick

**0 of 7 handlers iterate entities/NPCs.** The 13 records are 13 subsystem "component step"
callbacks (per-frame, frame task #8). They are not an entity list and do not contain one.

## 5. Where the entity actually lives — Universe #1 (#0x08) and #3 (#0x18)

`Universe` has three headers (`+0x08`, `+0x10`, `+0x18`; each `{base dword, cap u16 &0x3FFF, count u16}`).
A3b only analysed `+0x10`. The other two are the entity machinery:

**Universe+0x18 = registered-object (entity) list**, count u16 at `+0x1E`. Elements are 4-byte
pointers to **weak handles** `{ptr@0, refcount@4, tag@8}`, created by pool allocator
`0x00A0BDE0` (pool `0x4DD5FA0`).

* add: **`FUN_006608A0`** — gates on `[obj+0x880] ∈ {0,1}`, makes a weak handle, appends it to
  `Universe+0x18` (`lea ecx,[edi+0x18]` at `0x006608DE` / `0x0066092D`), then broadcasts
  `obj` to **every** `Universe+0x08` element via `vtbl+0x54`.
  Callers in `.text`: **1** (`0x0072262C`).
* remove: **`FUN_006609A0`** — finds the handle for the argument in `+0x18` (count `+0x1E`),
  `0x11B44C0` RemoveAt, then broadcasts via `vtbl+0x58`. Callers: **1** (`0x007184B7`).

**Universe+0x08 = observer/manager list**, count u16 at `+0x0E`, stride 4, elements are the same
weak handles. Five per-frame broadcasters, each `movzx eax,word[ecx+0xE]; mov esi,[ecx+8];
lea edi,[esi+eax*4]; ... add esi,4; cmp esi,edi; jne` and each `and`-tests liveness
(`mov eax,[ecx+8]; sar eax,0x1F; and eax,[ecx]`) before dispatching:

| fn | slot |
|---|---|
| `0x00657BE0` | `vtbl+0x3C` |
| `0x00657C10` | `vtbl+0x40` |
| `0x00657C40` | `vtbl+0x44` |
| `0x00657C70` | `vtbl+0x48` |
| `0x00657CA0` | `vtbl+0x4C` |

(plus `vtbl+0x54` on entity-add and `vtbl+0x58` on entity-remove). None of the 13 handlers is one of
these five, and none of the 13 owners is required to be in `+0x08`.

### Where a runtime-spawned entity must be registered

1. **Be a real object with `[obj+0x880] ∈ {0,1}`** (the add gate) and a vtable.
2. **`mov ecx,[0x02AC1F70]; push obj; call 0x006608A0`** → a weak handle is appended to
   `Universe+0x18` (count `+0x1E` bumps) and every `+0x08` observer gets `obj` through `vtbl+0x54`.
   Removal is `0x006609A0`. Do **not** append to `+0x10` — that vector is the 13 component steps.
3. To be *ticked per frame*, the object (or the manager that caches it from the `+0x54`
   notification) must be an element of `Universe+0x08`, i.e. receive the five phase calls
   `+0x3C/+0x40/+0x44/+0x48/+0x4C`. That is the natural place to add a mod's own puppet ticker:
   the append is a weak-handle AddUnique on the `+0x08` header, element = handle from `0x00A0BDE0`.

## 6. The six records with no handler — ABSENT FROM CORPUS (probe required)

`+0x0C` (`0x0134D1F0`), `+0x10` (`0x017C47C0`), `+0x14` (`0x012B4520`), `+0x18` (`0x017CC870`),
`+0x58C` (`0x01802040`), `+0xD80` (`0x01A5B0B0`) **append a record they never write**. Four
independent scans say no code writes those 16 bytes:

| scan | result |
|---|---|
| `C7 /0 [reg+disp32], imm32` over all `.text` | 0 immediate **code** pointers at any of the six offsets |
| `89 /r [reg+disp32], reg` over all `.text` | only generic array-helper hits (`0x00A2D…`, `0x00A42…`), none in a class method |
| `8D /r [reg+disp32]` (lea) over all `.text` | only the ctor's own append argument (`+0x58C`: 2 sites, `+0xD80`: 3 sites) |
| corpus `CONCAT44(FUN_011a3180, …)` at those offsets | **0** (232 delegate inits exist corpus-wide, none at these offsets) |

Corroboration: the two cases where a base ctor *does* know the record, it **zeroes** it
(`0x014F7730`: `movq [esi+0x980],xmm0` + two zero dwords) and a second ctor fills it
(`0x014F7770`). For `FleetManager` there is no such pair — `0x01A5B0B0` is slot 14 of its vtable,
has **0 direct callers** (raw `E8` scan), and its class record size `0xD90` is exactly
`0xD80+0x10`, so the record is the object's last member and stays zero.

That matters: by the dispatcher's code (`0x00651050..0x00651061`) a zero record would `call 0`.
So either those six subsystems are never constructed in the SP build, or the record is patched at
load/serialise time (one candidate: `0x010D1406`, which passes `&obj+0xD80` and `&obj+0xD70` into
`0x16EC080`).

**Falsifier (live, 3 minutes):** breakpoint on `0x0065C570` with `ecx == [0x02AC1F70]`, log
`*(u32*)record`, `*(u32*)(record+0xC)` after the call. If those six are ever non-zero, my "no
writer" result is wrong and the value at `record+0` is the handler to decompile. If they are zero
when the count reaches 13, the six are dead entries and the `+0x10` vector has only 7 live ones.

## 7. Files

* `data/a3c_records.tsv` — 13 rows: offset, owner_class, handler_va, iterates, list_offset, notes,
  registerer, vtable, class id.
* `data/a3c_sites.tsv` — the independent append-site re-derivation.
* `data/a3c_init_trace.txt`, `data/a3c_handlers.txt`, `data/a3c_follow.txt` — raw dumps cited above.
* Scripts: `a3c_lib.py`, `a3c_sites.py`, `a3c_owner2.py`, `a3c_owner3.py`, `a3c_resolve4.py`,
  `a3c_records_init.py`, `a3c_rawwrites.py`, `a3c_rawreg.py`, `a3c_leascan.py`, `a3c_templates.py`,
  `a3c_vec1.py`, `a3c_vec3_readers.py`, `a3c_handlers.py`, `a3c_follow.py`, `a3c_verify.py`.

## Method / oracle

```
py bf-coop\subsystem-re\runtime\a3c_verify.py     # exit 0
```

| oracle | value |
|---|---|
| append sites re-derived | **13 of 13**, offsets match A3b |
| records attributed to an owner | **13 of 13** (9 by class name, 4 by vtable head only) |
| records attributed to a handler | **7 of 13**; 6 are never written (ABSENT FROM CORPUS) |
| handlers that iterate the Universe entity list | **0 of 7** |
| handlers that iterate any container | **1 of 7** — `0x1712240`→`0x1037000`, a *component* array at `PlayModeComponentManager+0x08`, element = vtable object |
| entity registration | `0x006608A0` → `Universe+0x18`; removal `0x006609A0`; tick = 5 phases over `Universe+0x08` |

**Caveats.** (a) Linear disassembly of `.text` desyncs; every scan above is either function-aligned
from `.gamedb` or a raw byte pattern whose hits were then disassembled and read. (b) Four owner
classes are unnamed in the corpus — identified by vtable head, reproducible at runtime via `[obj]`.
(c) `trailing` function boundaries in the index are unreliable (`0x017CC7F0` case); ctors were
bounded by their first `ret` in the verifier.
