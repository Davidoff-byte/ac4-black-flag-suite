# AC4 Living Caribbean

A single-player mod that aims to make the world react to you. One plugin, `AC4LivingCaribbean.asi`, with four features.

**What it does today.** The rules, the bookkeeping and the on-screen messages work. The world does not act on them yet:
the tested build reads the game and writes nothing into it.

| Feature | Works in the game (tested) | Does not happen yet |
|---|---|---|
| **Wanted: Live Manhunt** (O2-v4) | Hurting people builds heat. The mod picks a person already near you as "the hunter", tracks them, and lowers the heat over time. | No hunter is spawned, and the chosen one is not made to attack you |
| **Nemesis Captains** (O3-v5) | A hunter who gets away becomes a named captain, is remembered between sessions, and shows up again as another nearby person | No own body, stats or ship |
| **Infinite Contracts** (O4-v2) | Offers are generated, accepted, completed or abandoned with hotkeys | Rewards are the mod's own credits, not reales |
| **Empire of the Brotherhood** (O5-v4) | Contracts build influence, a region changes hands, and that changes contract pay and how fast heat drops | Guards, forts and shops do not react |

It shows its messages in an overlay window and keeps its state in a separate file, never in the game save.

**In progress (CORE-V5):** connecting them to the game itself: its pause menu, hunter ships and buttons. It is built and has not run in
the game. The order and what is blocked are in [the roadmap](../docs/STATUS-AND-ROADMAP.md#living-caribbean).

## Where things are

| Path | What |
|---|---|
| `src/AC4LivingCaribbean/` | the plugin. `feature_*.cpp` are the features, `native*.cpp` is CORE-V5 |
| `src/overlay/` | overlay window and Dear ImGui |
| `oracles/` | test cards, fixed before each run, with results in `oracles/results/`. **Do not edit** |
| `work/phase5/re/` | reverse-engineering notes: hunters, boarding, contracts UI, HUD, LB |
| `work/phase6/` | CORE-V5: checkers, the menu page builder, the follower route |
| `work/STATUS.md` | the working log up to the start of CORE-V5 |
| `PROJECT.md`, `PLAN.md`, `ARCHITECTURE.md` | the original vision and design, from before the first build |
| `tools/` | save backup, install manifest and freeze checks |

## Build

```powershell
src\AC4LivingCaribbean\build.cmd        # writes build\AC4LivingCaribbean.asi
```

It needs the VS 2022 Build Tools and does not install anything. Then follow
[Getting started](../docs/GETTING-STARTED.md#5-run).

The pause-menu page (`work/phase6/ui/`) also needs FFDec and the pause-menu script from your own game. That script is the
game's code, so our edited copy (`MenuPausePastOptions*.as`) is not here. The files in `work/phase6/` keep the owner's
folder paths on purpose, because their hashes are part of the test record.
