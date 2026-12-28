# N1-v5: native pause page and LB read, on the N20 build

| | |
|---|---|
| **Frozen UTC** | `@UTC@` |
| **Build** | `@ASI@`, sha256 `@ASISHA@` |
| **Pause page** | `@FORGE@`, sha256 `@FORGESHA@` |
| **Checker** | `work/phase6/tools/check_n1_v3.py <run A> control; work/phase7/tools/check_n1_v4.py <run B> menu; … lb` |
| **Run script** | `work/phase7/tools/regr_run_v2.sh`, sha256 `@RUNSHA@` |
| **Pinned save** | `work/phase6/saves-pinned/N19-F3-pre` |

Hidden, muted, offline, one copy at a time. Criteria are those of N1-v3 (oracles/N1-native-menu-lb-v3.md). Run A = `regr_run.sh control`, checked with the unchanged v3 checker.
Run B = first half of `regr_run.sh page`. The page has 11 items now and its first item is the sea chart, so M5 looks for
`alc_chart` where v3 looked for the old first item; nothing else in the checker changed.
PASS = every line of the control, menu and lb checks.

This version: the same criteria on build N20h (two fixes after krys's session, see N20-v7 and N21-v4).
