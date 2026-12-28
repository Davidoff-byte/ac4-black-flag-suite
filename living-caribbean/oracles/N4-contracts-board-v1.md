# N4-v1 — Contracts board on the native "living caribbean" pause page

| | |
|---|---|
| **Frozen UTC** | `2026-12-21T19:38:30Z` |
| **Status** | PENDING (no run yet) |
| **Build** | CORE-V5-N4 `work/phase2/build-cache/AC4LivingCaribbean-CORE-V5-N4-4fb4c945.asi`, sha256 `4fb4c945e7fd159ef2acf5c1ac278754891db4bf3bf0a68a7f3de91d6ad0da6b` |
| **Forge** | `work/phase6/ui/out-solo-v2/Mods/LivingCaribbeanUI/DataPC_LivingCaribbeanUI.forge` sha256 `9c9f22f0…0b05` (built by `build_ui2.py --page MenuPausePastOptions-v2.as`; combo variant `out-mapcreator-v2` `9443afaa…bc46`) |
| **Checker** | `work/phase6/tools/check_n4.py <run>` |

## Change under test
The page gains three items: accept contract (`alc_contract_accept`), refuse contract (`alc_contract_reject`), abandon
contract (`alc_contract_abandon`). With `[Native] Enable=1 Menu=1 Contracts=1` the native menu hook turns each into the
O4 director's own key edge (`Feature_InjectKeyEdge`: ACCEPT, new REJECT = 5, ABANDON). REJECT drops the first valid
offered offer (`contracts_reject`); the director generates a fresh set when none is left. O4 Enable as in the O5-v4-2
config. Hotkeys unchanged.

## Run G (pilot only, krys not needed; best near soldiers so an accept can bind a target)
Pause → living caribbean → refuse contract → accept contract → abandon contract → back → exit. The run script logs
`menu <id>` per press and `exit`.

## Criteria
K1 native_config once, menu 1 + contracts 1 · K2 every press logged once as menu_cmd (≥ 3) · K3 each menu_cmd is
answered next by its own O4 event (accept → accept|error, refuse → reject|error, abandon → fail|error) · K4 ≥ 1
contracts_reject · K5 an accept took an offer or was refused for "no eligible soldier" · K6 exit, no crash.
Never edit after results; publish v2 instead.
