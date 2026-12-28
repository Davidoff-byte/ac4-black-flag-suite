# WR fast-travel: +0x100..+0x13F shared by value — 2026-11-27

> **Correction 2026-11-30** (`ref/AC4Coop-sail` docs/v2/evidence/ghost-lifecycle-2026-11-30.md, section C, static): `+0x100..+0x13F` is a 4x4 float matrix (identity from `0x01E49060`, copied with four `movaps` at `0x005036A2`..`0x005036D3`), not child pointers. The children (`+0x140`) are deep-cloned by `sub_4F9870`. The by-value copy is harmless.

## Verified
DuplicateShip sub_503600 copies +0x100..+0x13F (+256..+319) BY VALUE via memcpy (*_OWORD v5+256/272/288/304 = a1+...).
These are pointers to child entities -> SOURCE AND PROXY SHARE +0x100..+0x13F children.
+0x140 array separately cloned (sub_4F9870); +0x148 byte; +0x14C NOT copied.

## dtor scan
sub_526D90 (base) frees +0x60/+0xAC/+0xD4/+0x78/+0xC8/+0x68 only. sub_4FFE70 frees +0x140/+0x14C.
**No ship-dtor path frees +0x100..+0x13F children** (not conclusive without full child-entity dtor reading).

## Refined hypothesis
If any +0x100..+0x13F child (or its components incl class 0x01E4B160) is destroyed with source on world unload
while proxy still references it (shared pointer), double-free results. Crash object vtable is 0x01E4B160 (component),
consistent with shared child component. Conclusive proof needs runtime differential + child-entity dtor read.