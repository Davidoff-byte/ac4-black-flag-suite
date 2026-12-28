# PROJECT - AC4 Living Caribbean

One-line: a single-player Black Flag mod that turns the Caribbean into a living, reactive world of hunters, persistent rival captains, generated contracts and shifting faction control.

## Vision

Assassin's Creed IV: Black Flag (Steam, single-player, offline) with a shared "Director" core that watches what the player does and reacts: notoriety brings tailored manhunters, defeated or escaping enemies grow into persistent Nemesis captains, contracts appear from a rumor mill of world targets, and forts/colonies/convoys change hands in a persistent faction campaign.

Target build: `AC4BFSP.exe` 45,056,040 B, sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150` (PC 1.05 / deployed-2026-10-25). Offline SP only. `AC4BFMP.exe` (sha256 `1aa1e505...7fc70a`) is out of scope.

## Features (working capture) and per-feature done

| # | Feature | One line | MVP | Done for slice |
|---|---|---|---|---|
| 1 | Nemesis Captains | Persistent promoted land/ship captains who remember encounters | One promoted land captain with title/trait, stored roster, reappears once with memory, retires on player kill | Full promotion -> memory -> ambush/patrol -> retire loop verified by numbered oracles + logs/screenshots; ship variant only if ship spawn/state probe passes |
| 2 | Wanted: Live Manhunt | Notoriety-driven hunter scheduler: tailored elite assassins/hunter ships spawn, stalk/search/attack, escalate with heat, UI warnings | Land elite hunter spawns on heat, approaches/attacks, escalates tier, warning shown, cooldown persisted | Vertical slice: full heat loop in live SP, oracle PASS set; built first and serves as spine for Nemesis |
| 3 | Infinite Contracts (Rumor Mill) | Procedural contract generator + 3-5 templates (assassinate/collect/hunt/ship-sink etc.) with event tracking, rewards, board/notification | 3 templates with generated targets, accept/progress/complete/fail, reward payout, notification | 3-5 templates, seeded generator, event-driven objective state machine, observable rewards, board UI, persistence |
| 4 | Empire of the Brotherhood | Living faction control map: forts/colonies/convoys flip ownership; relations, notoriety, spawns, shops/fleet/economy react; UI panel; persistent campaign | Territory graph + ownership flips from live actions + 2 measurable reactive effects + panel | Persistent campaign, panel, at least two measurable reactive effects, ownership flip loop, oracles PASS |

## Non-goals

- No multiplayer, no `AC4BFMP.exe`, no online services. **No co-op features** (user direction 2026-12-20: offline single-player mod only; the co-op code/plugins already in the workspace are prior-art/environment reference only, never a feature target).
- Name confirmed by user 2026-12-20: **AC4 Living Caribbean**.
- No anti-cheat, DRM, ownership or licensing bypass.
- No redistribution of game files/assets or copied proprietary data.
- No AC4 save-file format editing in MVP (own sidecar state only); no retail forge writes unless the ModPackages path is validated later.
- No modifying existing prior-art files (`dinput8.dll`, `AC4Coop.*`, `ZZ_AC4Mods*`, Community Patches).
- No code build, live run or game-dir change in this scaffold task.

## Definition of done (per slice)

- Works in the real game (offline SP, target exe sha) with the prior-art `AC4Coop.asi` baseline kept.
- Numbered PASS/FAIL oracle frozen in `oracles/` BEFORE the live run; result recorded PASS/FAIL with no checker weakening.
- Logs + screenshots/video evidence saved; build sha/log line and process PID recorded.
- Saves backed up before and verified after; install hash manifest unchanged post-run (apart from user-approved additions).
- Showcase clip + field note later (Phase 6).

## Key links / paths

- Project: `D:\Default Project\projects\ac4-living-caribbean\`
- Game install: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\`
- Co-op source prior art: `D:\AC4-RE\clone-final\repo\`
- Community Patches: `D:\AC4-RE\refs\AC4BFCommunityPatches\` ; suite: `D:\Work\gh\ac4-black-flag-suite\`
- Code-RE KB: `D:\Default Project\projects\ac4-code-re\` ; mirror topics: `D:\Work\gh\ac4-black-flag-re\topics\code-re\`
- KB field notes: `C:\Users\Administrator\universal-modder\knowledge\games\assassin-s-creed-iv-black-flag\`
- AC4Tweaker reference: `D:\AC4-RE\ac4tweaker\` ; ScriptEngine artifacts: `D:\AC4-RE\scriptengine\`
- Build template: `D:\Work\gh\assassins-creed-modding-kit\plugin\`
- Docs: `MODLOG.md`, `PLAN.md`, `ARCHITECTURE.md`, `work\recon-2026-12-20.md`

## Owners

- TBD (orchestrator assigns tiers per task). Started 2026-12-20.
