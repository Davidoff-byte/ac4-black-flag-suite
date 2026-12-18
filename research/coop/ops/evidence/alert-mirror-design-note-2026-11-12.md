# Alert mirror (F5) — design note: do NOT add a wire field yet, 2026-11-12

Read in source (`ref/AC4Coop` @ `b13bc23`), no new engine claim:

- **Guard reactions are already mirrored visually.** `ApplyGuards` (phase1.cpp:5559) replays the host guard's action clip on
  the guest's body: `ac->SetTargetAction((int)es.actionAlias, 0, 0, 0xFFFF, ACTLAYER_PRIMARY)` (phase1.cpp:5886), gated by
  `MirrorAliasShouldApply`. A fighting/searching host guard therefore *looks* the same on the guest.
- **The guest's guards are AI-disabled mirrors by design** (`ApplyGuards`: "disable AI + drive to the offset position").
  Host-authoritative AI is the architecture (`authority-model.md`).
- **`stage` (HumanGroundStage: 1 calm, 3 suspicious, 4 fight - all observed live 2026-11-10) is already captured on the
  host** (phase1.cpp:4483) and is on the wire, but the guest discards it (phase1.cpp:4280 comment).
- The conflict signal `CharacterAI+0xA0` (0 calm / 14 in conflict, owned, writer = reaction-stack push `sub_154D2E0`,
  `guard-state-7C-2026-11-10.md`) adds only "in conflict vs searching" granularity over `stage`.

Decision: a new entity field would force a protocol bump (legal mask 0x00F7 -> 0x02F7, `NET_PROTO_VER` change, peer9.py +
wire_model_test.py in lockstep) for **no visible effect today**. Build it only when a guest-side consumer exists
(HUD alert indicator, or guest-side logic such as "guest is detected"). Cheapest first step when that time comes: consume
the `stage` byte already on the wire (no protocol change).
