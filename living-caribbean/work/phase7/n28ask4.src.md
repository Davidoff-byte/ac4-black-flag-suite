# N28-ask-v4: real story questions with the dark panel, at the dock and at the helm

| | |
|---|---|
| **Frozen UTC** | `@UTC@` |
| **Build** | `@ASI@` (N28d compiled with the test commands), sha256 `@ASISHA@` |
| **Pages** | `@FORGE@`, sha256 `@FORGESHA@` |
| **Checker** | `@CHK@ <run> <dock or sea>`, sha256 `@CHKSHA@` |
| **Run script** | `@RUN@ <run> <dll> <forge> <WxH> <dock or sea>`, sha256 `@RUNSHA@` |
| **Pinned save** | `work/phase6/saves-pinned/krys2-after` |

Two runs: 1920x1080 `sea`, 1280x720 `dock`. New since v3: dark panel behind title and text, near-white text, more room under the title, and the B hint
shows the answer that B gives. At the dock two events of story.txt are shown (fever_ship, 4 answers; rosario_4, the longest text) without their consequences;
at sea the first question that opens by itself.

| | PASS when |
|---|---|
| Q1 | every question that was opened was drawn |
| Q2 | every answer has a visible row with text (4 and 2 at the dock) |
| Q3 | the text is not higher than its field |
| Q4 | the dark panel is on the screen and ends above the answers |
| Q5 | B gives the last answer, A the first; at sea one opens by itself and is answered |
| Q6 | the game goes on, nothing is lost |

By eye, not scored: contrast of the text, the panel's edges around title and text, the words beside B.
