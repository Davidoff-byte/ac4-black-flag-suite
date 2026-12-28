# Status and roadmap

State on **2026-12-21**. "Proven" means it was seen working in the game with a recorded result. "Built" means it compiles
and nothing more.

## At a glance

| Part | Proven in game | Not proven yet |
|---|---|---|
| Map Studio and creator | moved objects, own maps, travel boats, a full quest with goals and reward | several new maps' lists, water you can swim in, ships on own maps |
| Co-op v2 | two copies on one PC: bodies, guards, kills, ships, boarding, weather | two PCs over the internet (one run, **failed**), the newest SDK branch as a whole |
| Living Caribbean | the rules and bookkeeping of four features, with overlay messages | any effect on the game world: spawned hunters, real rewards, the game's own menus |
| Outfit Studio | recolour, remove, new shop slots | adding pieces with another skeleton (**crashes**, the exporter refuses it) |
| Combat, graphics, weapons, hot-swap | working | single options are marked in their notes |
| Healing | working in its test copy | the points marked `[U]` in its notes |
| Rope dart | swing works, in cities too | beam mode is parked |
| Blunderbuss | working, in the owner's main install | |
| Mission script patches | two test packs passed | three packs on real missions have not been run |

## Living Caribbean

**Done.** Build CORE-V3E, and CORE-V3C for contracts. These passes cover a **tracking layer**. The build writes nothing
into the game: a "hunter" is a person who was already nearby, rewards are the mod's own credits, and guards and forts do
not react. The [README](../living-caribbean/README.md) lists what each feature does and does not do.

| Feature | Card | Result |
|---|---|---|
| Wanted: Live Manhunt | O2-v4 | PASS |
| Nemesis Captains | O3-v5 | PASS |
| Infinite Contracts | O4-v2 | PASS (on CORE-V3C) |
| Empire of the Brotherhood | O5-v4 | PASS |
| Text in the game's own HUD | P5c-v1 | **FAIL**: no safe place to call it from was found |

**Now: CORE-V5**, which starts connecting the features to the game's own systems. All of it is built. **None of it has run in the
game.** Build and test in this order:

1. **N1**: our page in the pause menu, and reading the LB button.
2. **N2**: sea captains, read only. Watches how each boarding ends.
3. **N3**: how often hunter ships come when you are wanted. First read, then change one value.
4. **N4**: accept, refuse and abandon contracts from the pause page.
5. **Followers**: a route was found, nothing is built. First question: is the assassin template loaded outside Tulum?
   See [followers-route](../living-caribbean/work/phase6/followers-route.md).
6. **Captains who come back with a bigger ship**: not started.

**Blocked.** These need new research before anyone writes code:

- bounty hunters on land (the game's wanted system was only found to spawn ships)
- lowering heat by silently killing a special target
- contracts through the pigeon coop
- text in the game's own HUD
- a native "assassin group" on LB

The evidence is in [NATIVE-RE-FINAL-VERDICTS](../living-caribbean/work/phase5/re/NATIVE-RE-FINAL-VERDICTS.md).

This part is still being worked on, so the copy here is a snapshot from the evening of 2026-12-21. The `.asi` builds and
menu forges named in the test cards are not included. You build your own, and their hashes will differ.

## Co-op

Code is in [`Davidoff-byte/AC4Coop`](https://github.com/Davidoff-byte/AC4Coop). Start with `START-HERE.md` on the branch
`docs/handoff-2026-12-18`.

| Branch | Use |
|---|---|
| `rewrite/v2` | stable base, what `coop/` points to |
| `feat/coop-sdk` | newest code and the SDK, 32 commits ahead |
| `feat/movement-sdk` | movement and animation, 11 commits that are in neither of the others |
| `main` | old, do not use |

In order:

1. Merge `feat/coop-sdk` and `feat/movement-sdk` into `rewrite/v2`. Run the gates, then the scenarios S-shipped and
   S-sea-defaults on the merged build.
2. Run two PCs again (E4 run 2). In run 1 the link held and ships were good, but combat was rough and the guest crashed
   when both players boarded one ship.
3. Live-test what is built but off: `ShipLook`, `ShipDamage`, `ShipCripple`, `ShipReentry`, `ReplicaDieContext`,
   `PuppetWeaponMeshSwap`, `CivKeepPaired`, and co-op classes C3 to C5.
4. Find the cause of two open bugs: the partner's body drifts on ledges, and the guest once froze for 21 seconds after a
   teleport.

Four commits that make co-op run beside Community Patches (branches `compat/kamzik-*`) are only on the owner's PC.

## Map Studio

1. Run the first tests of the newer maps (Hideout, Principe, Caribbean Sea) and the pond test.
2. Quest gaps: "you were seen" as a fail condition, targets in patrols of several people.
3. Ships on own maps (there is an untested lead).
4. Smaller mods. They are 0.9 to 1.7 GB now.
5. More quest goals: follow, escort, talk.

Details: [HANDOFF-2026-12-16](../map-studio/docs/HANDOFF-2026-12-16.md).

## Good first tasks

- Build one plugin from this repo and fix the build script if a path is wrong. No one has done this from this tree yet.
- Replace the owner's hard-coded folders with parameters or environment variables.
- Read the ActionPlayerDrink flag live for healing. It is one log line: see [HEALING-RE](../healing/HEALING-RE.md).
- Take one row of the [gap register](../research/code-re/reports/GAP-REGISTER.md) and close it.
- Port the co-op unit tests and the Rust tests to a CI job. Neither needs the game.

## Documents that are out of date

| Document | What is wrong |
|---|---|
| `map-studio/README.md` | says a changed forge loading in the game is unverified. It has since been proven. |
| `outfit-studio/README.md` | says new object ids are unverified in game. New slots have since been proven. |
| `living-caribbean/PLAN.md`, `ARCHITECTURE.md` | written before the first build. Good for the design, not for the status. |
| `living-caribbean/work/STATUS.md` | ends before CORE-V5. The cards N1 to N4 are newer. |
| older co-op notes that say "1.05" | same executable as 1.08 |

## Decisions for the owner

- A licence for our own code. Until there is one, nobody outside has permission to reuse it.
- `BF-RW` access for collaborators, and a licence from its author.
- Whether any of this becomes public: [RELEASE-CHECKLIST](RELEASE-CHECKLIST.md).
