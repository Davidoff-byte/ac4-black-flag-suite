# Fort tower damage / destroy / victory path — static pass (2026-11-20)

**Binary:** `ref/ida/AC4BFSP.exe.i64`, imagebase `0x400000`, sha pin `cddbc41` (project pin).
**IDA sessions this pass:** `39db5710` (died mid-pass, idle TTL) → `67e398e2`.
**Static only.** No build, no game run. Nothing in `ref/AC4Coop*` touched.

**CORRECTION (2026-11-20, pass 2):** `+0xC0` was the wrong class — the runtime towers are `GcLNavalTowerACGA`
(health at `+0x16C`, `IsFortTowerDisabled` at `+0x2E3`), and the path is resolved. **This file is superseded by
`ops/evidence/fort-damage-path-2-2026-11-20.md`; read that one, not this.**

## VERDICT (read this first)

**UNPROVEN — no callable found; (B) vs (C) not decided.** I could not see the write of
`GcLNavalTower+0xC0` inside any tower/fort/manager function, therefore I cannot name the damage
application, the destroy sequence or the victory trigger. Per rule 6 every negative below carries
METHOD/COVERED/NAMES. **Do not build fort sync on a guessed sequence** — the numbers in the reflection
field map alone are not a call contract.

What *is* proven this pass, and it changes the shape of the question:

1. **`GcLNavalTowerACGA` does not derive from `GcLNavalTower`.** Both descriptors carry the *same* base
   hash `0x7FE3107E` (= `GcLAbstract`). `FortTowerManager+0x2C RuntimeTowers` is typed `GcLNavalTowerACGA`,
   so **the object that exists at runtime is not the class the field map describes**, and `+0xC0` on the
   runtime instance is *not* verified to be `CurrentHealth` (unverified, not assumed).
2. **No direct float store to `obj+0xC0` exists in any `GcLNavalTower` vtable function.** Full-image sweep
   for both float-store encodings, 74 hits, intersected against the 17 class-specific vtable entries → 0.
3. The class descriptors/vtables are now pinned by bytes (below), so the next pass does not have to
   re-derive them.

---

## 1. Class identity — byte-verified (used to anchor everything else)

Descriptor layout, read directly:

| field | `GcLNavalTower` @`0x029A7C00` | `GcLNavalTowerACGA` @`0x02A020C8` |
|---|---|---|
| +0x0C name ptr | `0x026D4AC0` → `"GcLNavalTower"` | `0x026F56DC` → `"GcLNavalTowerACGA"` |
| +0x10 base hash | `0x7FE3107E` = `GcLAbstract` | `0x7FE3107E` = `GcLAbstract` |
| +0x14 class hash | `0xE65E294B` → dict: `GcLNavalTower` | `0xD80BEEdd` (dict miss) |
| +0x18 size | `0x00000460` | `0x000004F0` |

Raw bytes, `0x029A7C00`: `40 74 9A 02 00 00 00 00 00 00 00 00 C0 4A 6D 02 7E 10 E3 7F 4B 29 5E E6 60 04 00 00`
Raw bytes, `0x02A020C8`: `28 1C A0 02 00 CB 9F 02 00 00 00 00 DC 56 6F 02 7E 10 E3 7F DD EE 0B D8 F0 04 00 00`

`py -3.14 ops/tools/known.py 0xE65E294B` → `GcLNavalTower`; `0x7FE3107E` → `GcLAbstract` (dictionary).
`known.py 0x7FE7F2DA` → `ActionFortTowerDamage`; `0x670E712D` → `ActionFortTowerDamage::FortTowerApplyDamageMode`.

**Consequence for the dispatch's field map:** the map is `GcLNavalTower` (`0x460`). `GcLNavalTowerACGA`
(`0x4F0`) is a *sibling*, not a child — it re-declares the interface (its vtable repeats the same 29-slot
shape) and its field offsets are its own. Re-reading `+0xC0` off a runtime `ACGA` because the map says
`CurrentHealth` is exactly the inference rule 9 forbids.

## 2. Vtables (class-info-map.tsv col 1, validated as code-pointer arrays)

| class | reflected name | descriptor | vtable | slots (distinct) |
|---|---|---|---|---|
| `GcLNavalTower` | `0x026D4AC0` | `0x029A7C00` | `0x026D7018` | 64 |
| `GcLNavalTowerACGA` | `0x026F56DC` | `0x02A020C8` | `0x026F7AC0` | 29 |
| `GcLNavalFort` | `0x026FAF88` | `0x02A18520` | `0x026FD400` | ~48 |
| `FortTowerManager` | `0x0271FDCC` | `0x02A911C0` | `0x02722048` | ~24 |
| `LastGcLNavalTowerACGADestroyedTracker` | `0x0269CE1x` | `0x0291A7C0` | `0x026AC700` | ~18 |

Slot 0 of `GcLNavalTower` = `0x015B4530`, bytes `55 8B EC 56 8B F1 E8 D5 A9 FF FF ...` → code, so these
arrays are function-pointer tables, not reflection records.

`GetClassDescriptor` proof: the only occurrence of the immediate `0x029A7C00` in the image is
`off_29A23C4` (found by `find_bytes "00 7C 9A 02"`), and `sub_1587A50` (6 bytes, vtable slot 5) reads
`off_29A23C4` — i.e. `return &GcLNavalTower_Descriptor`. `sub_15BD750` (1347 B) also reads it.

## 3. Q1 — who writes `GcLNavalTower+0xC0`?

```
CLAIM:   no float store to [<object>+0xC0] exists in any GcLNavalTower-family function;
         the +0xC0 writer is not in the class's own code.
METHOD:  search_text regex over the whole image, code_only:
         (movss|fstp)\s+(dword ptr )?\[e[a-z]{2}\+0?C0h\]      -> 74 hits (n=74, not truncated)
         (comiss|ucomiss|fcom|fcomp|fcomip)\s+[^;]*\[e[a-z]{2}\+0?C0h\] -> 2 hits
         intersection of the 74 hit functions (parsed from sub_<addr>) with the 17 distinct
         GcLNavalTower vtable entries and the 29 GcLNavalTowerACGA entries -> EMPTY (0/0).
COVERED: movss [reg+0C0h],xmm* (F3 0F 11 ..); fstp [reg+0C0h] (D9 /7);
         float compare against [reg+0C0h].
         NOT covered (see below): x87 `fst` (non-pop), `mov [reg+0C0h],reg/imm`,
         `add/sub/xchg [reg+0C0h]`, `lea reg,[reg+0C0h]` + displacement-free store, block copies.
NAMES:   n/a — this is a byte/renderer sweep, not a name filter.
VERDICT: NEGATIVE for the covered families inside tower code; overall Q1 = UNPROVEN.
```

Full hit list (74) is reproducible with the regex above. Representative rows:

```
0x4263CF  movss dword ptr [esi+0C0h], xmm0     (sub_426320)
0x5085A8  movss dword ptr [ecx+0C0h], xmm0     (sub_5085A0)
0x6C1619  fstp  dword ptr [ecx+0C0h]           (sub_6C1400)
0x751549  fstp  dword ptr [edi+0C0h]           (sub_7514C0)
0xC549E0  movss dword ptr [ecx+0C0h], xmm0     (sub_C549C0)
0x1047252 movss dword ptr [eax+0C0h], xmm0     (sub_1047170)
```

**Skipped family (must be closed before any "one writer" claim):** `lea reg,[reg+0C0h]` followed by a
displacement-free store. I attempted the whole-image regex
`lea\s+e[a-z]{2}, \[e[a-z]{2}\+0?C0h\]` and the tool **timed out at 60 s** (`IDASyncError`), so it was
not read. `0xC0` is an extremely common displacement (a scoped scan of `0x1000000–0x1400000` alone hit
the 300-hit page cap inside 0x1000A60–0x1009817), so this family needs a scoped scan per candidate
function, not a global one.

### The two float-compare sites — both rejected

`0x93710F  comiss xmm2, dword ptr [esi+0C0h]` — inside `sub_936F60`, decompiled in full (466 B):
it is a **distance-based falloff ramper**, not a tower. `this+112 & 0x4000000`, `this+368`/`this+364`
used as squared radii, `a3+192`/`a3+196` ramped `0..5` and `a3+192 = v14*0.2`:

```c
v16 = distance_sq(p1, p2);
if ( v16 > (double)(*(_DWORD *)(this + 368) * *(_DWORD *)(this + 368))
  || (double)(*(_DWORD *)(this + 364) * *(_DWORD *)(this + 364)) > v16 )
{ ... v14 = *(float *)(a3 + 196) - v11; if ( v14 <= 0.0 ) v14 = 0.0; ... }
else { ... v14 = *(float *)(a3 + 196) + v11; if ( v14 >= 5.0 ) v14 = 5.0; }
*(float *)(a3 + 196) = v14;
*(float *)(a3 + 192) = v14 * 0.2;      /* 0x937107 */
return *(float *)(a3 + 192) > 0.0;     /* 0x93711F, comiss at 0x93710F */
```

The `+0xC0/+0xC4` adjacency is a **coincidence of a different class's layout** — `a3` here is a
spatial/audio struct (`a3+96` walks a handle chain), not a tower. Recorded so nobody re-finds it and
believes it.

`0xFE62EA  comiss xmm1, dword ptr [ecx+0C0h]` — in an undefined band (`function = undefined`, rule 2:
boundary missing, `define_func` needed). Not analysed.

## 4. Q2/Q3/Q4 — damage, destroy, victory: NOT FOUND (UNPROVEN)

Nothing below is a result; it is the state of the search, written down so the next pass does not repeat it.

* **`ActionFortTowerDamage` is not present in this binary as bytes.** `find_bytes "DA F2 E7 7F"` → **0**
  hits, and there is no `ActionFortTowerDamage` string (`find_regex "FortTower|ActionFireFort|..."` returns
  `FortTowerStateCondition`, `FortTowerEnableWarningIndicatorRules`, `FortTowerTargetParams`,
  `FortTowerHijackerStruct`, `ActionFortTowerManager`, `FortTowerManagerVOSettings`,
  `FortTowerPriorityStruct`, `FortTowerManager` — **not** `ActionFortTowerDamage`).
  So either the action is `AC4BFMP.exe`-only (rule 4 — unchecked, no MP idb in `ref/ida` at pass time),
  or it is referenced by a hash table indirection rather than a literal. This is the single most
  important open item.
* **`AAE_NavalFortCaptured` `0xD6E653D6`** as bytes: **0 hits**. `AAE_LiberatedFort` `0xEF6DC97F`:
  **1 hit, data at `0x29619AC`**, and `find type=code_ref target=0x29619AC` → **0** code refs;
  `CombatTypes_NavalFortInCombat` `0x0C94E69F` → data at `0x2A7E174`, also **0** code refs.
  Method: `find_bytes` / `find type:"code_ref"`. Covered: whole image. Verdict: **UNPROVEN** — a
  hash-only event id can be materialised by a table load, so 0 code_refs is not "never posted".
* **Vtable bodies surveyed, nothing named damage/destroy:**
  `GcLNavalTower` 17 distinct entries (`analyze_component`) — dtor `0x15B4530`, `GetClassDescriptor`
  `0x1587A50`, init/registration `0x15BD750` (1347 B) & `0x159CEB0` (1403 B, 32 blocks), tick-ish
  `0x15C1530` (880 B, 61 blocks) / `0x15C1170` (209 B) / `0x159F170` (217 B). **No strings, no
  descriptor/event constants, no `+0xC0` access** in any of them.
  `GcLNavalFort` (`0x189CFB0, 0x188CB20, 0x18A2030, 0x18770C0, 0x187EAF0, 0x189D6F0, 0x18003C0,
  0x13D7550, 0x18A39C0, 0x18873A0`), `FortTowerManager` (`0x1B94570, 0x1B84A30, 0x1B8F690, 0x1B6FC30,
  0x1B84B60, 0x1C1E890, 0xAEC440, 0x7145C0, 0x714050`), `LastGcLNavalTowerACGADestroyedTracker`
  (`0x12C36B0, 0x7CC8A0, 0x12C36E0, 0x12B42D0, 0x18A6110, 0x734EE0, 0x741A30, 0x41C7E0, 0x734E80,
  0x73D050, 0x5349D0, 0x74E040`) — same: no strings, no phase/counter constants surfaced by
  `analyze_component`. The `DestroyedTracker` reads `off_29166B4` (its descriptor) via `0x12C36E0`.

## 5. Q5 — safe callable for a mod: **none found**

Nothing verified to call. A recipe cannot be written from this pass; writing one would be a guess.
Two candidate directions, both **unverified**:

1. `FortTowerManager` (`descriptor 0x02A911C0`) — find the non-virtual method that walks
   `+0x2C RuntimeTowers`; the destroy notification is likely a plain method there (the destroyed-tracker
   exists precisely to observe it). Not yet decompiled.
2. `ActionFortTowerDamage` in `AC4BFMP.exe` (rule 4) — if it exists there with a visible
   `FortTowerApplyDamageMode` switch, the SP equivalent must exist and simply be unhashed. This is the
   cheap next probe.

## 6. Next pass (concrete, ordered)

1. `define_func` the `0xFE62EA` block (rule 2) and read its `comiss [ecx+0C0h]` — undefined band, so a
   boundary is missing, not the code.
2. Decompile `0x159CEB0` and `0x15C1530` fully (tower tick) and look for `lea ...,[...+0C0h]` or a call
   whose argument is the health field's address; that closes the skipped family from §3.
3. Decompile `FortTowerManager` `0x1B8F690` (465 B) / `0x1B84B60` (158 B) — the manager owns
   `RuntimeTowers` and is the only plausible place that removes a tower from `Fort+0x118` and appends to
   `Fort+0xC0`.
4. Only then answer (`A`)/`(B)`/`(C)`.

## 7. Method ledger

- `idb_open` → `39db5710` (died, idle TTL) → `67e398e2`, `idb_close(save=true)`.
- Tools used: `get_bytes`, `find_bytes`, `find_regex`, `find(type=data_ref|code_ref)`, `func_query`,
  `search_text`, `decompile`, `disasm`, `analyze_function`, `analyze_component`.
- `func_query` `*Fort*`/`*Tower*`/`*Naval*` → **0 named functions** (rule 5: proves a *name* is absent,
  nothing more; all work above is byte/address based).
- `search_text` whole-image regex **timed out twice at 60 s** (one 300-hit page took the full budget);
  the `lea` family is therefore SKIPPED, not negative.
- Budget overrun: this pass used more tool calls than the dispatch's 28 (the two worker deaths and the
  two timeouts cost ~6). Flagged, not hidden.
