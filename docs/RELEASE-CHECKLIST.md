# Release checklist

The repo is **public** (the owner made it public on 2026-12-23). Items not ticked are still open. Owner decisions are marked
**(owner)**.

## Already checked on 2026-12-18 (export of that day)

- [x] **No game files.** The export refuses `.forge .data .pack .bin .dds .bik .wem .bnk .save .exe
  .dll .asi .pdb .lib .obj .i64 .idb` and anything over 1 MB (one exception: `known-hashes.bin`,
  below). Command: `tools/export_workspace.py` — every skipped file is listed in its report.
- [x] **No decompiler dumps as files.** `ac4-decomp/`, `decomp/`, IDA databases, the shader
  disassembly (`graphics/data/dis_*.txt`) and the decompiled pause-menu ActionScript
  (`menuPausePastRoot-mod.as`) are excluded.
- [x] **No secrets.** Regex scan for GitHub/AWS/OpenAI/Slack tokens, private keys, client secrets,
  passwords, API keys, EOS ids, Steam ids, webhooks: 0 hits outside Dear ImGui's own
  `is_password` variable.
- [x] **No personal addresses.** Radmin VPN addresses of real machines (`26.x.x.x`) are redacted by
  the export.
- [x] **Rust builds from this tree.** `cargo check` passes for `map-studio`, `outfit-studio`,
  `blunderbuss/dump`, `healing/tools/wscan`, `weapons/tools/wscan` (with BF-RW present locally).
- [ ] **C++ plugins build from this tree.** Not tried yet; their `build.bat` files were written for
  the local workspaces.

## Checked on 2026-12-21 (collaborator package)

- [x] **Scan of the whole tree** for tokens, keys, emails, Steam and EOS ids, private network addresses and executables:
  none found. Private network addresses in the notes were redacted.
- [x] **Long decompiler listings removed** from 56 notes (98 listings, replaced by their addresses), and quoted source
  lines removed from the 972 claims. Short fragments remain, so item 3 below is reduced, not closed.
- [x] **History.** Rewritten on 2026-12-28 on the owner's go: the public history starts from one cleaned commit, so the
  untrimmed listings and the old save folder name of the first commits are gone from it (a local backup keeps them).
- [x] **Rust builds and tests pass** from this tree with BF-RW beside it.
- [ ] **C++ plugins build from this tree.** Still not tried.
- [x] **Save folder name.** The old folder name is replaced by `saves` everywhere (the export does it).

## Checked on 2026-12-28 (push of the work since 12-19)

- [x] Same scans on the whole tree (tokens, keys, emails, Steam ids, VPN addresses, the old save folder name): none left.
- [x] New folders hold only our own code and notes: `stealth/` and `wait/` take only our own Community Patches modules
  (`CrouchPad`, `Wait`), never the Community Patches tree itself; `first-person/` is notes only.
- [x] `blunderbuss/tools/refl.py` (adapted from BF-RW) removed; `REFL-NOTE.md` says where to get it.
- [x] Graphics is the build accepted for the main install; unfinished PBR and bounce-light work is not included.
- [ ] C++ builds from this tree: still not tried.

## Still open

1. **BF-RW / `bf_assets` (owner).** Every Rust tool depends on `bf_assets` from
   `rdev-rna/BF-RW`, a **private repo with no licence**. `blunderbuss/tools/refl.py` was copied
   from BF-RW's `forge_reflect`. **rdev-rna is a friend of the owner and said it is OK to use
   (relayed by the owner, 2026-12-18).** Still open: the code needs a public home and a licence
   (BF-RW made public with a LICENSE file, or `bf_assets` vendored here under a licence she picks),
   because a public build cannot reach a private repo.
2. **Licence for our own code (owner).** No `LICENSE` file yet. MIT is the usual choice for game
   mods with source; GPL would block mixing with closed tools. Third-party pieces already carry
   theirs: Dear ImGui (MIT), three.js (MIT).
3. **Decompiled excerpts inside research notes.** 46 notes under `research/coop/` quote short
   Hex-Rays pseudo-code for the functions they explain (list: the export report's `flagged`
   section). Common practice in modding write-ups, but each should be cut to the lines the
   argument needs, or replaced by a prose description + address.
4. **PS3 / Xbox 360 symbol material.** Some notes cite names from the PS3 build's symbol list and
   an X360 MP PDB. The dumps themselves are excluded; the names in prose are facts, but decide
   whether to mention the sources.
5. **`map-studio/.../known-hashes.bin`.** A sorted list of 32-bit CRC values (no names), derived
   from the AC4Tweaker multi-game dictionary. Numbers only, but it is derived data from a
   third-party file.
6. **Screenshots.** `map-studio/docs/evidence/*.jpg` and `.png` are our own in-game captures
   (resized). Fine for a mod page; keep them small.
7. **Co-op submodule.** `Davidoff-byte/AC4Coop` is already public and contains `decomp/`
   (hand-rewritten reconstructions of ~170 game functions) and `ops/` evidence. Review it with the
   same rules before advertising it.
8. **Local paths.** Scripts and docs mention `D:\AC4-*`, `C:\Users\Administrator\...`. Harmless, but
   the build scripts should take paths from an environment variable or a config file.
9. **Map files.** Built mod forges contain Ubisoft data. Release only the tools and the
   `.ac4map` edit lists, never a built `DataPC_*.forge` (Map Studio's own sharing already works
   this way).

