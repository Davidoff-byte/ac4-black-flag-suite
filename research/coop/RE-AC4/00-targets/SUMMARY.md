# RE-AC4 target survey — summary

Eight subsystem files sit in this directory. Each one lists the candidate functions found
by string-and-caller mining of the BF4 SP corpus
(`C:\Users\Administrator\bf4_re\sp_src\.gamedb\index.sqlite`), scored 1–3 on how directly
the function serves a co-op feature. This page is the index: how many candidates each file
holds, and the one function worth reading next in each.

## Candidate counts

| Subsystem | File | Candidates |
|---|---|---:|
| Input / pad ownership | `input.md` | 28 |
| AI perception & targeting | `ai-targeting.md` | 38 |
| Entity identity / handles | `entity-identity.md` | 33 |
| Animation & actions | `anim-action.md` | 32 |
| Mission & save state | `mission-save.md` | 31 |
| World streaming / relevance | `world-streaming.md` | 32 |
| Physics & character controller | `physics-char.md` | 32 |
| Multiplayer netcode (MP exe) | `mp-netcode.md` | 28 |
| **Total** | | **254** |

## Most promising next function per subsystem

| Subsystem | Next target | Why |
|---|---|---|
| Input / pad ownership | `0x00A07F20` — the SP input merge | It is the single place where all pads are folded into one local player state, so pad→player ownership (the thing that decides which input drives which body) can only be re-pointed here. **Currently being verified against the binary** — this is the project's overall next target. |
| AI perception & targeting | `0x006626C0` — `Ai::UpdatePerceptionManager` | The perception entry: if a peer's puppet is to be *seen* rather than merely replicated, the AI's belief about it has to be written through this update, not through the transform stream. |
| Entity identity / handles | `0x00A200D0` — real body behind `GetObjectID` | Handle→object identity is what every other subsystem keys on; the thunk (`0x9F0B50`) hides the actual id derivation, and without it no two peers can agree on which entity is which. |
| Animation & actions | `0x0065DCB0` — callee of `SetTargetAction` | `0x006625D0` is the public "start this action" entry but only forwards; the evaluator/action pair is written here, which is the exact state a remote action has to reproduce. |
| Mission & save state | `0x007896B0` — `MissionSaveData` | A serialiser is a ready-made schema for mission state: reading it hands over the full field list that would otherwise have to be reconstructed node by node. |
| World streaming / relevance | `0x00803E50` — the unload dispatcher | Every resource type funnels its teardown through this one dispatcher (~40 type-specific callees), making it the only practical choke point for "do not unload what the peer still sees". |
| Physics & character controller | `0x0044C220` — `PhysicWorldUpdate` / `UpdateBroadphase` | The world step is where a second character capsule's contacts are actually solved; anything done at the controller level is overwritten here each frame. |
| Multiplayer netcode (MP exe) | `0x004BF90E` — the replication message table | ~40 `S2C_`/`C2S_`/`M2All_` names, hashed to opcodes: it is the game's own replication vocabulary, so it both documents what AC4 already syncs and provides a template for our own messages. |

## Caveats

* Addresses in these files are **absolute VAs** (image base `0x400000`). Two legacy entries,
  `0x00344CF0` and `0x0039B8D0`, are RVAs and are corrected to `0x00744CF0` / `0x0079B8D0`
  — see `../10-core/address-unit-audit.md` (as-given values in older docs are a
  documentation slip, not a live code bug).
* Candidate scores are evidence-strength, not implementation order: a score-3 function may
  still be a dead end once the body is read.
* `mp-netcode.md` draws on the MP executable, whose address range (`0x4B0000`–`0x7xxxxx`)
  differs from SP; do not mix its addresses with SP ones.
