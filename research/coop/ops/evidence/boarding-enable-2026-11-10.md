# Boarding: the engine's own "make this ship boardable" setter — static, 2026-11-10

Status: **STATIC, VERIFIED IN IDA (instructions quoted). Not executed in game.** Answers OPEN O11 / FEATURE-PLAN F8's
"which object holds boardable". Supersedes the *reason* (not the narrow verdict) of `boarding-trigger.md`: boarding is
not forced by hull/distance writes, but the game has an explicit setter, driven by a script action.

```
BINARY : AC4BFSP.exe (IDA md5 2058342866688f780c8b34526a65bc35), DB discarded on exit. AC4BFMP not opened.
METHOD : vtscan of ActionShipBoardable (vt 0x026CE2C0), BoardingCondition (0x026C77F0), SoloBoardingParams (0x02707680),
         ActionSetBoardingParams (0x026EFC40): all slots listed, sizes; class-specific slots decompiled; setter disassembled;
         xrefs complete (unpaged).
NAMES  : class names from class-info-map.tsv only; no conclusion rests on a function name.
```

## 1. The four classes are script data nodes

25/40/19/25 slots, largest method 0x89 B, mostly shared reflection stubs (`sub_9F0AB0`, `nullsub_25`, `sub_411C90`...).
They are statechart/mission Actions and Conditions; a generic executor calls their class-specific slots.

## 2. `ActionShipBoardable` — execute (slot 22, `0x14E4A50`) and undo (slot 23, `0x14E4A90`)

```
014E4A53  mov eax,[esi] / mov edx,[eax+4Ch] / call edx      ; target entity = this->vtbl[+0x4C]()
014E4A5E  push eax / call sub_122BA20 / add esp,4            ; = sub_FB3220(entity, 0): per-ship entity object
014E4A6B  mov cl,[eax+3A9h]                                  ; current "boardable"
014E4A71  movzx edx, byte ptr [esi+20h]                      ; desired value (action property, this+0x20)
014E4A75  mov [esi+21h], cl                                  ; saved for undo
014E4A78  push edx / mov ecx,eax / call sub_1207960          ; SetBoardable(ship, desired)
```
Undo (slot 23) calls `sub_1207960(ship, this+0x21)`.

## 3. The setter `sub_1207960` — `__thiscall(shipObj, u8 value)`, `retn 4`

```
01207968  cmp cl,[eax+3A9h] / jz done          ; no-op if unchanged
01207970  mov [eax+3A9h], cl                    ; boardable flag
01207976  mov [eax+540h], cl                    ; mirrored copy
0120797C  ... test listener bit (class word off_28EBFB0+0x42) in the mask at [eax+40h]
012079A1  push 0 / push dword_4DEADC0 / mov ecx,eax / call sub_A014A0   ; post "boardable changed" event
```
xrefs: exactly 2 (the action's execute and undo). `sub_122BA20(e)` = `sub_FB3220(e, 0)` (one line); the object it returns
is the per-ship entity object (`naval-invisible-flag.md` §2), the same object that carries `+0x54C` "Naval Invisible".

## 4. `BoardingCondition` (slot 14, `0x14A3E30`) — how the game *reads* it

`obj = sub_FB3220(entity, 0)`; result = `obj->vtbl[+408]()` && `obj->vtbl[+368]()` (two virtual predicates) - so
"boardable now" for mission logic is a pair of virtual checks on the same object, not a raw byte read.

## 5. What this enables, and what is still unproven

- A mod can call `sub_1207960(sub_FB3220(shipEntity, 0), 1)` exactly as the script action does - the event is posted
  by the setter itself, so listeners update. **Not run.** Does the flag alone make the boarding prompt appear (or does
  the player still need hull damage / proximity per the vtbl+408/+368 predicates)? Live test: set it on an undamaged AI
  ship and approach.
- For co-op: the host can mirror "boardable" (one byte) per ship and the guest can apply it with the same setter.
- Units required before any call: `0x1207960` (size 0x55), `0x00FB3220` exists (claimed, 338 B). Beware
  `double-base-add.md`: the mod already has one wrong `base()+0x00FB3220` call site - use the VA directly.
