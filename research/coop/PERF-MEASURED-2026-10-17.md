# AC4 Black Flag — MEASURED findings, 2026-10-17 (in-game probe)

First real measurement in this project. Instrumented with a new, **log-only** hook
(`PerfProbeHook`, `games/ac/blackflag/src/hooks/perf_probe.cpp`) added to the existing
`AC.PatchFix` framework so the frame-pacing plan stops being inference.

Nothing in PerfProbe writes to engine memory. It hooks: `IDXGISwapChain::Present`,
`Present1`, `IDXGIFactory::CreateSwapChain`, `CreateSwapChainForHwnd`,
`IDXGISwapChain::ResizeBuffers`, and (optionally) the game function `FUN_00834510`
(RVA `0x434510`).

Built: `ac-rogue/AC.PatchFix/build-x86`, target `ac-blackflag` → `AC.BlackFlag.PatchFix.asi`
(VS 2022, Win32). Deployed to `<game>\plugins\AC.BlackFlag.PatchFix.asi` with a PerfProbe-only
ini. Ran on the live install, game reached the menu/gameplay, ~45 s at ~60 FPS.

Env of this run: NVIDIA adapter (`AdapterVendorID=4318` = 0x10DE), display 1920x1080@60,
`Assassin4.ini` `[Graphics_DX11] VSync=1`, `TextureQuality=2`, `ShadowQuality=2`,
`EnvironmentQuality=3`. Co-op plugin `AC4Coop.asi` was also loaded (windowed forcing).

---

## 1. Swapchain descriptor — VERIFIED (raw log)

```
[Perf] CreateSwapChain desc: 1920x1071 fmt=28 BufferCount=1 SwapEffect=0 Flags=0x2 Sample=1/0 Windowed=1 Refresh=0/1 Usage=0x60
[Perf] ResizeBuffers BufferCount=1 1920x1080 NewFormat=28 Flags=0x2
[Perf] ResizeBuffers BufferCount=1 1920x1071 NewFormat=28 Flags=0x2
```

Decoded against the DXGI enums:

| Field | Value | Meaning |
|---|---|---|
| SwapEffect | `0` | **`DXGI_SWAP_EFFECT_DISCARD`** — the legacy blit-model present path |
| BufferCount | `1` | single buffered (flip model is impossible at BufferCount 1) |
| Format | `28` | `DXGI_FORMAT_R8G8B8A8_UNORM` (8-bit SDR backbuffer) |
| Flags | `0x2` | `DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH` |
| Windowed | `1` | windowed (this run) |
| Backbuffer size | `1920x1071` | **not 1920x1080** — a non-native size (see note) |
| Usage | `0x60` | `RENDER_TARGET_OUTPUT(0x20) \| BACK_BUFFER(0x40)` |
| SampleDesc | `1/0` | no MSAA on the swapchain |

**Implication (this is the single biggest frame-pacing finding so far):** the game presents
through `DISCARD` with **one** backbuffer. Modern Windows gives the lowest-latency, best-paced
presentation only via the flip model (`FLIP_DISCARD` + BufferCount ≥ 2), which enables
*independent flip* (bypassing DWM composition). On the legacy path every frame pays an extra
DWM copy, and pacing is at DWM's mercy. This is a genuine structural smoothness cause and it is
now *measured*, not assumed.

**Note (unverified):** the backbuffer is 1920x1071 while the display is 1080 tall. Whether that
comes from the co-op plugin's windowed forcing or the engine's own window maths is **not yet
determined**; on the live fullscreen/`Fullscreen=1` path it may be 1920x1080. Worth confirming in
the isolated run — a non-native backbuffer means a resample on every present.

## 2. Present path — VERIFIED

```
[Perf] Present SyncInterval=1 Flags=0x0
```

- **`SyncInterval=1`, `Flags=0`** → vsync ON, no `DXGI_PRESENT_ALLOW_TEARING`.
  Consistent with `VSync=1` in `Assassin4.ini`.
- `ResizeBuffers` was called twice at startup (1080 → 1071) with `Flags=0x2`; buffer count stayed 1.

## 3. Delivered frame rate — VERIFIED

Presented FPS (counted at the Present hook) stayed at **~60.0–61.7 FPS** for the whole run on a
60 Hz display with the backbuffer at 60 Hz. → the game was **vsync-locked to the display**, not
GPU-bound on this box (confirmed by the NVIDIA GPU + 60/60 lock), and the engine showed no
evidence of a separate sub-60 internal cap in this window.

## 4. `FUN_00834510` (RVA 0x434510) — MEASURED, corrects the MODLOG

```
[Perf] presented=60.0FPS frame_fn=120 calls (60.0/s) p90=7641.8726 p94=1.0000 p9C=1
[Perf] presented=59.3FPS frame_fn=20  calls (10.0/s) p90=5000.0000 p94=1.0000 p9C=0
[Perf] presented=60.1FPS frame_fn=0   calls (0.0/s)  p90=5000.0000 p94=1.0000 p9C=0
```

- `FUN_00834510` is called **once per frame** (~60 calls/s, matching presents) while the game is
  actively updating, and **stops being called** when it goes idle (menu/loading) while Present
  continues at 60 → it is on the per-frame update path.
- `[ecx+0x90]` **advances at ≈1000 units per second** (1979 → 3629 → 5641 → 7641, then wraps,
  +2000 per 2 s sample) → it is a **millisecond/tick clock**, not a frame period.
- `[ecx+0x94]` reads a constant **`1.0`**; `[ecx+0x9C]` toggles **`1`/`0`** (state flag).

**Conclusion:** the `[Graphics] FpsCap` feature, which writes `1000/cap` (e.g. 6.94 for 144) into
`[ecx+0x90]`, writes a *frame period into a millisecond clock* — i.e. it corrupts a timer rather
than capping FPS. This matches the earlier static-analysis conclusion (C1) and the fact that the
graphics feature was never actually verified. **The FpsCap path should be removed or re-targeted**;
the real cap (if the engine has one) is elsewhere.

## 5. Open / unverified

- **`AC4Coop.asi+0x1DAE` ACCESS_VIOLATION**: a burst of 12 handled VEH events at one moment
  (~5 s after start, 22:36:20.6–21.0) in the co-op module, then the run continued normally at
  60 FPS for 45 s. Cause **not determined**. Hypotheses (all unverified): a pre-existing co-op
  issue; or the two plugins both hooking `Present`/`FUN_00834510` and chaining badly.
  → settle with an **isolated run** (co-op plugin moved aside).
- Swapchain creation happened **before** the PerfProbe hooks were installed on the *first* pass,
  but was captured afterwards; the `CreateSwapChain` desc above is the real one.
- No frame-time **percentiles** yet (the probe counts presents). Smoothness needs PresentMon
  frame-time percentiles (P50/P95/P99) on a fixed route.

## 6. Actionable levers, ordered by risk (grounded on the above)

| # | Lever | Kind | Risk | Basis |
|---|---|---|---|---|
| L1a | `VSync=0` in `Assassin4.ini` (or force `SyncInterval=0`) + an external/engine frame cap | config | none | §2: `SyncInterval=1` |
| L1b | Re-target / remove the bogus `FpsCap` write to `[ecx+0x90]` | code | none | §4 |
| L2 | Force flip model (`FLIP_DISCARD`, BufferCount≥2) at `CreateSwapChain` | code | **high** — engine must tolerate it | §1 |
| L3 | Backbuffer = exact display size (kill the 1071 resample) | code/config | low | §1 note |
| L4+ | streaming / threading (as in `PERF-PLAN.md`) | code | high | unchanged |

**L1a is a zero-risk test that needs no code.** **L2 is the big structural win but must not be
shipped on an unverified assumption** — it needs an A/B in the isolated run.

## 7. Deployment state (this run)

- `plugins\AC.BlackFlag.PatchFix.asi` — the new build (PerfProbe added).
- `plugins\AC.BlackFlag.PatchFix.ini` — replaced with a PerfProbe-only config
  (`[Hooks] PerfProbe=true`, everything else false; `[Perf] Enabled/LogDesc/LogPresent/ProbeFrameFn=true`).
  Original backed up as `plugins\AC.BlackFlag.PatchFix.ini.bak_before_perfprobe_20261017_223554`.
- Log: `plugins\AC.BlackFlag.PatchFix.log` (`[Perf]` lines).

---

# 8. FLIP-MODEL A/B — 2026-10-17 (implemented and VERIFIED)

Implemented `[Perf] ForceFlip` in PerfProbe (default **off**). When on, it rewrites the engine's
requested swapchain to the flip model at creation and keeps it consistent afterwards:
`SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD(4)`, `BufferCount >= 2`, `ALLOW_MODE_SWITCH` cleared
(both at `CreateSwapChain` and `CreateSwapChainForHwnd`), and the same fixups applied to
`ResizeBuffers` (a flip swapchain rejects `BufferCount < 2`).

Two oracles, both independent of the change itself:

**Oracle 1 — live descriptor read back off the object (`IDXGISwapChain::GetDesc`, vtable slot 12):**

| | SwapEffect | BufferCount | Flags |
|---|---|---|---|
| baseline | `0` (`DISCARD`) | `1` | `0x2` |
| ForceFlip | **`4` (`FLIP_DISCARD`)** | **`2`** | **`0x0`** |

→ DXGI **honoured** the request; it did not silently fall back.

**Oracle 2 — PresentMon 2.3.1 `PresentMode` (the mode actually used to scan out):**

| | PresentMode | frames |
|---|---|---|
| baseline | `Composed: Copy with GPU GDI` | 78/78 |
| ForceFlip | **`Hardware Composed: Independent Flip`** | 71/74 (+3 `Composed: Flip` during startup) |

→ baseline was the **worst** present mode (a full GPU-GDI copy every frame, through DWM).
ForceFlip reached **independent flip** — the GPU scans out directly, bypassing DWM composition.

**Frame pacing (same 55 s sample each, menu/startup, ~75 frames — small sample, indicative only):**

| | P50 | P95 | P99 | max | mean |
|---|---|---|---|---|---|
| baseline | 16.75 | 25.09 | **286.99** | **286.99** | 20.77 |
| ForceFlip | 16.50 | 28.71 | **35.13** | **35.13** | 17.11 |

- Baseline's worst frame was a **287 ms stall**; ForceFlip's worst was **35 ms**.
- Mean frame time 20.77 → 17.11 ms (**−18%**).
- **Caveat:** this is a menu/startup sample, not gameplay, and n≈75 frames — the biggest number
  (287 ms) is plausibly a one-off load hitch. The **PresentMode result is conclusive**; the
  frametime delta needs a longer gameplay capture to be quoted as a real gain.

**Stability:** the game booted, rendered and shut down cleanly on both runs; no crash on ForceFlip.
Also: **no `ACCESS_VIOLATION` in either run** — both runs had `ProbeFrameFn=false`, which is
consistent with (but does not prove) the earlier `AC4Coop.asi+0x1DAE` burst being caused by the
`FUN_00834510` probe co-hooking with the co-op plugin. Still **unverified**.

**Not yet tested:** alt-tab / window-mode switch / resolution change under flip; long gameplay
sessions; fullscreen. These are the remaining risks before this could ship.

**Conclusion:** the flip-model change is *real and effective* on this machine — it is not a
hypothesis. It converts the game from `Composed: Copy with GPU GDI` to
`Hardware Composed: Independent Flip`. It remains opt-in (`ForceFlip=false` by default) until a
gameplay A/B and an alt-tab/resize stress test pass.

