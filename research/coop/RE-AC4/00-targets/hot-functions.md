# Hot functions — BF4 SP (`sp_src`)

Top 100 functions by **distinct caller count** (in-degree in the call graph), from
`C:\Users\Administrator\bf4_re\sp_src\.gamedb\index.sqlite`.

Method: `edges.dst_id` → `symbols.id` → `functions.sym_id` → `files`. One row per target
symbol: `thunk_FUN_*` aliases are folded onto their base `FUN_*` name and duplicate
definitions of the same symbol (the same function re-emitted in several `part_NNNNN.c`
translation units) are collapsed to a single row. Callers = number of distinct `edges`
source symbols pointing at the target. The regression-free query is reproduced at the
bottom of this file.

`_memset` at #76 is a CRT intrinsic inlined into 457 call sites, not an engine function —
it is listed for completeness and can be ignored when hunting engine behaviour.

## How to read this

These are the engine's load-bearing functions: the number beside each one is how many
distinct call sites in the decompiled corpus reach it, so a high count means "nearly
everything in the game depends on this". That makes them excellent *anchors* — they tell
you where the engine's spine is (the `0x009Fxxxx`/`0x00A0xxxx`/`0x00A3xxxx` block is the
managed-object / handle / component layer; `0x0040xxxx` is the low-level frame and
allocator core) — and poor *hook targets*, because patching a function with 8,000 callers
perturbs everything at once. Read the top 20 as a map of the engine's core services; read
the 100–4000 band as "likely shared plumbing" and only trust a name after the body has
been read. This list is a sizing tool, not a target list: a candidate worth hooking is
usually further down and specific to one subsystem (see the eight subsystem files in this
directory).

## Top 100

| # | Function | VA | Definition | Callers |
|---:|---|---|---|---:|
| 1 | `FUN_0080ac30` | 0x0080ac30 | part_00047.c:5274 | 8608 |
| 2 | `FUN_00a094d0` | 0x00a094d0 | part_00065.c:19137 | 7994 |
| 3 | `FUN_00f177aa` | 0x00f177aa | part_00106.c:553 | 7851 |
| 4 | `FUN_00a38120` | 0x00a38120 | part_00067.c:14768 | 6035 |
| 5 | `FUN_00a062a0` | 0x00a062a0 | part_00065.c:16576 | 4571 |
| 6 | `FUN_00a014a0` | 0x00a014a0 | part_00065.c:12204 | 3886 |
| 7 | `FUN_00a09ab0` | 0x00a09ab0 | part_00065.c:19552 | 3880 |
| 8 | `FUN_004061f0` | 0x004061f0 | part_00000.c:2414 | 3780 |
| 9 | `FUN_00a085b0` | 0x00a085b0 | part_00065.c:18322 | 3679 |
| 10 | `FUN_009ee650` | 0x009ee650 | part_00064.c:14088 | 3372 |
| 11 | `FUN_009f1760` | 0x009f1760 | part_00064.c:17106 | 3372 |
| 12 | `FUN_009ee680` | 0x009ee680 | part_00064.c:14099 | 3363 |
| 13 | `FUN_009f0990` | 0x009f0990 | part_00064.c:16243 | 2989 |
| 14 | `FUN_005fc110` | 0x005fc110 | part_00023.c:1284 | 2953 |
| 15 | `FUN_006bc3a0` | 0x006bc3a0 | part_00031.c:18932 | 2714 |
| 16 | `FUN_00d587f0` | 0x00d587f0 | part_00066.c:21961 | 2087 |
| 17 | `FUN_00ac6580` | 0x00ac6580 | part_00066.c:21971 | 2085 |
| 18 | `FUN_00a0c160` | 0x00a0c160 | part_00065.c:21814 | 2046 |
| 19 | `FUN_01426100` | 0x01426100 | part_00033.c:12422 | 1667 |
| 20 | `FUN_00a2b630` | 0x00a2b630 | part_00067.c:3994 | 1464 |
| 21 | `FUN_00e1fbe0` | 0x00e1fbe0 | part_00098.c:20010 | 1420 |
| 22 | `FUN_006625d0` | 0x006625d0 | part_00028.c:5285 | 1339 |
| 23 | `FUN_016a8f70` | 0x016a8f70 | part_00190.c:10609 | 1270 |
| 24 | `FUN_00408d70` | 0x00408d70 | part_00000.c:5116 | 1257 |
| 25 | `FUN_005200c0` | 0x005200c0 | part_00013.c:7485 | 1181 |
| 26 | `FUN_00a2b760` | 0x00a2b760 | part_00067.c:4070 | 1146 |
| 27 | `FUN_009f55c0` | 0x009f55c0 | part_00065.c:2103 | 1081 |
| 28 | `FUN_006f5f70` | 0x006f5f70 | part_00034.c:16731 | 1069 |
| 29 | `FUN_00650df0` | 0x00650df0 | part_00027.c:5740 | 1033 |
| 30 | `FUN_009fbbe0` | 0x009fbbe0 | part_00065.c:7620 | 1025 |
| 31 | `FUN_00a27530` | 0x00a27530 | part_00067.c:173 | 1009 |
| 32 | `FUN_00a1c980` | 0x00a1c980 | part_00066.c:13162 | 1003 |
| 33 | `FUN_01d22ec0` | 0x01d22ec0 | part_00261.c:27334 | 1002 |
| 34 | `FUN_00681570` | 0x00681570 | part_00029.c:10875 | 998 |
| 35 | `FUN_00a385c0` | 0x00a385c0 | part_00067.c:15069 | 953 |
| 36 | `FUN_015dfe50` | 0x015dfe50 | part_00182.c:10551 | 945 |
| 37 | `FUN_0040e330` | 0x0040e330 | part_00000.c:10780 | 927 |
| 38 | `FUN_0059aa90` | 0x0059aa90 | part_00018.c:9738 | 881 |
| 39 | `FUN_006f5ff0` | 0x006f5ff0 | part_00034.c:16782 | 878 |
| 40 | `FUN_00a0bde0` | 0x00a0bde0 | part_00065.c:21597 | 872 |
| 41 | `FUN_00429750` | 0x00429750 | part_00002.c:6286 | 853 |
| 42 | `FUN_009f6260` | 0x009f6260 | part_00065.c:2805 | 840 |
| 43 | `FUN_00a00cb0` | 0x00a00cb0 | part_00065.c:11711 | 840 |
| 44 | `FUN_00a01070` | 0x00a01070 | part_00065.c:11954 | 840 |
| 45 | `FUN_00424d90` | 0x00424d90 | part_00002.c:1539 | 837 |
| 46 | `FUN_00649fe0` | 0x00649fe0 | part_00026.c:14644 | 799 |
| 47 | `FUN_00407a00` | 0x00407a00 | part_00000.c:3744 | 791 |
| 48 | `FUN_00a275a0` | 0x00a275a0 | part_00067.c:211 | 775 |
| 49 | `FUN_00e1fc80` | 0x00e1fc80 | part_00098.c:20071 | 770 |
| 50 | `FUN_004680d0` | 0x004680d0 | part_00005.c:4725 | 744 |
| 51 | `FUN_005fc130` | 0x005fc130 | part_00023.c:1300 | 727 |
| 52 | `FUN_00418d20` | 0x00418d20 | part_00001.c:7770 | 716 |
| 53 | `FUN_009fdd50` | 0x009fdd50 | part_00065.c:9331 | 713 |
| 54 | `FUN_00413460` | 0x00413460 | part_00001.c:2469 | 628 |
| 55 | `FUN_009fba00` | 0x009fba00 | part_00065.c:7528 | 617 |
| 56 | `FUN_00666dc0` | 0x00666dc0 | part_00028.c:8606 | 615 |
| 57 | `FUN_009f17b0` | 0x009f17b0 | part_00064.c:17137 | 602 |
| 58 | `FUN_00a08c50` | 0x00a08c50 | part_00065.c:18705 | 592 |
| 59 | `FUN_00406a40` | 0x00406a40 | part_00000.c:2892 | 585 |
| 60 | `FUN_009fc0b0` | 0x009fc0b0 | part_00065.c:7863 | 583 |
| 61 | `FUN_0059c660` | 0x0059c660 | part_00018.c:11461 | 580 |
| 62 | `FUN_009fdb00` | 0x009fdb00 | part_00065.c:9188 | 567 |
| 63 | `FUN_00418a80` | 0x00418a80 | part_00001.c:7584 | 561 |
| 64 | `FUN_00f423b0` | 0x00f423b0 | part_00107.c:23136 | 545 |
| 65 | `FUN_009ee2a0` | 0x009ee2a0 | part_00064.c:13808 | 525 |
| 66 | `FUN_0070e810` | 0x0070e810 | part_00035.c:18035 | 512 |
| 67 | `FUN_00702660` | 0x00702660 | part_00035.c:8094 | 509 |
| 68 | `FUN_006fc9a0` | 0x006fc9a0 | part_00035.c:4224 | 501 |
| 69 | `FUN_00a09b60` | 0x00a09b60 | part_00065.c:19582 | 496 |
| 70 | `FUN_00f1a3cf` | 0x00f1a3cf | part_00106.c:4105 | 494 |
| 71 | `FUN_00a2d870` | 0x00a2d870 | part_00067.c:6104 | 493 |
| 72 | `FUN_00e229a0` | 0x00e229a0 | part_00099.c:1731 | 488 |
| 73 | `FUN_0064a020` | 0x0064a020 | part_00026.c:14668 | 476 |
| 74 | `FUN_009fde20` | 0x009fde20 | part_00065.c:9395 | 464 |
| 75 | `FUN_00a275c0` | 0x00a275c0 | part_00067.c:221 | 457 |
| 76 | `_memset` | (non-FUN) | part_00106.c:249 | 457 |
| 77 | `FUN_005220d0` | 0x005220d0 | part_00013.c:9321 | 449 |
| 78 | `FUN_0064d820` | 0x0064d820 | part_00027.c:2514 | 449 |
| 79 | `FUN_006c7ed0` | 0x006c7ed0 | part_00032.c:7244 | 443 |
| 80 | `FUN_009fdd70` | 0x009fdd70 | part_00065.c:9344 | 433 |
| 81 | `FUN_009fdf50` | 0x009fdf50 | part_00065.c:9465 | 433 |
| 82 | `FUN_016ebc00` | 0x016ebc00 | part_00193.c:2026 | 430 |
| 83 | `FUN_009f2eb0` | 0x009f2eb0 | part_00000.c:4977 | 426 |
| 84 | `FUN_009fbad0` | 0x009fbad0 | part_00065.c:7567 | 416 |
| 85 | `FUN_00eaa8e0` | 0x00eaa8e0 | part_00102.c:12653 | 414 |
| 86 | `FUN_00a016c0` | 0x00a016c0 | part_00065.c:12309 | 411 |
| 87 | `FUN_00a27550` | 0x00a27550 | part_00067.c:183 | 408 |
| 88 | `FUN_0064d7d0` | 0x0064d7d0 | part_00027.c:2498 | 400 |
| 89 | `FUN_009f1610` | 0x009f1610 | part_00064.c:17012 | 398 |
| 90 | `FUN_009f0b10` | 0x009f0b10 | part_00064.c:16348 | 395 |
| 91 | `FUN_009f1540` | 0x009f1540 | part_00064.c:16954 | 391 |
| 92 | `FUN_006c80d0` | 0x006c80d0 | part_00032.c:7399 | 375 |
| 93 | `FUN_0052c330` | 0x0052c330 | part_00013.c:16425 | 367 |
| 94 | `FUN_006c7ee0` | 0x006c7ee0 | part_00032.c:7253 | 365 |
| 95 | `FUN_009fdbb0` | 0x009fdbb0 | part_00065.c:9236 | 363 |
| 96 | `FUN_00436ad0` | 0x00436ad0 | part_00003.c:3163 | 360 |
| 97 | `FUN_007390d0` | 0x007390d0 | part_00038.c:2046 | 359 |
| 98 | `FUN_005f0190` | 0x005f0190 | part_00022.c:7809 | 353 |
| 99 | `FUN_006c6cb0` | 0x006c6cb0 | part_00032.c:6146 | 352 |
| 100 | `FUN_0042eab0` | 0x0042eab0 | part_00002.c:10640 | 348 |

## Reproducing

```sql
WITH c AS (SELECT dst_id, COUNT(*) AS callers FROM edges GROUP BY dst_id),
agg AS (SELECT CASE WHEN s.name LIKE 'thunk_%' THEN substr(s.name,7) ELSE s.name END AS nm,
               MAX(c.callers) AS callers, MIN(s.id) AS sid
        FROM c JOIN symbols s ON s.id = c.dst_id GROUP BY nm),
fn AS (SELECT sym_id, MIN(file_id) AS file_id, MIN(start_line) AS ln
       FROM functions WHERE sym_id IS NOT NULL GROUP BY sym_id),
r AS (SELECT a.nm AS nm, a.callers AS callers, fl.path AS file,
             COALESCE(fn.ln, s.line) AS ln,
             ROW_NUMBER() OVER (ORDER BY a.callers DESC, a.nm) AS rk
      FROM agg a JOIN symbols s ON s.id = a.sid
      LEFT JOIN fn ON fn.sym_id = a.sid
      LEFT JOIN files fl ON fl.id = COALESCE(fn.file_id, s.file_id))
SELECT rk, nm, fl.path, ln, callers FROM r ORDER BY rk LIMIT 100;
```

Run with:

```
gamedb sql -r C:\Users\Administrator\bf4_re\sp_src --json --sql "<query above>"
```

(`gamedb sql` prints nothing without `--json`; `-r` is a global flag and must follow the
subcommand.)

