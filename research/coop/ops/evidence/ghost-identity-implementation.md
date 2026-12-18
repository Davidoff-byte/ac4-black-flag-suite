# Ghost identity by proxy — implementation spec

Status: **spec for a later code job**. No code was changed for this note.
Static work done this session on `D:\AC4-RE\ida\AC4BFSP.exe.i64` (IDA Pro 9.3 via `ida` MCP, session
`5e308542`, imagebase `0x400000`, 32-bit). Everything quoted below was produced in that session;
anything not quoted is either carried over from the prior notes (and marked as such) or listed in
**UNPROVEN**.

Inputs: `ghost-identity-by-proxy.md` (verdict: viable with caveats), `ghost-identity.md`,
`hull-hp-found.md`, `naval-insert-path.md`.

**Headline:**

| item | outcome |
|---|---|
| F1 — hide the source ship | **NOT RESOLVED.** No supported render-visibility seam was found. The only engine-side candidate is a *debug-menu* toggle ("Naval Invisible:") that flips one byte at `object+0x54C`; nothing proves that byte is read by the renderer. See §1. |
| class hint | **No proven class-discriminative source.** `classHint` cannot be the ship's class-info id (that is `crc32("GcLShip")`, identical for every ship). `WatercraftAttributes` is still undecoded. `+0x146` sub-entity count is the only cheap second axis, and only as a **non-discriminative** filter. Payload decided: `{float maxHP; u16 subEntityCount; u8 flags}`. See §2. |
| route viability | Unchanged: **viable**, with F1 still mitigated only by *source selection* (choose a ship the players are not looking at). F1 does not kill the route; it forbids the "duplicate the player's own ship" variant from being described as invisible. |

---

## 1. F1 — hiding the source entity

### 1.1 What was searched

| search | result |
|---|---|
| `find_regex "(?i)visib"` | 17 strings; the only entity-shaped ones are `setVisible` (`0x26CAC08`), `setVisibility` (`0x26E17D4`), `setContainerVisibility` (`0x269C90C`), `setProgressVisibility`/`setLoaderVisibility` (UI), `CinematicEntityVisibilityClip` (`0x1E4EB44`, a class-name string, **0 xrefs**) |
| `find_regex "(?i)(hide\|hidden)"` | 40 strings, all UI / activity / HUD / QTE / event names — no entity flag |
| `find_regex "(?i)renderenabl"` | **0** |

### 1.2 Candidate A — `setVisible` / `setVisibility`: **not an entity mechanism (UI/cursor)**

`setVisible` has exactly 4 data xrefs, all inside four 0x2F-byte stubs of one shape:

```c
// 0x14AD0D0 (identical shape at 0x14AD100, 0x18EA1E0, 0x18EA210)
int sub_14AD0D0()
{
  _DWORD v1[3];
  v1[0] = L"CursorPc";
  v1[1] = L"setVisible";
  v1[2] = L"true";
  return sub_7FE9A0(&off_1E53120, 3, v1);   // SendEvent (proven in ghost-identity.md §0)
}
```

`setVisibility` is a UI actor's two-byte visibility pair:

```c
// 0x1693E10
char __thiscall sub_1693E10(int this, char a2, char a3, float a4)
{
  result = *(_BYTE *)(this + 136) || *(_BYTE *)(this + 137);
  if ( a3 ) *(_BYTE *)(this + 136) = a2;
  else      *(_BYTE *)(this + 137) = a2;
  ...
      return sub_5AB7E0(L"setVisibility", 0);
  ...
      return sub_5AB7E0(L"setVisibility", 1);
}
```

Both are UI/menu objects (`+0x88`/`+0x89` flags on a `< 0x100`-byte object). **Neither is an
`EntityGroup`/`GcLShip` render flag. Rejected.**

### 1.3 Candidate B — the engine's own "Naval Invisible" debug toggle: **real engine code, but not proven to hide anything on screen**

The debug/dev menu builder `sub_13D2CB0` registers an item whose label is `"Naval Invisible:"`
(`0x26BC8EC`) with handler **`0x13CB520`**. Decoded from `get_bytes` at `0x13D3D90`:

```
0x13d3d90: e8 3b 6b 1c ff        call    (previous item)
           8b 0d e0 5e dd 04     mov     ecx, ds:4DD5EE0      ; allocator
           51                    push    ecx
           6a 08                 push    8
           6a 48                 push    48h
           e8 .. .. .. ..        call    sub_A085B0           ; alloc
           50                    push    eax
           6a 08 / 6a 48         push    8 ; push 48h
           e8 .. .. .. ..        call    sub_4061F0           ; enabled?
           83 c4 18 / 85 c0 / 74 25
           0f 57 c0              xorps   xmm0, xmm0
           6a 01 / 6a 00 / 51    push    1 ; push 0 ; push ecx
           f3 0f 11 04 24        movss   [esp], xmm0
           57                    push    edi
           68 20 b5 3c 01        push    13CB520h             ; <-- handler
           68 ec c8 6b 02        push    26BC8ECh             ; <-- "Naval Invisible:"
           6a 01 / 6a 0a         push    1 ; push 0Ah
           8b c8                 mov     ecx, eax
           e8 .. .. .. ..        call    sub_1B0D250           ; register debug item
```
(IDA reports the string operand of that `push` at `0x13D3DC9` — the only xref to `0x26BC8EC`.)

The handler, decompiled in full:

```c
// 0x13CB520
int __cdecl sub_13CB520(int a1, int a2, int a3)
{
  result = a2;
  if ( a2 )
  {
    result = *(_DWORD *)(a2 + 12);                 // debug context -> entity/world
    if ( result )
    {
      result = *(_DWORD *)(result + 92);           // +0x5C
      if ( result ? *(_DWORD *)(result + 2292) : 0 )   // +0x8F4
      {
        result = sub_105B470();                    // ecx = the above object
        if ( result )
        {
          result = sub_FB3220(result, 0);          // (naval manager?, 0)
          if ( result )
          {
            v5 = *(_BYTE *)(result + 1356);        // +0x54C
            if ( a1 == 1 )
              *(_BYTE *)(result + 1356) = v5 == 0; // toggle
            ...
          }
        }
      }
    }
  }
  return result;
}
```

Facts about it, restricted to what the code shows:

* It is **a per-object byte, `+0x54C`**, toggled between 0 and 1 — a boolean state, not a transform
  and not an event.
* The toggle is reached through `entity+0x5C` → `+0x8F4` → `sub_105B470()` → `sub_FB3220(mgr, 0)`.
  `sub_105B470` is a handle dereference (`v1 = *(this + 1437); return (v1[2] >> 31) & *v1;`), i.e.
  the manager getter; `sub_FB3220` iterates the manager's ship collection.
* **What reads `+0x54C` is not established** — no decompile in this pass shows a consumer, and the
  object type returned by `sub_FB3220` was not proven (see UNPROVEN-2).

**Verdict on Candidate B: not shippable as a hide mechanism.** "Naval Invisible" is a debug-menu
label; nothing ties `+0x54C` to the renderer. It may well be an AI/perception flag (a ship the
*naval AI* ignores) rather than a ship that is not drawn. Writing it on the source to "hide" it and
then finding the hull still on screen is exactly the kind of guess this project forbids.

### 1.4 Candidate C — `sub_4FBAE0`, called on the group at the start of duplication: **transform, not visibility**

`sub_5034B0` (the duplicate callback) begins:

```c
if ( (!a2 || a2 == 2) && sub_639E00() )
    sub_4FBAE0(this, 1);
```

`0x4FBAE0` decompiles to a **world-transform compose** — it iterates the child array
(`*((_DWORD *)this + 80)` = `+0x140`, count `u16` at `+0x326` = `+0x146`), and for each child
multiplies the group matrix `*(this+1 .. this+4)` (= `+0x10..+0x4F`) into the child's local matrix
with `_mm_shuffle_ps` / `_mm_mul_ps` sequences, then stores the result. **It does not clear or set
any visibility bit.** Rejected as a hide seam.

### 1.5 Conclusion for F1

**No supported entity-hide mechanism was found: no `SetVisible`, no render-enabled flag, no
stream-out, no LOD/alpha field, no render-list removal call.** The honest statement is:

> **HIDING IS UNPROVEN. There is no mechanism in this note that may be described to the user as
> "the source ship is hidden".**

That does **not** kill the proxy route (the prior note's verdict stands), but it fixes the design
constraint: **the source must be a ship the players cannot see**, and the selector (§3) must treat
"is the source visible to the local camera" as a hard preference, not an optimisation.

What *would* settle it, in order of cost (all are probes, not code):

1. **F0-a (in game, cheapest):** with the debug menu open, toggle "Naval Invisible:" while looking
   at the affected ship. If the hull disappears → `+0x54C` is a render flag and it becomes the
   supported hide (reversible by the same toggle). If nothing on screen changes → it is an
   AI/perception flag; record that and stop.
2. **F0-b (static):** find the readers of `+0x54C` on the object returned by `sub_FB3220`
   (`insn_query`/`trace_data_flow` from `0x13CB561`), and check whether any of them sits in the
   render or streaming path.
3. **F0-c (static, alternative route):** search for a per-entity "renderable" bool by looking at the
   children that actually produce geometry (the sub-entity classes were never dumped —
   `ghost-identity-by-proxy.md` UNPROVEN-9). If a child-level `visible` byte exists, hiding the
   source means clearing it on its children, which is a per-child loop over `+0x140`.

Until one of those passes, the spec below assumes **the source stays visible**.

---

## 2. The identity payload

### 2.1 What each candidate can actually be derived from

| candidate | evidence | usable? |
|---|---|---|
| **ship's own class-info id** | `hull-hp-found.md`: the descriptor behind vtable `0x026A34E8` has `+0x14 = 1961215795 = crc32("GcLShip")`, `+0x18 = 0xB70`; and every live ship reports `vt = 026A34E8`. So the class-info id is the **engine class**, identical for all ships. | **No.** It identifies "a ship", not a ship *class*. |
| **`WatercraftAttributes`** | id `91423769`, size `0xC4` verified; fields **not decoded**; full-`0xC4` live watch showed zero deltas under damage (`hull-hp-oracle.md`, quoted in the proxy note §4) | **No.** Zero-delta only proves it is static, not that any field is class-discriminative. |
| **`+0x140` sub-entity count (`u16` at `+0x146`)** | deep-copied by `0x503600` (`sub_616640` + `sub_4F9870`, quote in `ghost-identity.md` §1a); read in `sub_4FBAE0` as the child loop bound; the hull/mast/sail children live there | **Structurally the right signal, but not proven stable and not proven discriminative.** See below. |
| **`GcLShip+0xB4`** | `hull-hp-found.md` §1: single writer (vtable slot `0x130`), live grouping by class, stable across combat | **Yes** — primary key, but a **bucket** (`12000` = Jackdaw *and* at least one AI ship). |

### 2.2 Why the sub-entity count is the second axis — and exactly how weak it is

The count is *plausibly* constant per archetype (a class is built from one archetype resource; the
same resource produces the same hull + mast + sail child set), but **that is a hypothesis, not a
measurement**. Two separate problems, and only the first is fixed by having the count:

1. **Stability** (same class ⇒ same count) — UNPROVEN. The child array can legitimately differ if
   the engine attaches state-dependent children (damage states, flags, sails furled/unfurled,
   boarding props). If it does, the count is a *state* field and must not be used as a class key.
2. **Discrimination** (different classes ⇒ different count) — UNPROVEN and **not implied by
   stability**. Two distinct classes with the same rig layout will collide. The count can only
   separate ships whose child sets differ; it cannot prove a match.

Therefore the payload is specified as:

```c
struct GhostIdentity {          // 7 bytes on the wire (pack), sent once per change
    float    maxHP;             // GcLShip+0xB4 read through vtable slot 0x1B8 (0x121F170)
    uint16_t subEntityCount;    // entity+0x146  (u16)
    uint8_t  flags;             // bit0 = subEntityCount valid; bits1..7 reserved, must be 0
};
```

Rules:

* `maxHP` is **always** the primary key.
* `subEntityCount` is **only** sent when the peer has read it from a live ship without duplicating
  (it is a field read on the peer's own entity — no spawn, no duplicate).
* If probe **F-B2** (§7) shows the count varies between two ships of the same class, the sender MUST
  clear `flags.bit0`; the receiver then behaves exactly as if the field were absent. This makes the
  field self-retiring without a protocol version bump.
* A receiver MUST NOT reject a candidate solely on the count when `flags.bit0 == 0`.

Explicitly **not** in the payload: vtable (one vtable for all `GcLShip`), component-class-id sets
(identical across ship classes — proxy note §4), any `WatercraftAttributes` byte (undecoded).

---

## 3. Guest-side selection algorithm

State kept by the guest, keyed by **entity pointer** (never by naval-list index — `hull-hp-found.md`
"Design consequence found live": the list reordered twice in one session and a slot held three
different ships in two minutes):

```
srcSet      : set<entity*>   // every entity we have ever used as a proxy source
proxySet    : set<entity*>   // every entity we created by duplication
localShip   : entity*        // the local player's ship (already flagged local=1 in phase1.cpp)
```

Per selection pass (not per tick — see 3.4):

```
1. walk naval list:
       list  = *(void**)(mgr + 0x3E8)
       count = *(u16*)(mgr + 0x3EE)
       for i in [0, count):
           entry  = list + i*0xD0
           hc     = *(uint32_t*)entry            // handle
           entity = *(uint32_t*)hc & ((int32_t)*(int32_t*)(hc+8) >> 31)   // 0x109B539 pattern
           skip if entity == 0
           skip if entity == localShip
           skip if entity in srcSet            // already in use as a proxy source
           skip if entity in proxySet          // never duplicate a proxy (F11)
2. fingerprint filter:
       max_v = readMax(entity)                  // sub_1038330(entity,0) -> vtable slot 0x1B8
       keep if |max_v - peer.maxHP| <= 0.5f     // values are exact floats; epsilon is slack only
       if peer.flags.bit0:
           c = *(u16*)(entity + 0x146)
           tier = (c == peer.subEntityCount) ? 0 : 1     // tier, not a hard reject
3. order the survivors:
       primary   : tier ascending                       // count match beats count mismatch
       secondary : |max_v - peer.maxHP| ascending       // exact-max first
       tertiary  : distance(entity.pos, ghostPlacement) ascending   // dispatch requirement
       quaternary: distance(entity.pos, localCameraPos) DESCENDING  // F1 mitigation (§1.5)
       tie-break : lowest naval-list index i            // deterministic; only decides exact ties
4. result:
       if a survivor exists -> duplicate it (3.3)
       else                  -> FALLBACK: duplicate localShip (today's behaviour), set degraded=true
```

### 3.1 The ordering conflict, stated

`tertiary` (nearest to the ghost's placement) and `quaternary` (farthest from the local camera) pull
in opposite directions whenever the ghost is near the local player. This is deliberate: **nearest to
the ghost** keeps the duplicate's streaming/LOD state consistent with where it is displayed, while
**far from the camera** is the only F1 mitigation that exists today. If a future probe proves a real
hide (§1.5 F0-a), delete `quaternary`. Until then it stays.

Hard rule: if the chosen source is within **150 m of the local camera and inside its view cone**, the
guest logs `[GhostIdentity] degraded: source may be visible` and continues — it does **not** fall
back to the local ship (which is always in frame and strictly worse for F1).

### 3.2 Fallback ordering (no match)

1. no fingerprint match at all → duplicate `localShip`, `degraded = true`, reason = `no-candidate`;
2. `localShip == 0` (player on foot) → no ghost this frame, retry when the naval list membership
   changes.

### 3.3 Duplicating

Unchanged from `phase1.cpp` / `ghost-identity-by-proxy.md` §3.1:

```c
dup = (*(fn**)(*(uint32_t*)src + 0x0C))(src, 0, 1);   // slot 3 = 0x503600 (resolved 2026-11-08)
AddNaval(mgr, dup);                                    // 0x109B500, __thiscall, ecx = mgr, 1 arg
srcSet.insert(src); proxySet.insert(dup);
```

`0x109B500` early-outs if the entity is already a member and reads `[entity+0xC8]`, so `dup` must be
live before the call (it is — it was just built).

### 3.4 When to re-run selection

* on the peer's identity packet change (`maxHP` or `flags.bit0/`count` changed), and
* on a **membership change** of the naval list (`mgr+0x3EE` differs from the last observed value), and
* never per tick (the selector does a full list walk; 1 Hz plus membership change is enough).

---

## 4. Hull re-establishment on the ghost

The duplicate does **not** inherit `+0xB4`/`+0xD0` (`ghost-identity-by-proxy.md` §1.2 — the copied
ranges are `+0x70…, +0x80, +0x8C, +0x98, +0x9C, +0xA0, +0xDC, +0xF8, +0xFC, +0x118, +0x120, …`,
neither hull field is among them). The ghost's `GcLShip` is reached exactly as on the source:
`sub_1038330(ghostEntity, 0)` → `component+0x64`.

Write **through the engine's own virtual slots**, not by storing raw floats, so every mirror and
published value is updated:

```
order:
  1. MAX first   : (*(void (__thiscall**)(int, float))(*(uint32_t*)gcL + 0x130))(gcL, peer.maxHP);
                   // 0x121F2F0 — "set max hull, floored at 1.0"
  2. CURRENT     : (*(void (__thiscall**)(int, float))(*(uint32_t*)gcL + 0x12C))(gcL, peer.currentHP);
                   // 0x12279B0 thunk -> 0x1225A10 (damage-aware health setter)
```

**Why max first:** `0x1225A10` publishes `current / *(float*)(this + 0xB4)` to two places
(`*(v16 + 0x32C)` = the HUD fraction, and `*(float*)(this + 1312)` = the `+0x520` mirror, quoted in
`hull-hp-found.md` §"The writer (P2)"). Writing `current` before `max` computes those fractions
against the duplicate's *own* (wrong) max, and nothing re-triggers them afterwards — the ghost would
carry a correct `+0xD0` with a stale HUD fraction until the next damage event.

**Why not raw stores:** `*(float*)(gcL+0xB4) = peerMax` and `*(float*)(gcL+0xD0) = peerHP` would set
the two fields the engine's getters return, but would skip `sub_1220B60` (threshold refresh), the
fraction at `+0x32C`, and the `+0x520` mirror. Raw stores are the fallback only if slot `0x12C` turns
out to reject a raise (UNPROVEN-4).

**Reads that must then agree (verification, not aspiration):**

| reader | path | expected after the two writes |
|---|---|---|
| `ShipHealthCondition::Evaluate` (`0x1913100`) | vtable `0x1B4` current / `0x1B8` max | `current == peer.currentHP`, `max == peer.maxHP` |
| HUD bar percent | `*(float*)(*(entity + 0x8F4) + 0x32C) * 100.0` | `100 * current/max`, i.e. matches the peer's bar |
| threshold object | `sub_1220B60(this)` → `+0x578` | rebuilt for the new pair |
| mirror | `*(float*)(gcL + 0x520)` | `== current` |

Additional per-frame rules:

* **Damage pinning:** if the ghost is not meant to take damage, set `GcLShip+0x352 |= 1`
  (invulnerability, proven in `hull-hp-found.md`). If the ghost *is* meant to mirror the peer's
  damage, do **not** pin, and instead write `current` only when it differs by more than a deadband
  (the ghost's own collisions would otherwise drift it).
* **Sink gating:** crossing zero fires `dword_4DEAD5C` (`0x1225A10` / `0x1228260`) and destroys the
  `GcLShip`, a fresh one is built at respawn (`hull-hp-found.md`, P4 observation). Therefore never
  write a current value of `<= 0` on the ghost; clamp to `max(peer.currentHP, 1.0f)` and let the
  peer's own sink be represented by a separate, explicit despawn.

---

## 5. Failure modes and exit

| # | failure | trigger | handling | exit / user-visible effect |
|---|---|---|---|---|
| **F1** | two identical hulls visible | always, by construction | source chosen far from the local camera (§3, quaternary); log `degraded: source may be visible` | cosmetic; **no code path hides the source** (§1.5) |
| **F2** | fingerprint is a bucket (`12000` = Jackdaw + ≥1 AI ship) | peer is a Jackdaw/frigate | count tier + max epsilon; if still ambiguous, lowest index wins | wrong silhouette may be shown; log `ambiguous` |
| **F3** | ghost's own max is not inherited | every duplicate | §4 write order (max, then current) | HUD/damage line up with the peer |
| **F4** | engine drives the duplicate's transform | unproven | transform written **after** the engine update each tick; zero linear/angular velocity on the ghost's `ShipPhysicComponent` | jitter if the engine wins the race; tune order |
| **F5** | duplicate inherits AI/archetype behaviour (starts sailing/shooting) | unproven | if the ghost fires, strip its weapon/behaviour children (`+0x140` walk) or clear its faction marker (`ghost-identity.md` §3) | hostile ghost = abort the route |
| **F6** | source sinks while proxied | ship combat near the source | candidate filter: prefer `maxHP >= 52000` far from combat; on source death, do not touch the ghost | ghost may break (F-E probe); if it does, re-duplicate from another source |
| **F7** | ghost sinks | ghost damaged | §4 damage pinning / clamp `>= 1.0` | ghost disappears and is rebuilt — avoid by pinning |
| **F8** | upgraded peer hull matches nothing | peer has hull upgrades (unproven) | fallback = nearest bucket, `degraded = true`, reason = `no-candidate` | wrong hull size, correct position |
| **F9** | AI ship vtable[3] ≠ `0x503600` | — | **CLOSED 2026-11-08**: vtable `0x01E4A128` slot 3 = `0x00503600` | n/a |
| **F10** | source despawns / list swap-and-pop changes indices | world streaming, ship death | everything is keyed by pointer; indices are read fresh in the same pass that uses them; `srcSet` drops dead pointers on `mgr+0x3EE` change and on a failed identity check | a stale index can never select a different ship |
| **F11** | proxy duplicated from a ship that is itself a proxy | repeated selection | `proxySet` is checked before duplication; proxies are excluded as sources **and** as candidates | chains become impossible |
| **F12** | peer changes ship class mid-session | peer respawns / changes vessel | fingerprint change ⇒ **destroy the old ghost** (`sub_107D1D0`, the naval remover) and re-run selection; do not try to morph it — the silhouette lives in the child array, which a duplicate copies once | 1-tick gap with no ghost; log `class-change` |
| **F13** | no naval list / no manager | player on foot, world transition | no-op, retry on membership change | no ghost |

**Exit conditions (abort the ghost, do not retry):**

* the ghost is observed firing or chasing (`F5` confirmed) → remove it, mark the route unsupported;
* duplicating a source crashes or corrupts the naval list twice in a row → remove the route from the
  build and fall back to the player-ship duplicate only;
* `F1` accepted by the user as "sometimes you see two hulls" → keep; otherwise the route needs
  §1.5 F0-a to pass first.

---

## 6. Address index (verified this session unless marked)

| VA | what | how verified |
|---|---|---|
| `0x13CB520` | debug handler for the `"Naval Invisible:"` item; toggles `+0x54C` | `decompile`, full body quoted §1.3 |
| `0x26BC8EC` | `"Naval Invisible:"` literal; 1 xref `0x13D3DC9` | `find_regex`, `xrefs_to` |
| `0x13D3D90…0x13D3DD1` | registration of that debug item (`sub_1B0D250`, handler `13CB520h`) | `get_bytes` + manual decode §1.3 |
| `0x14AD0D0` / `0x14AD100` / `0x18EA1E0` / `0x18EA210` | `setVisible` senders (UI/cursor) | `decompile 0x14AD0D0`, `xrefs_to 0x26CAC08` |
| `0x1693E10` | UI `setVisibility` pair at `+0x88`/`+0x89` | `decompile` |
| `0x4FBAE0` | world-transform compose over the child array (not visibility) | `decompile` |
| `0x105B470` | handle deref `(v1[2]>>31) & *v1`, `v1 = *(this+0x1674)` | `decompile` |
| `0xFB3220` | manager collection iteration (`a2=0` path via `sub_79B5E0`) | `decompile` (loop tail not read) |
| `0x109B500` | naval insert (`__thiscall`, ecx = mgr) | carried from `naval-insert-path.md` |
| `0x503600` | `EntityGroup::Duplicate` — ship vtable `0x01E4A128` slot 3 | carried from `ghost-identity-by-proxy.md` |
| `0x121F2F0` / `0x121F170` | GcLShip vtable `0x130` (set max, 1.0 floor) / `0x1B8` (get max) | carried from `hull-hp-found.md` |
| `0x12279B0` → `0x1225A10` | GcLShip vtable `0x12C` (set current, publishes fraction) | carried from `hull-hp-found.md` |
| `0x1038330` | component lookup by class-id range → `*(clone+0x64)` = `GcLShip*` | carried from `hull-hp-found.md` |
| `mgr+0x3E8` / `mgr+0x3EE` / `0xD0` / `mgr+0x3EC & 0x3FFF` | naval list ptr / `u16` count / stride / capacity | carried from `naval-insert-path.md` |

---

## 7. Pre-code probes (each with a PASS/FAIL oracle)

**F-B2 — is `+0x146` stable per class? (blocks the payload's second axis)**
Print `obj, max, subEntityCount` for every ship in one world. **PASS** iff two ships with the same
`max` and the same visible rig report the same count, and that count differs from ships of another
`max`. **FAIL** iff two same-class ships differ ⇒ send `flags.bit0 = 0` and ship `{maxHP}` only.

**F0-a — does `+0x54C` hide a ship? (blocks any claim of hiding)**
Toggle "Naval Invisible:" in the debug menu with the ship on screen. **PASS** iff the hull stops
rendering and returns on the second toggle. **FAIL** ⇒ no hide exists on this route; F1 stays a
caveat (§1.5).

**F-C — duplicate a non-player ship.** As `ghost-identity-by-proxy.md` §6 F-C.

**F-D — drive it.** Transform write after the engine update; **PASS** iff the ghost tracks the peer
within a fixed tolerance for 30 s and the source is unaffected.

**F-E — survival.** Sink the source while the ghost lives; **PASS** iff the ghost persists and stays
drivable.

**F-F — class change.** Force a peer respawn with a different hull; **PASS** iff the old ghost is
removed and a new one is created with no orphan in the naval list (`mgr+0x3EE` returns to baseline).

---

## 8. UNPROVEN (do not build on these)

1. **Any entity-hide mechanism.** No `SetVisible`, no render flag, no stream-out, no render-list
   removal was found (§1). `+0x54C` is a debug-only byte with no proven renderer consumer.
2. **The type of the object returned by `sub_FB3220(mgr, 0)`** — the loop body was not read to its
   `return`. If it is not a `GcLShip`, `+0x54C` is not even a `GcLShip` field.
3. **Stability and discriminative power of `+0x146`** — both unmeasured (§2.2, probe F-B2).
4. **`WatercraftAttributes` field semantics** — unchanged from the prior note; still zero-delta
   under damage and never decoded.
5. **That vtable slot `0x12C` accepts a value *above* the current one** (a raise). The body only
   special-cases `a2 < current`; the raise path was not exercised. If it refuses, fall back to raw
   stores of `+0xB4`/`+0xD0` and accept a stale HUD fraction.
6. **That the ghost's initial `+0xB4` is non-zero** before our write — which init path writes it is
   still unidentified (`ghost-identity-by-proxy.md` UNPROVEN-2). The §4 write order is correct even
   if it is zero, but a zero max would make the first `current` write divide by zero.
7. **Whether the engine drives the duplicate's transform, AI, or weapons** (F4/F5) — unchanged.
8. **Whether the ghost survives the source's despawn** (F6) — unchanged, probe F-E.
9. **Sub-entity child class ids** — never dumped; this is also what a real "hide the source" would
   have to address if the flag turns out to be per-child.
10. **`+0x54C` semantics** — could be AI perception ("naval invisible" = the navy ignores the ship),
    a debug-only draw skip, or nothing at all.
