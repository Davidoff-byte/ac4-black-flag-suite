# Semantic module registry (AC4 Code-RE)

Authoritative taxonomy source: `bf-coop\subsystem-re\SUBSYSTEMS.json` (27 buckets) + `engine\subsystems\` 22 short maps, mapped to module IDs below at Tier kickoff. Every module requires a frozen question sheet + verifier before research.

| ID | Working domain | Tier | Report | Claims | Status |
|---|---|---|---|---|---|
| S-M01 | Engine core / frame loop / bootstrap / services | 1 | reports/S-M01.md | claims/claims-M01.tsv | done |
| S-M02 | Resources / forge loading / archive I/O | 1 | reports/S-M02.md | claims/claims-M02.tsv | done |
| S-M03 | Entity/world model + streaming | 1 | reports/S-M03.md | claims/claims-M03.tsv | done |
| S-M04 | Actions & animation (ActionKit/Block/Alias, anim sets, IK) | 1 | reports/S-M04.md | claims/claims-M04.tsv | done |
| S-M05 | **Movement + Parkour** (dedicated cross-cutting) | 1 | reports/S-parkour.md | claims/claims-parkour.tsv | done |
| S-M06 | Physics / collision / cloth / ocean grids | 1 | reports/S-M06.md | claims/claims-M06.tsv | done |
| S-M07 | Combat / fight / damage events | 1 | reports/S-M07.md | claims/claims-M07.tsv | done |
| S-M09 | AI / perception / guard behaviour / crowd | 1 | reports/S-M09.md | claims/claims-M09.tsv | done |
| S-M10 | Naval / ships / sailing / forts / boarding | 1 | reports/S-M10.md | claims/claims-M10.tsv | done |
| S-M11 | Missions / Domino / save-load / mission-save state | 1 | reports/S-M11.md | claims/claims-M11.tsv | done |
| S-M12 | Spawning / entity lifecycle / placement (incl. MP spawn) | 1 | reports/S-M12.md | claims/claims-M12.tsv | done |
| S-M17 | Networking / MP replication / sessions (AC4BFMP) | 1 | reports/S-M17.md | claims/claims-M17.tsv | done |
| S-M08 | Weapons / inventory / progression / economy | 2 | reports/S-M08.md | claims/claims-M08.tsv | done |
| S-M13 | UI (menus/HUD/map screen/flash) | 2 | reports/S-M13.md | claims/claims-M13.tsv | done |
| S-M14 | Rendering / graphics / postfx / shaders | 2 | reports/S-M14.md | claims/claims-M14.tsv | done |
| S-M15 | Audio (Wwise PCK/banks/sound packages) | 2 | reports/S-M15.md | claims/claims-M15.tsv | done |
| S-M16 | Input / camera / player-control hand-off | 2 | reports/S-M16.md | claims/claims-M16.tsv | done |
| S-M18 | Remaining SUBSYSTEMS.json buckets mapped at kickoff | 2 | reports/S-M18.md | claims/claims-M18.tsv | done |

## Claim ledger schema (required columns)

`claim_id, module, question_id, claim, status, kind, addresses, function_names, witness, method, date, related_data, notes`

- `status`: `VERIFIED-BINARY` | `VERIFIED-LIVE` | `UNVERIFIED`
- `witness`: exact decomp line/byte range or data record; for UNVERIFIED negatives include METHOD / COVERED / NAMES in `method`/`notes`.
- Every conclusion in a module report must cite claim IDs; verifier re-checks quotes/addresses against fresh trees/IDB/data and rejects tampered copies.
