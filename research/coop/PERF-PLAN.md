# PERF-PLAN.md — AC4 Black Flag: smoother, and consistent across devices

**Goal.** Reduce frame-time *spikes* (not average FPS) and make the game behave the same across a
high/mid/low-end test matrix.

**Definition of done (the oracle, non-negotiable).** On a fixed benchmark route with vsync off, the
**P99 and P99.9 frame time (ms)** drop versus the recorded baseline, on **all three** test devices, with
the **same direction across 3 consecutive runs** — and no new crash/dereg. Average FPS is *not* the
metric. "Smoother" means lower frame-time variance.

> **Discipline (AGENTS.md).** Nothing in the "fix ladder" ships until it is (a) decompile-verified against
> `AC4BFSP.exe` and (b) confirmed by the harness. The two doc contradictions in §3 must be settled live
> before any code depends on them.

---

## 1. The oracle — how we gauge (build this FIRST)

Nothing has ever been measured in this project: every `[Graphics]` log line count is **zero**, and
`GRAPHICS-TEST-CHECKLIST.md` is entirely unchecked. So there is no baseline. Step 1 is the harness.

**Capture**
- **Intel PresentMon 2.x** — ETW consumer of D3D11 present events. No injection, no game-side cost.
  Reports frame time, **CPU-busy**, **GPU-busy**, present mode. Export CSV. *(Correct for this title: AC4
  is **D3D11**, confirmed — `D3D11CreateDevice` at `part_00058.c:13763`.)*
- **CapFrameX** on top for P1/P0.1-low + stutter analysis.
- **In-engine tick**: the existing `overlay.cpp` `Present` mid-hook (SafetyHook on the function, not the
  vtable slot) is a free per-frame tick → add QPC deltas + draw-call counter there. Complements PresentMon.
- **RenderDoc** works on AC4's D3D11 (x86 build; watch the Uplay overlay). Use for draw-call/pass cost,
  never as the timing oracle.
- Not usable: PIX (D3D12-only), Intel GPA (D3D11 capture removed 2024.1).

**Route (make it deterministic)**
- ~90 s route, one variable per A/B. Same save, time-of-day, weather, crowd + ship density.
- Reuse ScriptEngine freecam / world-stop / slow-mo to drive a repeatable camera path, or record input.
- 2 warm-up passes before measuring (shader/pipeline compile + streaming + PhysX init).

**Rules**
- **Vsync OFF everywhere** — in-game (`settings+0xF0`), NVIDIA panel, RTSS. AC4's adaptive-vsync
  half-rate cliff (60→30) otherwise invalidates every number.
- Report **P50/P95/P99/P99.9 in ms**; state which percentile convention was used (PresentMon's labels are
  not context-aware since 2.0).
- **Isolate CPU vs GPU**: drop to 640×480, all else equal. FPS flat ⇒ CPU/submission-bound; scales ⇒
  GPU-bound. Cross-check PresentMon GPU-busy.
- **Regression gate**: 3 runs; a change is real only if the metric moves the same way all 3 times and
  beats run-to-run spread.
- **Guard the oracle**: hash the harness/checker in CI so a tampered checker fails the build.

**Device matrix**
| Tier | Target |
|---|---|
| High | i7-12700 / RTX 3060 Ti / 1080p@144 |
| Mid | 4-core / GTX 1050-class / 1080p@60 |
| Low | dual/4-core / iGPU or 2 GB GPU / 720p |

---

## 2. Structural causes found in code (decompile-verified `[D]`)

These are the "same everywhere / won't scale" causes. All are structural, not driver quirks.

| # | Finding | Evidence | Effect |
|---|---|---|---|
| **S1** | **[DISPROVEN — §8] Worker pool = literally 1** | `sub_DEF5F0(VA 0x00DEF5F0)` called once with `1`; **live-confirmed** (`[Cpu] … count=1`). It is the **platform/transport** `"JobProcessing"` job dispatcher, not the render path | Original claim ("job work never scales with cores") is not a frame-time lever → **do not patch** |
| **S2** | **[DISPROVEN — §8] Core count capped at 12** | `sub_BA36F0` clamps `GetSystemInfo` at 12, then **unconditionally overwrites it with the physical-core count** from `GetLogicalProcessorInformation` | No effective bound; the `12` is not what any thread pool uses |
| **S3** | **[DISPROVEN — §8] Process affinity mask** | `sub_818340` calls `SetProcessAffinityMask` **transiently** inside the CPUID probe `sub_818510`, which **restores the original mask** afterwards (`part_00047.c:18189`) | Not a permanent restriction; a standard pin → CPUID → restore probe |
| S4 | **Single-threaded render submission** | `BackgroundStep FUN_00925e50`: command lists swapped only when both drain, top-of-loop `SwitchToThread()` | Hard CPU-bound frame floor |
| S5 | **Texture quality 3 tiers, no VRAM input, no auto-detect** | clamp `0..2` (`part_00048.c:15816`); zero hits for `Benchmark`/`AutoDetect`/`GetAvailableTextureMem` | Low-end devices can only drop a whole tier |
| S6 | **Settings cached per vendor/device-ID** | `Graphics_DX11 AdapterVendorID/AdapterDeviceID` (`part_00048.c:13901`) | Broken settings inherited across same-GPU/different-CPU machines |
| S7 | **Fixed 2048×60 B load ring** | `LoadingThread::Init`: `0x800` × `0x3c` = 122,880 B (`part_00067.c`) | Producer blocks on slow I/O → machine-dependent hitches |
| S8 | **32-bit, no large-address-aware path in code** | address range used for sizing only (`part_00047.c:16949`) | ~2 GB ceiling → streaming/heap pressure diverges |

**Low-risk, high-certainty settings levers already located**
- Settings singleton `DAT_02abe4c8`; **`ShadowQuality +0x38` is not clamped** → can go *below* the UI
  minimum for free perf (and above for quality). Same idea for `SSAO +0x3c`, `GodRays +0x40`,
  `Reflections +0x44`.
- Post-FX: DoF `FUN_0040C0D0`, MotionBlur `settings+0xF1`, VolumetricFog `+0xF2`, CA effect id `0xef8`,
  six postfx bools `+0xe7..+0xec` (master writer `FUN_0077AB50`).
- **GSA override gotcha:** `FUN_008713e0`/`FUN_00871590` call `GFSDK_GSA_GetOptionValue` for
  `VSYNC, TEXTURES, SHADOWS, REFLECTIONS, SSAO, MOTIONBLUR, GODRAYS, APEX_PARTICLES, VOLUMETRIC_FOG`.
  The driver's "optimized settings" can silently overwrite the INI at boot — verify GSA is loaded before
  chasing "settings won't stick".

---

## 3. Doc corrections (must be live-confirmed before acting)

`GRAPHICS-MODLOG.md` documents these as verified; the decompile says otherwise. Both also explain why the
existing graphics ASI was never validated.

**C1 — `FUN_00834510` is input-device polling, not the frame pacer.**
Body iterates input devices (`FUN_0076bf10()` = device count → `FUN_00a0eb80(i)` → vtable `+0x120`),
tests button `0x34` held/pressed (`FUN_00a38e50`/`FUN_00a38ed0`); `+0x90` is a **key-repeat interval**,
`+0x94` a 0..1 repeat scalar. Sole caller `FUN_00835dd0` (`part_00049.c:2013`) ← `FUN_0042e570`/
`FUN_008afaa0`.
→ **The ASI's `FpsCap` hook writes `[ecx+0x90]` on this function, so it **most likely (UNVERIFIED)** does nothing.**
Action: confirm live (watch whether `[ecx+0x90]` changes timing at all), then **remove or re-target** the
cap; do not ship it as working.

**C2 — `FUN_00819150` is not the renderer's DXGI factory site.** It is a loader helper
(`GetProcAddress(hDxgi,"CreateDXGIFactory")`). Real device creation is **`FUN_00968150`**
(`part_00058.c:13740`): `CreateDXGIFactory1` → `EnumAdapters(0)` → `D3D11CreateDevice(feature levels
11_0/10_1/10_0)`, sole caller `FUN_008708d0` (`part_00050.c:21482`).

---

## 4. Not statically reachable — settle live before relying on it

- **Swapchain descriptor** (`BufferCount`, `SwapEffect`, `Flags`, `Format`, `SampleDesc`) — `CreateSwapChain`
  has **zero** occurrences in the corpus; the engine wraps DXGI behind its own vtable (same reason the
  mod resolves `Present` dynamically).
- **`Present` sync interval** — unknown; the only confirmed vsync control is the byte `settings+0xF0` →
  `GFSDK_GSA` `"VSYNC"`.
- **Whether any hardcoded FPS cap exists** — no cap constant / `DXGI_PRESENT_*` / `syncInterval` symbol
  found. Community 63-cap + the "frame drops FIX" (D3DOverrider forcing triple buffering) point at
  present-mode, not a coded limiter — **hypothesis**.
- Unverified field roles: worker `8`/`3`/`0x20` literals; the `settings+0x4CC` "period" seed (likely
  input config, per C1).

**Live procedure to settle the present path**
1. IDA (`idb_open` on `AC4BFSP.exe.i64`): `xrefs_to` the `D3D11CreateDevice` thunk → follow the device
   object → find the factory's `vtable[10]` `CreateSwapChain` call → read `DXGI_SWAP_CHAIN_DESC`.
2. 2-line log in `PresentCallback` (`overlay.cpp:395`) of `[esp+8]` (`SyncInterval`) and `[esp+0xC]`
   (`Flags`) — both are already on the stack at hook entry. Log once.

---

## 5. Fix ladder (ranked; each row has its oracle and its risk)

| L | Fix | Basis | Oracle (PASS) | Risk | Rollback |
|---|---|---|---|---|---|
| **L0** | **Build the harness; record baseline** | §1 | Baseline CSV committed; P99 known on all 3 devices | none | — |
| **L1** | **Present path: force sync interval 0 and/or flip model / triple buffer** | mod already hooks factory `CreateSwapChain` (vtbl 10) / `CreateSwapChainForHwnd` (vtbl 15) and swapchain `ResizeBuffers` (vtbl 13); `PresentCallback` has `SyncInterval` at `[esp+8]` | 60→30 cliff gone; P99 down on all 3; frame pacing stable uncapped | **Med-High** — FLIP model needs `BufferCount ≥ 2`, `SampleDesc.Count = 1` | revert hook; log-only mode first |
| **L2** | **Expose hidden settings + VRAM-aware auto-detect** | `DAT_02abe4c8`; unclamped `+0x38`/`+0x3c`/`+0x40`/`+0x44`; texture clamp `part_00048.c:15816`; VRAM already scraped via WMI `part_00048.c:5362` | Low-end device deterministically selects a lower tier; settings match hardware | Low | INI only |
| **L3** | **LOD + culling budget** | LOD `FUN_0079BD30`, table `DAT_027b0d8c = [FLT_MAX,FLT_MAX,400,144,64,16]`; `Ai::UpdateLimitCountLOD FUN_00584db0`; cull slots `+0x318` (Lights) / `+0x5b0` (Visuals) | Draw calls down; P99 down; no visible pop regression | Med | per-slot toggle |
| **L4** | **Streaming ring / loader priority** | `LoadingThread::Init FUN_00a2ce60` (2048×60 B ring); `BigFileAsynchStream FUN_00a23b10`; priority setter `part_00096.c:17664` | Sailing/city-entry P99 hitches reduced | Med | revert constants |
| **L5** | **Post-FX toggles (verify what's already built)** | DoF `FUN_0040C0D0`, MoB `+0xF1`, VolFog `+0xF2`, CA `0xef8` | Each toggle measurably changes renderer state; P99 down | Low | toggles |
| **L6** | **Threading — CANCELLED (see §8)** | S1/S2/S3 disproven; **no thread or worker pool in the exe is sized from the CPU core count**, so none can be under-provisioned on a low-end machine. S4 (`sub_925E50`) is the only CPU item left unexamined | n/a | — | — |

**Ordering rationale.** L1 is the biggest *smoothness* win and the target of every community perf mod —
but it is unverifiable until L0 and the §4 present-path read exist. L2–L3 are the biggest *consistency*
wins and are low-risk. L6 is real but forcing engine threading is the classic way to make a shipped
engine unstable — do it last, behind a hard crash gate.

**Trap to avoid:** the "240 FPS Patch" (Kamzik123) just raises the cap 60/63→240 in the exe. Uncapping
before fixing present-mode can **worsen** P99 by exposing CPU-submission variance. Judge capped vs
uncapped on P99, never peak FPS.

---

## 6. Out of scope / standing risks

- Physics-step changes (`PhysicWorldUpdate FUN_0044c220`) — off-limits until the harness exists.
- VR (32-bit D3D11 + deferred) — separate effort, not a perf fix.
- Any 64-bit migration — not feasible; treat the ~2 GB ceiling (S8) as fixed and design around it.
- Every change here must survive the **3-run regression gate** and the low-end tier, not just the target rig.

## 7. Immediate next steps

1. **IDA pass** on `AC4BFSP.exe.i64` → swapchain desc + Present sync interval (§4).
2. **Harness** (L0) → commit baseline CSVs for the 3-device matrix.
3. **Log-only L1** → observe real `SyncInterval`/`Flags`/desc before changing anything.
4. Then L1 fix, then L2–L3, then L5. **L6 is cancelled** — see §8; no core-count-driven lever exists.

---

## 8. CPU / threading — verified 2026-10-17 (S1–S3 disproven; no core-count lever exists)

Began as "the CPU work" (S1 worker pool, S2 core cap, S3 affinity). **All three collapsed under
verify-first; nothing was patched.** Evidence is IDA (`AC4BFSP.exe`, image base 0x400000, so
RVA = VA − 0x400000) plus a live log-only probe (`CpuProbeHook`, in `AC.PatchFix`).

**Live-confirmed at runtime**
- `[Cpu] sub_DEF5F0 (WorkerThread pool) called: count=1 this=0xFFB9DD64 call#=1` → the pool really is 1.
- `[Cpu] pool summary: WorkerPool calls=1 threadsStarted=1 | US pool calls=0 threadsStarted=0` → the
  `sub_E46330` `"US WorkerThread"` pool is **never** started.
- `[Cpu] thread census (t) total=78→106→112 startRvasInExe=27→29→31` → the process is **not**
  single-threaded; ~20 of those threads report the CRT thunk `__threadstartex` (VA 0x00F1DE71), i.e. they
  are `_beginthreadex` threads.

**S1 — the single "worker" is a platform/transport job dispatcher, not the frame path.**
`sub_DEF5F0` → thread body → `sub_DCC4A0(pool, 0)` → step `sub_DECA80` → `sub_DE8350` → `sub_DE5190`,
which pulls a pending job object and calls its virtual `Execute` (vtable slot `+8`) under **both** the
global `dword_4DDBA30` and `scheduler+0x44`. Its only literals are the profiler names `"JobProcessing"`
and `"SchedulerDispatch"`. It is built by `sub_DF8AA0` (vtable `off_262E754`) — the same object that owns
the `"Transport Thread"` (`sub_DF5330`) and `UDPTransport::TransportJob`, and that carries the strings
*"This platform has traces enabled. Don't use it for shipping."* → a **platform / networking runtime**.
The job **enqueue/submit function is UNRESOLVED**, so there is no evidence the frame path submits jobs.
⇒ Raising this count would parallelise platform/transport plumbing and risk the co-op transport, with no
expected frametime gain. **Not patched.**

**S2 — the 12-core clamp is void.** `sub_BA36F0` writes `min(GetSystemInfo.dwNumberOfProcessors, 12)` and
then overwrites it with the **physical-core count** from `GetLogicalProcessorInformation`
(`Relationship == RelationProcessorCore`) with no clamp. Its consumers (`sub_BA1C70`, `sub_BAE9A0`,
`0x00BEA42F`) were not shown to create threads.

**S3 — the affinity call is a CPUID probe.** `sub_818340(core, 1 << n)` is called in a loop by
`sub_818510` (which calls `GetProcessAffinityMask` first) and the original mask is **restored**
afterwards (`part_00047.c:18189`). Standard pin → CPUID → restore. No permanent restriction.

**No core-count-derived pool exists.** The only thread-pool-like path, `sub_816780`
(`_beginthreadex(NULL, this+0x120, entry=0x00816610, this, CREATE_SUSPENDED, &tid)`), starts **one thread
per object** and is reached only through vtables — there is no loop bound at the call site. The
scheduler's concurrency parameter is the **literal `8`** (`sub_DE9D30(8,0)`, its only call site) — the same
on every machine. The core-count computation (`sub_BA36F0`), the platform-info ctor (`sub_8174C0`) and the
affinity/topology probe (`sub_818510`) do **not** size any pool.

**Verdict.** AC4 Black Flag exposes **no CPU-side, core-count-driven threading lever**: nothing is
under-provisioned on a low-end machine, and the one hard-coded `1` is a platform scheduler. The only
unexamined CPU lead is **S4** (`sub_925E50`, render submission / `SwitchToThread` spin) — pursue it only
if CPU is ever *shown* to be the limiter.

**Artifacts.** `CpuProbeHook` (log-only): `games/ac/blackflag/include/games/ac/blackflag/hooks/cpu_probe.hpp`,
`games/ac/blackflag/src/hooks/cpu_probe.cpp`, registered in `registry.hpp`; config `[Cpu]`
`Enabled|LogPools|LogThreads` (deployed **off**). Harness: `%TEMP%\opencode\cpu-probe.ps1`.
