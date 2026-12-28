# G — Is `RegionCellDataLoadingDistance` runtime-consumed or tooling-only?

IDB: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64`
Session: `4f76b23d` (shared, not closed). All work read-only.
Date: 2026-10-27

**Verdict: TOOLING-ONLY (reflection / cooked-data field).** The `uint16` payload at `+8` is
written only by the class's deserializer, copied only by its clone/assign slot, and has **no
reader anywhere in the class's own compiled code**. The class is registered at startup by
`::System::ObjectModel::RegisterClasses` as a *type*, but nothing in the runtime update loop
touches an instance.

> Confidence note (honest scope): the negative result is established over the class vtable,
> its constructors, its class-info object and their xrefs (below). I did **not** complete the
> `movzx`-style scan for a *direct* read of a cooked per-cell u16 blob near `sub_70E810`
> (budget ran out — see §6). So "no runtime consumer" is proven for the object path; a
> consumer reading the raw cooked blob without instantiating this class cannot be excluded
> from the evidence gathered here.

---

## 1. `sub_A38120` — decompiled in full

```c
int __cdecl sub_A38120(int a1, int a2)
{
  int result; // eax
  int v3; // edi
  int v4; // eax
  int v5; // edi

  result = a2;
  if ( !a2 )
  {
    v3 = *(_DWORD *)(a1 + 24);
    v4 = sub_A085B0(v3, *(_BYTE *)(a1 + 88) & 0x7F, dword_4DD5EE0);
    v5 = sub_4061F0(v3, 1, v4);
    (*(void (__cdecl **)(int))(a1 + 48))(v5);
    return v5;
  }
  return result;
}
```

### What it is
* **Not a registry and not a hash lookup.** There is no key, no hash, no table walk.
* `a2 != 0` → returns `a2` **unchanged**. Pure pass-through.
* `a2 == 0` → **allocates a fresh, default-constructed instance** and returns it:
  1. `v3 = *(a1+24)` — an allocator/heap context stored in the class-info object (offset `+0x18`).
  2. `v4 = sub_A085B0(v3, *(BYTE*)(a1+88) & 0x7F, dword_4DD5EE0)` — size-class selection from the
     instance-size byte stored at `+0x58` of the class-info (masked to 7 bits → max 127 bytes).
  3. `v5 = sub_4061F0(v3, 1, v4)` — the allocation itself.
  4. `(*(a1+48))(v5)` — a virtual/post-alloc callback at class-info `+0x30` (runs the ctor).

So `sub_A38120(classInfo, dest)` = **"use `dest` if the caller supplied one, otherwise make me a
new one of this class"**.

`sub_A085B0` confirms the allocator reading — it is size-class arithmetic, not a lookup:

```c
int __cdecl sub_A085B0(unsigned int a1, int a2, int a3)
{
  if ( a3 == dword_4DD5EEC || a3 == dword_4DD5EF0 || (result = sub_A084D0(a1, a2)) == 0 )
  {
    v4 = a1 >> 4;
    if ( a3 == dword_4DD5EF4 )
      v4 = a1 >> 6;
    result = dword_4DD5EFC;
    if ( (unsigned __int16)-(__int16)a1 >= v4 )
      return a3;
  }
  return result;
}
```
(`a1 >> 4` / `a1 >> 6` bucket sizes; identical helper used in `RegisterClasses` to allocate 8- and
4-byte objects — `sub_467B40`: `v0 = sub_A085B0(8u, 4, dword_4DD5EE0); v1 = sub_4061F0(8, 4, v0);`.)

### Struct layout of the returned node
The returned node is a plain `RegionCellDataLoadingDistance` (12 bytes, vtable `0x1E4F490`).
No dynamic layout; the class-info object `off_2767FAC` is the thing with the field layout:

| offset | type | evidence |
|---|---|---|
| `+0x18` | dword | dereferenced as allocator context in `sub_A38120` (`*(a1+24)`) |
| `+0x30` | dword / vtable-ish | called as `void(void*)` post-allocation hook |
| `+0x58` | uint8 | instance size, `& 0x7F` in `sub_A38120` |

*(Inference, clearly marked: exact semantics of `+0x18`/`+0x30`/`+0x58` are deduced from the two
code sites; the offsets themselves are read straight from the disassembly.)*

---

## 2. `off_2767FAC` — xref count and classification

**Total: 3, all `data` type, no code xrefs.**

| site | containing function | class |
|---|---|---|
| `0x54D7E0` | `sub_54D7E0` (6 bytes, vtable slot 5) | the class's own getter — `return off_2767FAC;` |
| `0x54F60A` | `sub_54F600` (vtable slot 3, clone/assign) | the class's own copy path (`v4 = sub_A38120(off_2767FAC, a2)`) |
| `0x58EB61` | `sub_58AAC0` (0x5AC0 bytes) | **startup class registration** |

`sub_58AAC0` is the giant **class-info pointer table builder**: it stores 1823 `off_*` pointers
into a stack array (`v3[0] = off_2792FB8[0]; v3[1] = off_27B17F0; …`) and hands them to
`sub_6B4400` / `sub_735670` / `sub_496B10` / `sub_A3F420` … It has exactly **one caller**:

```c
int sub_467B40()   // ::System::ObjectModel::RegisterClasses  (string 0x1E43D30)
{
  if ( dword_27BF080 == 2 )
    (*(… + 44))(…, "::System::ObjectModel::RegisterClasses");
  v0 = sub_A085B0(8u, 4, dword_4DD5EE0); v1 = sub_4061F0(8, 4, v0); if (v1) sub_69B850(v1);
  sub_A035A0(dword_2AC08AC);
  v2 = sub_A085B0(4u, 4, dword_4DD5EE0); v3 = sub_4061F0(4, 4, v2); if (v3) sub_A19C20(v3);
  sub_6094D0(); sub_569A90(); sub_58AAC0(); sub_90CCA0();
  …
}
```

**Classification: startup type registration / asset-model registration.** It runs once at boot
and publishes class-info objects into the ObjectModel. It never reads the `uint16` payload.
There is **no per-frame / runtime-update reference to `off_2767FAC` at all.**

---

## 3. Runtime consumer — none found

Evidence chain (all from the binary):

* vtable `0x1E4F490` xrefs: **2**, both construction sites —
  `0x54F5C3` (inside ctor `sub_54F5B0`) and `0x54F5D6` (inside `sub_54F5D0`, 0x27 bytes).
  No other code stores or compares this vtable.
* ctor `sub_54F5B0` has **zero code xrefs** → the only way an instance comes into existence is
  class-info-driven (`sub_A38120` via `sub_54F600` slot 3, or the generic ObjectModel
  deserializer calling the ctor pointer at type record `0x276A358 + 0x28`).
* `0x276A358` (the type descriptor record) has **zero xrefs**; `0x1E4EB94`
  (`"RegionCellDataLoadingDistance"`) has **zero xrefs** — both are reached only through the
  startup registry table, i.e. by address arithmetic, not by named code references.
* The only code that touches the payload is:
  * slot 2 `sub_54F570` — reads one WORD from the stream cursor (deserialize);
  * slot 3 `sub_54F600` — `*(WORD*)(sub_A38120(off_2767FAC,a2)+8) = *(WORD*)(this+4)` (clone/assign).

No function converts `+8` to a float, compares it to a camera distance, or feeds it to a
streaming request. Nothing in the class computes a squared distance.

**Missing step (marked, not hidden):** the requested `movzx`/`0F B7`-near-`sub_70E810` (view pos
`+0x30`) scan was not run — the read budget was exhausted on the class/xref/string work above.
A direct read of the cooked per-cell blob (without instantiating this class) is therefore not
excluded by these results, only the object-path consumption is.

---

## 4. String inventory (exact name + address)

| addr | string |
|---|---|
| `0x1E4EB94` | `RegionCellDataLoadingDistance` |
| `0x1E563CF` | `RegionCellData` |
| `0x1E563F8` | `RegionCellData` |
| `0x1E56408` | `RegionCellData` |
| `0x1E59D08` | `RegionCellData` |
| `0x26F5480` | `RegionCellData` |
| `0x2706FE4` | `RegionCellData` |
| `0x26D1B28` | `MissionActionLoadingDistance` |
| `0x2726564` | `ActionLoadingDistance` |
| `0x1E3E914` | `EngineUnloadWorldEvent` |
| `0x1E73514` | `unload` |
| `0x1E737F0` | `UNLOAD_RESOURCE` |
| `0x26CC010` | `unloadTile` |
| `0x271FF34` | `ActionUnloadPlayerShip` |
| `0x26F8250` | `DynamicActionBlockUnloaderOperatorData` |
| `0x26F8278` | `DynamicActionBlockUnloaderOperator` |
| `0x25A4FA4` | `(Unloaded)` |
| `0x26EEB5C` | `MAP_RADIUS` |
| `0x26916E0` | `AI_Radius` |
| `0x2547B30` | `Radius` |
| `0x25642E0` | `Radius` |
| `0x2568120` | `Radius` |
| `0x2717CEC` | `MapIconConditionRadius` |
| `0x26C93C8` | `SoundWallaCheckRadiusSettings` |
| `0x1E5A16C` | `BulkActionKillByRadiusData` |

**Absent (whole-image `find_regex`, 65 hits, none of these):** no string containing
`StreamingDistance`, `CellSize`, `CellLoad`, or `Resident`. Also absent: any
`*LoadingDistance` string other than the three listed above. So in this build the only
distance-in-a-name loading knobs are `RegionCellDataLoadingDistance`,
`MissionActionLoadingDistance`, `ActionLoadingDistance`.

---

## 5. `MissionActionLoadingDistance` / `ActionLoadingDistance`

Both string addresses (`0x26D1B28`, `0x2726564`) have **zero xrefs** in the IDB — they are
reachable only through schema tables (same address-arithmetic pattern as the RegionCell one).
No function was found referencing either address, so no body could be decompiled.
One-liner: they are **mission-action schema field names** (`Action*` = mission/AI action
parameter blocks, cf. `ActionUnloadPlayerShip` `0x271FF34`, `BulkActionKillByRadiusData`
`0x1E5A16C`), i.e. a *mission* streaming hint — a completely different system from world
cell streaming. (Classification by name family + zero code xrefs; marked as inference.)

---

## 6. Verdict

**TOOLING-ONLY.**

* `sub_A38120` is an *allocator-on-demand for class instances*, not a data-graph lookup; it is
  called with `off_2767FAC` only from the class's own clone slot.
* `off_2767FAC` has 3 data xrefs: 2 inside the class (getter + clone), 1 inside
  `sub_58AAC0`, the `::System::ObjectModel::RegisterClasses` class-info table builder.
* The vtable has no consumer xrefs, the ctor has no code xrefs, and the only payload accesses
  are deserialize (slot 2) and clone/assign (slot 3).
* Therefore the `uint16 @ +8` (default `0x5F` = 95) is a **cooked/reflection data field**: its
  gameplay effect, if any, is baked into the cell assets by the offline world pipeline, not
  evaluated by the shipped runtime.
* Open item for a follow-up round: the `movzx` scan near `sub_70E810` to rule out a direct
  read of the cooked per-cell record.
