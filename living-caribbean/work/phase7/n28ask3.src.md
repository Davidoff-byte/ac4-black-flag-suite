# N28-ask-v3: our own question in the game's choice window

| | |
|---|---|
| **Frozen UTC** | `@UTC@` |
| **Build** | `@ASI@` (N28c compiled with the test commands), sha256 `@ASISHA@` |
| **Pages** | `@FORGE@`, sha256 `@FORGESHA@` |
| **Checker** | `@CHK@ <run>`, sha256 `@CHKSHA@` |
| **Run script** | `@RUN@ <run> <dll> <forge> <WxH>`, sha256 `@RUNSHA@` |
| **Pinned save** | `work/phase6/saves-pinned/krys2-after` |

Hidden, muted, offline. Two runs: 1920x1080 and 1280x720. Story and fleets are off: only the window is tested. The shared settings are put back to the byte.
Three questions in one session, answered with down + A, with B, and with A.

| | PASS when |
|---|---|
| A1 | the game opened the window three times |
| A2 | our four answers are sent each time and all four rows are visible with their own text |
| A3 | the text is not higher than its field |
| A4 | the answers that came back are 1, 3 (B = the last), 0 |
| A5 | no answer was lost, and the window never failed to show |
| A6 | the player update runs on after the last one (60+ updates between two pictures 4 s apart), and the game is alive |

By eye, not scored: title, text and all four answers readable and inside the window at both sizes; the pause menu normal afterwards.
