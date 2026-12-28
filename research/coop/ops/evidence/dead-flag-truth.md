# Does a dead NPC ever cross the wire in the snapshot with `dead = 1`? (resolves UNPROVEN U4)

Status: static investigation, answered from the capture code plus a captured live log. No code changed.
Rev 2026-11-08.

Scope: the contradiction recorded as **U4** in `ops/evidence/kill-relay-and-combat-aliases.md:776-780`
— `phase1.cpp:2904` ("a dead=1 snapshot entry is usually never produced") vs the apply-side comment
at `phase1.cpp:4707` ("the SNAPSHOT is the reliable death channel … the live logs show it already
reaching the guest").

**Short answer: yes.** A dead NPC *does* appear in the snapshot with `dead = 1`, and a captured run
shows it being captured, packed, received and applied. The `:2904` comment is stale for combat kills.
It remains true for exactly one class — the **vanish** class (assassination/takedown), where the
victim is removed from `m_EntityManager.m_Entities` before the next capture, so no snapshot entry
exists at all. That class split, not a single owner, is what C2 has to encode.

## File revisions read

| File | Size / mtime | Note |
|---|---|---|
| `ref/AC4Coop/src/phase1.cpp` | **542,893 B, 2026-11-08 22:41:41** | newer than the revision read by `kill-relay-and-combat-aliases.md` (535,777 B) — every line number below is from **this** file |
| `ops/evidence/RUN-2026-10-29-identity/phase1_log_24456.txt` | 175,546 B | captured run; the build in it is **older** than today's source (see §2.3 caveat) |

Line-number drift from the earlier doc is large and non-uniform (`es.dead` capture moved from `:2632`
to `:3613`; `KIND_KILL` from `:2775` to `:2908`). Do not reuse line numbers from that doc.

---

## 1. Where the mod *writes* `EntityState.dead` on capture

One function, one site: `EmitGuardEntity` (`phase1.cpp:3574-3711`), i.e. the per-body packer that
`CaptureGuards` calls after its selection pass. It is the **only** writer of `es.dead` on the guard
lane (the two other hits, `:6951` and `:6966`, are the F1/RelayTest self-test fixtures that
deliberately hard-code `es.dead = 0`).

`phase1.cpp:3597-3617`:

```cpp
    AbstractEntityAI* ai = AIEntityHelper::GetEntityAI(e);
    // P0: identity + health that survive the AI being torn down after death.
    unsigned int hpSvc = FindHealthInAI((unsigned int)ai);
    bool hpSvcOk = HostHpSvcValid(hpSvc);          // D-016(1): validate before caching or reading
    if (hpSvcOk) RememberEntityHealth((unsigned int)e, hpSvc);
    else { hpSvc = CachedHealthForEntity((unsigned int)e); hpSvcOk = HostHpSvcValid(hpSvc); }
    ...
    if (hpSvcOk) {
        es.hp = *(unsigned short*)(hpSvc + 0x5C);
        // Dead = the engine's own answer. Primary: the health dead flag (set by the engine on a
        // real death); secondary: combat is-alive. Do NOT use ai+0x8C here - that is a different
        // (AI-side) predicate, not the combat one.
        bool flagsDead = (*(unsigned int*)(hpSvc + 0x60) & 0x01000000u) != 0;
        es.dead = (flagsDead || !EngineIsAlive((unsigned int)e)) ? 1 : 0;
    } else {
        es.hp = 0;
        es.dead = EngineIsAlive((unsigned int)e) ? 0 : 1;
    }
```

So the condition is: **`dead = 1` iff** the health service's flag word has bit `0x01000000` **or**
the engine's combat is-alive predicate returns false; and with no valid health service, `dead = 1`
iff the engine says the entity is not alive. Both terms are engine answers, not mod opinion:

- `EngineIsAlive` (`phase1.cpp:2801-2805`) is a straight call into the image:

```cpp
static bool EngineIsAlive(unsigned int ent) {
    if (!ent) return true;
    return ((bool (__cdecl*)(int))0x133F550)((int)ent);
}
```

- the flag bit is read from the `CSrvNPCHealth` object, whose `Life` is `+0x5C` and flags `+0x60`
  (`es.hp = *(unsigned short*)(hpSvc + 0x5C)` immediately above).

**Important:** `es.dead` is written for every emitted body, unconditionally — there is no "only if
newly dead" or "only if this body is in a kill list" gate. Whether it reaches the wire is decided
entirely by whether the body is still enumerated (§2.1).

The `[Cap]` line at `:3698-3707` exists purely to observe this and is the oracle used in §2.2:

```cpp
    if (es.dead) {
        ...
            L("[Cap] ent=%08X dead=1 ai=%08X (captured into the snapshot)\n", e, ai);
```

It is deduped **per entity pointer** in a 64-slot static table, so it proves "at least once for this
body", not "every snapshot".

## 2. The engine side

### 2.1 What sets the flag, and when the body stops being captured

The engine sets the health flag word on death, and the mod's own kill recipe logs it. `KillGuardEntity`
is the engine recipe used for *host* kills; the `[KF]` trace is its before/after
(`phase1_log_24456.txt:766-772`, guard `ent=401D1820`):

```
[KF] before: alive=0  health life=65535/36 flags=01000004
[KF] SetLife(-1) rc=-1  life 65535 -> 65535
[KF] after : alive=0 health life=65535 flags=01000004
```

and the earlier, *first* kill of that body (`:826-832`, guard `ent=407D4EE0`) shows the transition:

```
[KF] before: alive=1  health life=36/36 flags=00000004
[KF] SetLife(-1) rc=0  life 36 -> 65535
[KF] after : alive=0 health life=65535 flags=01000004
```

`flags` goes `00000004 → 01000004` on death: **bit `0x01000000` is set by the engine at death**, exactly
what `:3612` tests. `alive=0` from `0x133F550` confirms the second term too. So for a real corpse both
terms of the capture predicate are true.

The corpse is still in `m_EntityManager.m_Entities` afterwards — one line later in the same log the
candidate walk re-reads it and **accepts** it (`:777`):

```
[Arch] vt=026E34D8 id=0400 skel=1 ent=401D1820 evt=01E4CE90 human=1 life=65535/36 stage=1 alias=6C6401FA comps=20 d2=7 accepted=1
```

That is the walk at `phase1.cpp:3735-3904` (`ents.GetElement(i)` → skeleton + `BhvGenericNPC`
`0x026E34D8` → `GetEntityAI`/`FindHealthInAI` gate at `:3810-3816`). Note `human=1` and a valid
health service on a `life=65535` body, i.e. the AI was still reachable for this corpse.

### 2.2 The snapshot entry actually produced, and actually received

Immediately after `accepted=1`, the same run logs the packer firing (`:778`):

```
[Cap] ent=401D1820 dead=1 ai=40A09920 (captured into the snapshot)
```

Eight such lines exist in the run (`:205, 207, 777, 826, 971, 1220, 1278, 1341`) — i.e. **eight
distinct bodies were packed into a snapshot with `dead = 1`**. Two of them (`401D1820`, `407D4EE0`)
are directly preceded by the engine kill of that same `ent`, so the sequence
*kill → corpse still enumerated → captured `dead=1`* is proven, not inferred.

The apply side of the same run then shows the flag arriving in an `EntityState` (`:210-215`):

```
[Mirror] ent=3A629940 -> playback dummy objId=4026538246 pos=(-61.1,-74.7,8.4) dead=1
[Mirror] ent=3A629940 host reports DEAD (es.dead=1, from ai+0x8C)
[Mirror] ent=3A629940 host says dead -> visual death locally
[Mirror] dead ent=3A629940 left in place (no flags, no teleport)
```

and five `[Mirror] … host reports DEAD (es.dead=1 …)` lines total (`:211, 233, 973, 1369, 1461`).
So `dead` **is on the wire and is decoded and applied**; this is no longer a comment's claim.

### 2.3 Caveat on that log's predicate (does not weaken the conclusion)

The run above predates the current capture code: its `[Mirror]` text says `from ai+0x8C`, i.e. the
build that sourced `dead` from the AI byte. Today's source sources it from the health flag +
`0x133F550` instead (`:3609-3616`), and `:3610` explicitly forbids `ai+0x8C`. The conclusion still
holds, and holds *more strongly*, because:

- the same run proves the **engine post-state** the new predicate reads (`flags=01000004`,
  `alive=0`) on the same bodies that were packed with `dead=1`;
- the new predicate is satisfied by that state by construction (`:3612-3613`).

What the old log does **not** prove is the new predicate's own behaviour; that is listed in §6.

## 3. Per-case truth table

| Case | Does a subsequent snapshot carry `dead = 1`? | Basis |
|---|---|---|
| **(a) NPC killed by the host** (combat: melee, ranged, `KillGuardEntity`) | **Yes.** The ragdoll stays in `m_Entities`, the health service stays readable, `flags \|= 0x01000000` and `alive=0`, so the very next capture packs `dead=1`. | PROVEN — `[KF] after … flags=01000004` → `[Arch] … accepted=1` → `[Cap] … dead=1` for `ent=401D1820` / `ent=407D4EE0` (`phase1_log_24456.txt:766-778, 826-970`). |
| **(a′) NPC killed by the host by assassination / takedown** | **No entry at all** — the victim is pulled out of `m_Entities` before the next capture, so the snapshot carries nothing for it and `KIND_KILL` (vanish lane) is the only channel. | Code's own statements at `phase1.cpp:3668-3671` ("the victim leaves m_Entities first, so the live capture never reads 0xFFFF for it. The real path is the vanish lane below") and `:3954-3956` (a real assassination pulls the victim out; 6-kill session produced 61 vanish-lane logs and zero `[AD]` lines). Not re-probed. |
| **(b) NPC killed by the guest locally** | **Yes on the host's own copy**, by composition: the guest's `KIND_KILL` reaches `ApplyPeerHealth` → `KillGuardEntity` on the host (`phase1.cpp:6770`), producing the same engine post-state proven in (a); the host's next snapshot then packs `dead=1` for that body. The guest's mirror is already dead locally, so the arriving `dead=1` is a re-assertion, not the first notice. | Log-supported for the engine post-state (same function); **not** directly logged for a guest-originated kill in any captured run found here. |
| **(c) NPC dies on its own** (drowning, falling, engine damage) | **Yes, provided the body is still enumerated** — nothing in the mod is involved; the engine sets the same `Life=0xFFFF` + `flags\|= 0x01000000`, and `:3613` reads it. If the engine removes an out-of-world body, the answer degrades to (a′): no entry, vanish lane only. | Predicate is source-agnostic engine state (PROVEN in general), but no captured drowning/falling death was found. UNPROVEN for the removal question. |

Corollary the code already states and this investigation confirms: there are **two disjoint death
classes**, not one. "Leaves a corpse" → snapshot carries `dead=1`. "Leaves no corpse" → snapshot is
silent and only the `Life==0xFFFF`/vanish transition (`phase1.cpp:3653-3683`, `:3984-4014`) reports it.

## 4. Verdict for C2

**C2 as literally written — "`es.dead` in the snapshot is the single owner" — is not implementable.**
Not because the snapshot is unreliable (it is reliable for the corpse class), but because it is
**silent for the vanish class by construction**: when the victim is removed from `m_Entities` there is
no entity to emit, so no `es.dead`, ever, on any tick. Demoting `KIND_KILL` to advisory would delete
the only channel that covers assassination/takedown — the single most common death in this game.

**Implementable form of C2:**

> `es.dead` is the sole owner **of the corpse class** (any death that leaves the body in
> `m_EntityManager.m_Entities`): it is the authority, is repeated while the entry exists, and
> `KIND_KILL` is only its pre-notification. `KIND_KILL` remains the **sole owner of the vanish class**
> (assassination/takedown), because that class can never appear in a snapshot.

Both lanes must therefore stay terminal-capable; the change is which lane owns which class, plus a
rule that a `KIND_KILL` for a body the snapshot still lists does not terminate it on its own (the
snapshot's `dead` must confirm, or the datagram must be the vanish-class one).

The other consequence of this finding: the apply-side comment at `:4707-4712` is **right about the
corpse class and wrong as a general statement** — it says "the SNAPSHOT is the reliable death channel"
without the vanish-class exception, in the same file as `:3668-3671` that documents the exception.

### 4.1 One thing C2 still needs before it can be called done

"Repeated at SnapshotHz" (`:4708-4709`) is asserted, not verified here. If `EF_DEAD` is delta-encoded
change-only, a single lost datagram loses the death permanently — the exact failure mode `KIND_KILL`
was introduced to fix. That is in §6 (U-new-2) and is the deciding runtime observation.

## 5. The exact change to the losing site

**Losing site:** `phase1.cpp:2903-2907`. The claim "a dead=1 snapshot entry is usually never
produced" is refuted by §2.2 for every combat kill, and it is the sentence that seeded the whole
C2 contradiction.

Replace lines `2904-2905` with:

```cpp
// A combat kill leaves a ragdoll in m_EntityManager.m_Entities, so the next capture DOES emit dead=1
// for it ("[Cap] ent=... dead=1 ... captured into the snapshot"). Only an assassination removes the
// victim before the next capture, and that is the case this Life-transition lane exists for.
```

then leave `:2906-2907` ("The host therefore watches each soldier's Life and reports the 0xFFFF
transition …") unchanged — it is still accurate and now has the right justification above it.

**Second, smaller self-contradiction in the same area (cosmetic, one line):**
`phase1.cpp:4762` still logs `"[Mirror] ent=%08X host reports DEAD (es.dead=1, from ai+0x8C)"`, while
`:3610` forbids `ai+0x8C` and the actual source is the health flag / `0x133F550`. Change the tail to
`(es.dead=1, from health flags|is-alive)`. Existing log-scraping oracles that match the literal
`es.dead=1, from ai+0x8C` must be updated in the same commit (see `kill-relay-and-combat-aliases.md`
§A.5, which lists that exact string as an assertion at `:4630`).

## 6. UNPROVEN

Explicitly not established here. Do not cite as fact.

- **U-new-1. Persistence of `dead=1` across ticks.** `[Cap]` dedupes per entity pointer (§1), so the log
  proves one packing per body, not a run of them. How long a corpse stays enumerated (ragdoll lifetime)
  and therefore how many snapshots carry it is unknown.
- **U-new-2. Whether `dead` is repeated on the wire or sent change-only.** The `EF_DEAD` mask bit
  (`netstate.h:180-194`) and the delta encoder were not read in this session. If change-only, one lost
  snapshot loses the death and C2's owner claim is unsafe without an ack/retry.
- **U-new-3. The new predicate on a live-but-unreachable body.** `hpSvc` may come from the entity-keyed
  cache (`CachedHealthForEntity`, 256 slots, `:2808-2825`) when the AI is gone; a recycled address could
  yield another body's service. `HostHpSvcValid` checks the service, not the owner. No run was checked
  for a `dead=1` on a body that was alive.
- **U-new-4. `0x133F550` body.** Its semantics ("`ai+0xB8 & 0xC == 4`, or bit `0x1000` on the `ai+0x5C`
  service with class id `0x5EB03CEC`") are quoted from the mod's comment at `:2802-2803`; I did not open
  IDA for it. The log's `alive=0` on a corpse is the only direct evidence used.
- **U-new-5. The vanish class rates.** `:3955-3956` says 61 vanish-lane lines and zero `[AD]` lines in
  one 6-kill session; I did not re-count that run.
- **U-new-6. Case (b) as a logged fact.** No captured run in `ops/evidence/` or `logs/` shows a *host*
  snapshot carrying `dead=1` for a body the *guest* killed. The claim is by composition through
  `KillGuardEntity`.
- **U-new-7. Case (c) for out-of-world deaths.** Whether drowning/falling bodies are removed from
  `m_Entities` (⇒ vanish class) or left as corpses was never observed.

### Runtime observation that would settle each

| Item | Observation |
|---|---|
| U-new-1 | One run, one kill, log `[Cap] ent=<addr> dead=1` timestamps vs `SnapshotHz`; count packs for one body until it stops. |
| U-new-2 | Capture the wire: either dump `EntityField` mask per snapshot (`EF_DEAD` present on N consecutive ticks?) or log at the receiver each *decoded* entry with `EF_DEAD` set — if it appears every tick, repeated; if once, change-only. |
| U-new-3 | Add a one-line assert: log when `es.dead==1` while `EngineIsAlive(e)` is true — any hit is a false positive from the cached service. |
| U-new-5/6/7 | A two-instance session, guest performs one assassination, one drowning, one melee kill; assert `[Cap] … dead=1` for the melee/drowning victim and `[Relay] objId=… vanished` for the assassination victim. |

## 7. What this means for the file's own comments (summary)

| Site | Claim | Verdict |
|---|---|---|
| `:2904-2905` | "a dead=1 snapshot entry is usually never produced" | **Stale / false for combat kills.** Fix per §5. |
| `:3668-3671` | "the victim leaves m_Entities first, so the live capture never reads 0xFFFF for it" | **Consistent with the evidence** — it is about the vanish class only. Keep. |
| `:4707-4712` | "the SNAPSHOT is the reliable death channel … the live logs show it already reaching the guest" | **True for the corpse class, incomplete as written.** Add the vanish-class exception (C2's real blocker). |
| `:4762` | log text "from ai+0x8C" | **Stale vs `:3610`.** Fix per §5. |
| `kill-relay-and-combat-aliases.md` U4 | "Contradictory comments; did not re-probe" | **Resolved here**: the snapshot carries death; the contradiction was a class conflation. |
