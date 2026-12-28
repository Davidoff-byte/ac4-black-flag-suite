# Architecture

The editor's layers, and what crosses each boundary. The governing constraint is D-002 and D-003:
the format layer is a **plain library with no GUI dependency**, drivable headlessly, and read-only
until it round-trips.

## Layer map

```
  ui/            Qt widgets: world tree, inspector, tools, brushes
    |            (consumes the document model only)
  viewport/      render, camera, picking, gizmos
    |
  world/         DOCUMENT MODEL - the editor's authority for edits
    |            World, Object, Transform, Component, DataLayer, Cell,
    |            undo/redo commands, dirty tracking, save/open
  resources/     typed resource bodies (Entity, Visual, Grid, Floor, TNL, BuildTable...)
    |            registry: class_hash -> parser
  forge/         container: header, FileSet chain, index/info records,
    |            container decompression, resource records
  binary/        primitives: LE ints, tagged ObjectPtr, 10-byte Reference,
    |            LString, DynamicProperty, position-tracking read/write
  hash/          crc32 class hashing, Adler-32, Hashes.hl (LZMA2) lookup
  compress/      LZO1X, raw/stored passthrough
```

Plus three modules that sit alongside rather than inside:

- **`reflect/`** — the descriptor walker. Reads class-info descriptors
  (`class_info+0x54` count; descriptor `+0x04` name crc, type `(+0x0C>>16)&0x3F`,
  offset `+0x10>>18`) and exposes **typed field read and write** over a component body. This is
  what turns "there is a component of 0x13F0 bytes" into "these are its fields". Nothing else in
  the project can edit an arbitrary component without it.
- **`terrain/`** — the CABAC codec, TNL chunk decode/encode, floor raster, and the editable
  heightfield. Deliberately its own subtree because its codec is the only part of the project that
  is a port of a published standard rather than a reverse-engineered container.
- **`verify/`** — every phase oracle as a runnable check. Kept separate from the code under test so
  the checker never shares the bug it is checking for.

## What crosses each boundary

| Boundary | Payload |
|---|---|
| `binary` ↔ `forge` | primitives with exact byte positions; errors carry field + offset + file |
| `forge` ↔ `resources` | `(class_hash, name, prefix, body_bytes)` — **no knowledge of what a body means** |
| `resources` ↔ `world` | typed records with identity; references resolved to object handles |
| `world` ↔ `viewport`/`ui` | the document model; **serialization is never called from the GUI** |

The forge layer knows nothing about entities. The resource layer knows nothing about editing. The
document layer knows nothing about where the bytes came from.

## The four invariants

**1. Unknown bytes are preserved, never discarded.**
Every parsed record keeps its uninterpreted remainder, and every field it did not claim. This is
what makes D-010's no-change repack achievable at all: the serializer must be able to reproduce a
record it does not fully understand. A parser that consumes what it recognizes and drops the rest
cannot round-trip, and without round-trip there is no trustworthy writer.

**2. `serialize(parse(x)) == x` is a test, not an aspiration.**
For every class we claim to support, byte-exact re-serialization is the acceptance criterion
(phase 1). The first differing offset is the output that matters.

**3. The document model is the only authority.**
`serialize` is a pure function `document → bytes`. No viewport state, no GUI object, and no
in-memory engine structure participates. This is what makes edits testable headlessly.

**4. Authored and generated objects are different kinds.**
Scenery assembled by the BuildTable/EntityBuilder system is produced at load from table rows, and
the template's own `GlobalMatrix` is **ignored at spawn** (C9). An editor that treats a generated
object as an editable fixed object will appear to work and change nothing. The document model must
distinguish them, and an edit to a generated object must be redirected to its **source rows**.

## Failure behaviour

Malformed data fails loudly: the field name, the offset, and the file. A tolerant reader that
guesses is worse than one that stops, because it silently shifts every subsequent offset and
produces plausible garbage — which is exactly the failure mode a map editor cannot afford.

## Invariant checks worth building early

- **Terrain ↔ ocean coherence.** `OceanTopology` masks define shallow water and shoreline
  (C22). Any heightfield edit near the coast must be checked against them, or the water surface
  will visibly intersect the land. This is a document-level validity check, not a polish item.
- **Terrain ↔ placement coherence.** Objects seat on terrain via `FloorOffsetFromPivot` /
  `FloorOffsetBias` on Visual (C10 area). Moving terrain under a placed object changes whether it
  floats, so an edit to either side invalidates the other.
- **Game-directory protection.** No write path may target `GAME_DIR`. Enforced at the write
  boundary, not by convention (`paths.GAME_PROTECTED`).
