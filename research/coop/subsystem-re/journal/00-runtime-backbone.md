# 00 — Runtime backbone (G2, first slice)

> **Scope.** A mechanical census, not class reading. Question: *which process-wide objects does the
> engine actually create, and what class is each one?* Static only (decompiled corpus + on-disk PE +
> gamedb index). Class-by-class slot reading was deliberately not done.
>
> Inputs: `RUNTIME-HANDOFF.md` G2, `ENGINE-FACTS.md` E1/E2/E7/E15, `data/id_names.tsv` (6,342 records),
> `bf-coop/logs/ai/vt_class_map.txt` (3,246 vtable rows). Frame cross-reference:
> `data/frame_tasks.tsv` (written by the G1 agent while this slice ran — it *is* present).

**Result.** 9,186 globals receive an assignment somewhere. **63** functions both install a vtable and
publish the object into a global (the singleton-ctor signature). **105** further globals are filled by an
alloc-then-construct path, and **46** are fields of another global that receive `this`. After classifying
every candidate and merging duplicate ctor variants: **69 rows — 43 `singleton`, 10 `manager-owned`,
16 `per-object` (dropped, listed at the end)**. All five calibration globals are present; the four that
have classes are named correctly.

---

## 1. The boot path is `::Engine::Init` = `FUN_0047F950`

`part_00005.c:16135-16242`. Proven, not inferred: its first statement calls the scope timer with the
literal `"::Engine::Init"`, and its 31 direct callees include the dispatcher initialiser, the class
registrar and every one of the "engine block" constructors.

| global | size | ctor | what it is |
|---|---|---|---|
| `0x02ABEBF0` | `100*4` | `FUN_0046B210` | `+0x40` is a linked list walked at the end of Init (each node vcalled at `[v+4]`) |
| `0x02ABEC00` | `0x1B08` | `FUN_0045F2A0` | **engine block**; the frame-task function pointers are stored into it (`+0x15E8`, `+0x16B8`, …), see `data/frame_tasks.tsv` |
| `0x02ABECBC` | `0x770` | `FUN_0047F6D0` | **component block**, vtable `0x01E445A8` — owns the camera/content/domino set (§2) |
| `0x02AC2998` | `0x21C0` | raw (`FUN_004061F0`) | large scratch/universe block (no ctor call in Init) |
| `0x02ABEAC4` | `0x48` | `FUN_00450EA0` | global event dispatcher (E12; no vtable) |
| `0x02AC3FB0` | descriptor size | `FUN_00A359C0` in `FUN_007F2130` | fire manager, ticked by task 14 (§3) |
| `0x02AC08C0` | `0x40` child | `FUN_00A19C20` (from `RegisterClasses`) | online manager, ticked by task 15 (§3) |

Init also calls 31 subsystem initialisers (`FUN_0044B950`, `FUN_005A1770`, `FUN_00630C50`, `FUN_007A6990`,
`FUN_0067A570`, `FUN_007D06B0`, `FUN_00521580`, …) whose globals are in `data/singletons.tsv` when they
publish a class instance; the rest publish none and are out of scope for this slice.

### 2. The `0x770` component block is one object with fourteen members

`FUN_0047F6D0` is a constructor of a 0x770-byte object, vtable `0x01E445A8` (not in the registry and not
a class record — see UNRESOLVED). Disassembly (`bdis 0x0047F6D0`, `lea ecx,[esi+off]` before each call)
proves every member is constructed **in place**:

| off | ctor | class (from the census) |
|---|---|---|
| `+0x08` | `FUN_00647CF0` | CameraProxy |
| `+0x60` | `FUN_00505BE0` | UNRESOLVED (0x1F0-byte member; has C++ containers) |
| `+0x250` | `FUN_004F0170` | not a census candidate |
| `+0x290` | `FUN_00502550` | CameraTransitionManager |
| `+0x2B4` | `FUN_0058A300` | ContentManager (0x240, gap is exactly 0x240) |
| `+0x4F4`, `+0x560` | `FUN_006687F0` | 0x20-byte helper, two instances |
| `+0x514` | `FUN_00694260` | CinematicPostEffectsManager |
| `+0x53C` | `FUN_00613A40` | CinematicCameraManager |
| `+0x554` | `FUN_007A6700` | GamerCollection |
| `+0x580` | `FUN_00648130` | DominoManager |
| `+0x6F0`, `+0x6F8` | `FUN_00547540`, `FUN_00776840` | not census candidates |

**Consequence for co-op:** these globals are *aliases into one process-wide block*, not independent
allocations. Rebinding one (e.g. to a synced copy) detaches it from its owner and from its sibling
pointers. `FUN_0047F6D0`'s twin ctors (`FUN_006165F0`, `FUN_007A8230`) create standalone instances of two
of the same classes; a later standalone instance overwrites the alias, which is why the emit keeps the
manager-owned row and takes the class name from the twin.

The same pattern repeats once more: `FUN_00FFC490` builds a 0x94-byte object, vtable `0x0268AF20`, with
**ProjectileFactory at `+0x10`** and **DamageData at `+0x70`** (`bdis 0x00FFC490`: `lea ecx,[esi+0x10]`,
`lea ecx,[esi+0x70]`).

---

## 3. The census table — 53 live rows (43 singleton + 10 manager-owned)

Full machine-readable set, including the 16 dropped rows and the `owns`/`refs`/`evidence` columns:
**`data/singletons.tsv`**. `refs`/`readers` are textual corpus counts; **they are a lower bound** — the
decompiler drops ECX-based reads of globals (E12), so a low count never means "dead".

| global | init_fn | class | class id | kind | note |
|---|---|---|---|---|---|
| `0x02ABE524` | FUN_004151a0 | `UNRESOLVED` | - | singleton | lazy getter (DAT==0 guard) for the 0xA8 class of vt 0x01E401F8 |
| `0x02ABE594` | FUN_0041d130 | `UNRESOLVED` | - | singleton | same class as 0x02ABE524; ctor self-registers |
| `0x02ABEAC4` | FUN_00450ea0 | `UNRESOLVED` | - | singleton | event dispatcher, raw 0x48 alloc, no vtable |
| `0x02ABEBA0` | FUN_010a4180 | NavalManager | AC23FDEE | singleton | triple (also 0x02ABEBA4/0x02ABEBA8) |
| `0x02AC08C0` | FUN_00a19c20 | `UNRESOLVED` | - | singleton | Online manager; built in `::System::ObjectModel::RegisterClasses`; ticked by task 15 |
| `0x02AC0BC4` | FUN_004ef880 | GlobalNavigationManager | EB1C5938 | singleton | |
| `0x02AC168C` | FUN_005638c0 | AccomplishmentManagerDLCAddon | 1F838AD4 | singleton | |
| `0x02AC1694` | FUN_0054f640 | `UNRESOLVED` | - | singleton | 14 refs / 6 readers |
| `0x02AC1E08` | FUN_00602ff0 | DataLayerManager | 338CDC20 | singleton | |
| `0x02AC1E7C` | FUN_0061c420 | WhiteRoomManager | DC648C1F | singleton | |
| `0x02AC1F70` | FUN_0066e660 | Universe | 98435A63 | singleton | `FUN_005f1700(0x83B,0,0x98435A63)`; ticked by task 8 |
| `0x02AC2990` | FUN_00734e30 | CameraFXInterface | 4B398318 | singleton | |
| `0x02AC3FB0` | FUN_007f2130 | `UNRESOLVED` | - | singleton | fire manager, descriptor `PTR_PTR_027BE478`; ticked by task 14 |
| `0x02AC40F0` | FUN_0080dfb0 | `UNRESOLVED` | - | singleton | **8,759 reading functions** — scope-timer/allocation accounting interface |
| `0x04DD5EDC` | FUN_00a09170 | `UNRESOLVED` | - | singleton | 0x3C-byte boot object, vt 0x025A52B0 |
| `0x04DD992C` | FUN_00a36900 | `UNRESOLVED` | - | singleton | **global LCG random source** `seed*0x19660D+0x3C6EF35F`, 1,410 refs |
| `0x04DE3790` | FUN_0151afc0 | UnderwaterSharkManager | 21A38576 | singleton | lazy get-or-create inside NavalManager ctor |
| `0x04DE6D48` | FUN_010fb750 | GamePlaySettings | 91831427 | singleton | 1,803 refs / 862 readers |
| `0x04DE91CC` | FUN_01184460 | UiInfoRepository | 85674589 | singleton | 92 readers |
| `0x04DECBE0` | FUN_0127b0e0 | `UNRESOLVED` | - | singleton | 66 refs / 40 readers |
| `0x04DED358` | FUN_012b1940 | TitleMenu | CCA336D1 | singleton | |
| `0x04DEEDD0` | FUN_012ffe20 | HuntingManager | 4090DE85 | singleton | |
| `0x04DEEDDC` | FUN_013089c0 | PlayerProgressionManager | 9713A15F | singleton | 683 refs / 254 readers |
| `0x04DEEDE0` | FUN_013096d0 | SoundAmbiencePlayer | 0750F4EA | singleton | AUDIO-012 calibration |
| `0x04DF04A8` | FUN_01340810 | AnimusDatabase | 5BEA3ED5 | singleton | |
| `0x04DF1EE4` | FUN_01383db0 | SoundFwallaManager | 2A0FF3E2 | singleton | |
| `0x04DF1EE8` | FUN_01383f60 | UIMemoryContext | A9183D94 | singleton | |
| `0x04DFA388` | FUN_01473130 | OnlineUniverseComponents | F10BE53F | singleton | NET_MP-015 calibration |
| `0x04DFB174` | FUN_014e3430 | MapIconManager | A94CDBFC | singleton | 188 refs / 94 readers |
| `0x04E0442C` | FUN_0151e810 | GameStatsManager | F05C4CDC | singleton | |
| `0x04E16E60` | FUN_01706540 | HarpooningZoneManager | 261164C7 | singleton | |
| `0x04E18A60` | FUN_0177e2f0 | MapContext | DF0A838D | singleton | |
| `0x04E1A6CC` | FUN_017c7e30 | AssassinSoundManager | 9432706E | singleton | |
| `0x04E1A6D0` | FUN_017bd790 | UIPOIContext | 4C693CDD | singleton | |
| `0x04E1B464` | FUN_017eff00 | GlobalTimerManager | 62444E70 | singleton | |
| `0x04E1B940` | FUN_017ecdf0 | E3MenuFireComponent | E99D8CCD | singleton | |
| `0x04E1CC54` | FUN_018276e0 | CodeNoirDLCAddon | E319C61B | singleton | 320 refs / 73 readers |
| `0x04E267E4` | FUN_019c3280 | PresentDayManager | 676E7A4F | singleton | |
| `0x04E2727C` | FUN_019eea10 | GlobalWorldUpgradeManager | ED392A9C | singleton | |
| `0x04E38AC4` | FUN_01b49670 | AssassinContractManager | 7BED5700 | singleton | global unread in corpus |
| `0x04E3B958` | FUN_01be5780 | UIWheelContext | FC0D5E3D | singleton | |
| `0x04E3C820` | FUN_01c3f820 | EconomicSystemSettings | C2F2E93E | singleton | |
| `0x04E3D9D0` | FUN_01c7ef90 | NavalUniverseManager | A02909AE | singleton | NAVAL-028 calibration |
| `0x02ABE4D0` | FUN_00647cf0 | CameraProxy | E3E1653A | manager-owned | block `0x01E445A8 +0x08` |
| `0x02ABE4D4` | FUN_0058a300 | ContentManager | 69F8F3D2 | manager-owned | block `+0x2B4` |
| `0x02ABE588` | FUN_00505be0 | `UNRESOLVED` | - | manager-owned | block `+0x60` |
| `0x02ABE58C` | FUN_00502550 | CameraTransitionManager | 7D3BB0A2 | manager-owned | block `+0x290` |
| `0x02ABEB78` | FUN_00694260 | CinematicPostEffectsManager | A9080DD8 | manager-owned | block `+0x514` |
| `0x02AC08A0` | FUN_00648130 | DominoManager | ABAB9139 | manager-owned | block `+0x580` |
| `0x02AC08B0` | FUN_007a6700 | GamerCollection | 98015D41 | manager-owned | block `+0x554` |
| `0x02AC08B4` | FUN_00613a40 | CinematicCameraManager | BBBFAC68 | manager-owned | block `+0x53C` |
| `0x04E1E2D0` | FUN_01883520 | ProjectileFactory | 37C0B588 | manager-owned | block `0x0268AF20 +0x10` |
| `0x04E259B8` | FUN_019b4410 | DamageData | 314AECEE | manager-owned | block `0x0268AF20 +0x70` |

---

## 4. Frame-task → backbone (cross-referenced with `data/frame_tasks.tsv`)

| task | name | global | class | status |
|--:|---|---|---|---|
| 8 | `Engine::UniverseComponentStep` | `0x02AC1F70` | Universe | **proven**: frame_tasks thunk `mov ecx,[0x2AC1F70]; jmp 0x651040` |
| 9 | `Engine::DominoStep` | `0x02AC08A0` | DominoManager | **proven**: frame_tasks functor manager arg = `DAT_02ac08a0` |
| 14 | `Fire::FireStep` | `0x02AC3FB0` | fire manager (`UNRESOLVED`) | **proven**: frame_tasks functor manager arg = `DAT_02ac3fb0` |
| 15 | `Online::UpdateOnline` | `0x02AC08C0` | online manager (`UNRESOLVED`) | **proven**: frame_tasks body `mov ecx,[0x2AC08C0]` |
| 17, 18 | `Ai::UpdateCamera` ×2 | `0x02ABE4D0` | CameraProxy | **proven**: frame_tasks functor manager arg = `DAT_02abe4d0` |
| 22 | `Engine::StepDispatchEvents` | `0x02ABEAC4` | dispatcher | **proven**: E12 + frame_tasks thunk bytes |
| 24 | `Sound::Update` | — | unknown | the task calls `FUN_005A6120` only; **no global is proven to be its manager** |
| 26 | `Ai::AccomplishmentManagerUpdate` | — | unknown | virtual slot `[eax+0x38]`; the owner object is not identified |

Everything else in the task list ticks something that is **not** a global manager: graphics (#2–5, #27),
engine latches (#1, #7, #10, #11, #19, #20), AI/anim/cinematic (#16, #21, #23, #25) and the end-of-frame
passes (#28). That is a negative worth keeping: the frame pipeline is *thin* — it touches only six of the
69 globals directly, and all of the gameplay managers in the table are therefore reached through
subsystem code, not through a dedicated frame task.

**Load-bearing ranking** (reader functions; corpus lower bound): `0x02AC40F0` (8,759) ≫ GamePlaySettings
(862) > PlayerProgressionManager (254) > MapIconManager (94) ≈ UiInfoRepository (92) > NavalManager (90).
`0x02AC40F0` is the single most-referenced non-stack global in the binary: its ctor installs vtable
`0x01E74B20` at `+4`, and call sites use `*[obj]+0x2C` with a name string (e.g. `"::Physic::Init::Thread"`),
`*[obj]+0x30` to close a scope, and `*[obj]+0x14(ptr,size)` — a scoped profiler plus allocation-accounting
interface, not a gameplay manager.

---

## 5. ORACLE

| calibration | expected class | found | verdict |
|---|---|---|---|
| `0x02ABEAC4` | event dispatcher (E12) | present, `singleton` | **PASS** — but it is *not a class*: raw 0x48 alloc, no vtable store. Name is N/A, not missed |
| `0x04E3D9D0` | NavalUniverseManager | `NavalUniverseManager` id `A02909AE` | **PASS** |
| `0x04DFA388` | OnlineUniverseComponents | `OnlineUniverseComponents` id `F10BE53F` | **PASS** |
| `0x04DEEDE0` | SoundAmbiencePlayer | `SoundAmbiencePlayer` id `0750F4EA` | **PASS** |
| `0x02ABE4D0` | CameraProxy (camera bucket) | `CameraProxy` id `E3E1653A` | **PASS** |

The four class-bearing calibration globals resolve to exactly the names the source journals gave, from an
independent path (vtable → `vt_class_map.txt`). `class_id` equals `crc32(name)` in every named row (E7).

---

## 6. UNRESOLVED — and what would settle each

| item | why unresolved | what settles it |
|---|---|---|
| `0x01E445A8` — the 0x770 component block | vtable absent from `vt_class_map.txt`; slot 5 is not a descriptor getter; no class record | decompile/id the class from its dtor `FUN_0047F7E0` + the 14 member types, or read the object's type at runtime |
| `0x02ABEAC4` dispatcher class name | object is a plain 0x48 alloc with embedded locks/vectors, never installs a vptr | nothing to name — it is a struct, not a class |
| `0x02AC40F0` profiler/accounting interface | vtable `0x01E74B20` not in registry; ctor `FUN_0080DFB0` stores vptr at `+4` | find the IDA symbol for `0x01E74B20`, or break on `+0x2C` and read the scope stack |
| `0x04DD5EDC` 0x3C boot object | vt `0x025A52B0` unnamed; no record | IDA name for the vtable; its first slot use at `FUN_0041D130` (`(**(code**)*DAT_04dd5edc)(x)`) |
| `0x04DD992C` RNG | the 8-byte holder has no vtable; class record not linked | IDA xref on the LCG constant `0x19660D`; `FUN_00A36900` is its only writer |
| `0x02AC08C0` online manager | parent object stores a child pointer at `+0`, no vptr of its own | `FUN_00A19B30`'s vtable (the 0x40 child) |
| `0x02AC3FB0` fire manager | descriptor `PTR_PTR_027BE478` is not an E1 record (`+0x18` is not size-shaped) | pass the descriptor to `FUN_00a359c0` at runtime, or map `0x027BE478`'s vptr `0x01E72880` |
| `0x01E401F8` (globals `0x02ABE524`, `0x02ABE594`) | 25-slot table, not in registry, slot 5 is not a getter; the class is a 0xA8 manager with two aliases | IDA name for the table; its `Clone` slot and the record whose size is 0xA8 |
| `0x02ABE588` member at `+0x60` | 9-slot? table `0x01E4A344`, unnamed, 0x1F0-byte member | IDA name; its ctor's two intrusive lists (`FUN_00F1903A(0x20)` nodes) identify the container type |
| 8 further unnamed tables | `0x01E4A000`…`0x01E6DBF8`, `0x0259xxxx`, `0x0269C628` etc. are record-less engine classes | bulk: map every `vt_class_map` gap with an IDA symbol map; this is the cheapest next step |

**Naming method, stated honestly.** A name is only written when one of these holds: (a) the vtable is in
`vt_class_map.txt`; (b) the class record's `factory` field *is* the ctor; (c) a unique record's factory
function calls the ctor. No name was inferred from the global's neighbours or from a string guess. Rows
where none holds are `UNRESOLVED` and carry the vtable so a later pass can fill them in.

---

## 7. Negatives — classified `per-object` and dropped (16)

These publish a global, but the global is a *last-instance* alias, not a manager. Evidence class in
`data/singletons.tsv`:

- **spawned after an allocation in a spawner** (each call makes a new instance): `0x04DD2BB8`,
  `0x04DD2BBC`, `0x04DD2FD4`, `0x04DD2FE8`, `0x04DD350C` (all `FUN_009BE880` allocates 0x20/0x28/0x70 then
  ctors, `part_00062.c:12209/12294/12406`), `0x04DD96AC`, `0x02AC17BC`, `0x02ACE680`,
  `0x04DE378C` OnlineConnectionManager (`FUN_01486F40` allocates 0xD0 per connection, no null guard).
- **record factory *is* the ctor** (the class is made on demand, never boot-created): `0x04DF5138`
  UIManagerDLCAddon, `0x04E07F88` DemoPressStartFireComponent, `0x04E15B2C` UIDistrictContext,
  `0x04E23018` MaterialSoundsManager.
- **global never read outside its own ctor/dtor**: `0x02ACB45C`, `0x04E3775C` NavalContractManager.
- **boot token, not a manager**: `0x02AC08AC` — an 8-byte object allocated inside
  `::System::ObjectModel::RegisterClasses` (`FUN_00467B40`, `part_00005.c:13-17`).

`DamageData` looked like a per-hit object but is `manager-owned` inside a 0x94-byte block
(`FUN_00FFC490`, `+0x70`) — the disassembly, not the name, decided it. This is the case that shows why
`lea ecx` had to be checked rather than trusting the C text.

---

## 8. Reproduction

| script | what it does |
|---|---|
| `data/backbone_scan.py` | splits the corpus into functions; finds (vtable store + `DAT = this`), alloc-init globals, and `*(global+off)=this`; writes `backbone_scan.json` |
| `data/backbone_resolve.py` | name resolution experiments (registry / slot-5 getter / factory) |
| `data/backbone_build.py` | joins scan + `id_names.tsv` + `vt_class_map.txt` + gamedb call edges; writes `backbone_rows.json` |
| `data/backbone_refs.py` | per-global textual reference and distinct-function counts; writes `backbone_refs.json` |
| `data/backbone_emit.py` | applies the kind rules + the verified composite offset table; writes `data/singletons.tsv` |

Run order: `backbone_scan.py` → `backbone_build.py` → `backbone_refs.py` → `backbone_build.py` →
`backbone_emit.py`. All read-only; no game process, no IDA session.

---

## 9. Twelve-line summary

```
1  Engine::Init is FUN_0047F950 (its own string); it builds the whole backbone in one pass.
2  It allocates the 0x1B08 engine block (0x02ABEC00) that holds the frame-task pointers.
3  It allocates a 0x770 component block at 0x02ABECBC (vt 0x01E445A8) whose 14 members are managers.
4  CameraProxy, ContentManager, DominoManager, Cinematic(Camera|PostEffects)Manager live inside it.
5  Those globals are aliases into that block, not independent singletons — co-op must not rebind them blindly.
6  A second 0x94 block (vt 0x0268AF20) owns ProjectileFactory (+0x10) and DamageData (+0x70).
7  Only six frame tasks touch a global: Universe, Domino, Fire, Online, CameraProxy, event dispatch.
8  Universe = 0x02AC1F70 (id 0x98435A63), ticked by task 8; Online manager = 0x02AC08C0, task 15.
9  Fire manager = 0x02AC3FB0, task 14; dispatcher = 0x02ABEAC4, task 22; camera = 0x02ABE4D0, tasks 17/18.
10 Load-bearing: 0x02AC40F0 (8,759 readers, profiler+allocation accounting), GamePlaySettings (862),
11 PlayerProgressionManager (254), MapIconManager/UiInfoRepository (94/92), NavalManager (90).
12 69 rows: 43 singleton, 10 manager-owned, 16 per-object; 5/5 oracle globals present, 4/4 names correct.
```
