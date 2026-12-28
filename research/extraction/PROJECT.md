# AC4 Extraction — assets, models, mechanics, logic, systems

- Status: active
- Created: 2026-12-19
- PM session: `ses_d7515a3bfffeGpTtkavj4PqZWi`
- Project root: `D:\Default Project\projects\ac4-extraction` (the `C:\Users\Administrator\Documents\Default Project` junction points here, so all files are physically on D:)
- Target: Assassin's Creed IV: Black Flag (PC). Install path: TBD (T-001). Binaries: `AC4BFSP.exe`, `AC4BFMP.exe`.

## Goal

Extract and document the game's content and how it works, across five domains:

| ID | Domain | What "extracted" means |
|---|---|---|
| D1 | Assets | Forge archive catalog + extracted generic assets: localization, UI, textures, audio, data tables, other raw entries |
| D2 | Models | Meshes, LODs, materials, skeletons, animations: parsed/exported to standard formats with metadata |
| D3 | Mechanics | Gameplay rules and parameters (weapons, damage, health, ships, progression, AI, economy) as machine-readable tables with resolved record ids/hashes |
| D4 | Logic | Scripts/bytecode, entity/component behaviour, mission and state-machine logic: decoded artefacts with address/id witnesses |
| D5 | Systems | Engine/subsystem map: classes, service/property ids, resource pipeline, spawn/streaming, save; each claim tied to evidence |

## Scope

In scope: read-only extraction, format documentation, decoder/parser tooling, catalogues, sample exports, and static RE of `AC4BFSP.exe` and `AC4BFMP.exe` via IDA Pro (the oracle).

Non-goals for M1: shipping gameplay mods, live in-game patching, redistribution of extracted game content, anti-cheat/DRM work.

## Constraints

- Game install is **read-only**: never write, patch or move files under it; never copy the EXEs into the install.
- Never bypass anti-cheat/DRM. Single-player/offline, owned game only.
- Static first; live game launch is a last resort and needs the user's OK.
- Every hash/CRC resolved with the AC4Tweaker dictionary before being called unknown.
- Verify, do not assume: claims carry an artifact (file, command output, IDA address). Label unverified hypotheses as `unverified`.
- **Storage: everything large stays on D:** — user requirement (C: space is tight). Project root is `D:\Default Project\projects\ac4-extraction` (the `C:\...\Default Project` path is only a junction to D:). Put extraction outputs in `extracted/`, scratch/work in `work/`; never write large data to C: temp. Reuse existing AC4 work already on D: (e.g. `D:\AC4-*`, `D:\AC4-RE`) instead of re-extracting.
- Large extracted binaries/archives stay out of git (`extracted/`, `work/` are ignored); commit manifests, reports, small samples and tooling.
- Single-writer rule: PM owns PROJECT.md / PLAN.md / STATUS.md / DECISIONS.md; a worker owns only its `reports/T-xxx.md` and paths allowed in its task card.

## Definition of done — Milestone M1

M1 PASS requires, for **each** domain D1–D5: an extracted deliverable + manifest, and `reports/M1-<domain>.md` with an independent verification that does not rely on "I looked at it":

- **D1 Assets**: catalog of archive entries (id, size, type, resolved name where available); at least one sample per major class re-hashed byte-identical to the source archive entry; extraction command reproduced in the report.
- **D2 Models**: at least one model per major asset type parsed to a standard format with counts (vertices, faces, bones, animations), plus a parser re-read or round-trip check.
- **D3 Mechanics**: at least one full mechanics table extracted to JSON/CSV; record ids/hashes resolved; spot-checks against source bytes and/or a differential live probe.
- **D4 Logic**: at least one logic artefact (script/bytecode/mission/state machine) decoded; every address/ID cross-checked in IDA (`AC4BFSP.exe`; `AC4BFMP.exe` where player/network logic is claimed).
- **D5 Systems**: subsystem map plus class/property/service catalog with resolved names; each claim cites an IDA xref/decompile or a data-file witness.

**FAIL** if any domain has only prose without an extracted artifact + reproducible check, or if verification was done only by the task's own author claiming success without evidence.

The PM-defined wording above is recorded in `DECISIONS.md` (D-003); revise if the user narrows M1.

## Layout

```
PROJECT.md  PLAN.md  STATUS.md  DECISIONS.md  reports/T-xxx.md
extracted/  (git-ignored: decoded content, catalogs)
work/       (git-ignored: scratch)
```
