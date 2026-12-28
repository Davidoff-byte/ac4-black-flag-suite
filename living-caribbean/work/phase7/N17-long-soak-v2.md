# N17-v2: 30 minutes with the full settings, on the N20 build

| | |
|---|---|
| **Frozen UTC** | `@UTC@` |
| **Build** | `@ASI@`, sha256 `@ASISHA@` |
| **Pause page** | `@FORGE@`, sha256 `@FORGESHA@` |
| **Checker** | `work/phase6/tools/check_n17.py <run> (unchanged)` |
| **Run script** | `work/phase7/tools/regr_run.sh`, sha256 `@RUNSHA@` |
| **Pinned save** | `work/phase6/saves-pinned/N19-F3-pre` |

Hidden, muted, offline, one copy at a time. Criteria T1-T5 of N17-v1 (oracles/N17-long-soak-v1.md). `regr_run.sh soak`: the ini is work/phase7/release-src/AC4LivingCaribbean-FULL.ini
with only its paths filled in (full_ini.py), no test keys. Six cycles 5 minutes apart: pause page, LB double tap, a frame.
PASS = T1-T5. The Jackdaw is moored, so no fleet fight is expected; real sailing is not covered.
