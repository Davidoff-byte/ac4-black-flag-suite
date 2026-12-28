//! The write path: container and forge serialization.
//!
//! Everything here is downstream of `docs/DECISIONS.md` D-003 (read-only until the read model
//! round-trips, which it now does — `docs/evidence/phase0-container-oracles-2026-12-04.md`) and
//! D-010 (a no-change repack must reproduce the original before any semantic edit is attempted).
//!
//! # No LZO compressor is required
//!
//! AC4's container format explicitly allows a block to be **stored rather than compressed**: the
//! stored pair is `{u16 uncompressed, u16 compressed}`, and when the two are equal the engine copies
//! the bytes instead of running LZO1X (`FORMATS.md` §1.6). Retail already relies on this — "big
//! TextureMaps are mostly stored (uncompressed) blocks" — so the raw path is exercised by the
//! shipping game on every load.
//!
//! That removes the single largest technical risk from the write path (`CLAIMS.md` C47): we can emit
//! **valid** forge data today, at the cost of a larger file, and add an encoder later purely for size.
//! Correctness first.
//!
//! # What is rebuilt, and what is copied
//!
//! A repack keeps the source's header and table region byte-for-byte except for the index and info
//! records it must update, and copies every datafile's **stored bytes verbatim** unless that entry was
//! explicitly replaced. So a no-change repack should reproduce the source exactly, and a one-resource
//! edit should differ in exactly one datafile — which is what makes D-010's oracle meaningful.

use std::collections::HashMap;
use std::path::{Path, PathBuf};

use crate::adler::adler32;
use crate::error::{Error, Result};
use crate::layout::{
    self, class_hash, EntryRecord, FileReader, FileSet, ForgeHeader, CONTAINER_MAGIC, FORGE_PADDING,
    FORGE_VERSION,
};

/// Maximum uncompressed block size the format's `u16` fields allow.
pub const MAX_BLOCK: usize = 0x8000;

/// How a block was emitted.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum BlockMode {
    /// `uncompressed == compressed`; the engine copies the bytes.
    Stored,
}

/// Serialize `data` as one `CompressedFileData` container with every block stored raw.
///
/// Layout (`FORMATS.md` §1.6): 8-byte magic, `i16` version, `u8` algorithm, two `u16` maxima, a `u16`
/// block count, the block table, then per block a `u32` Adler-32 of the **stored** bytes followed by
/// those bytes.
pub fn container(data: &[u8]) -> Vec<u8> {
    let blocks: Vec<&[u8]> = if data.is_empty() {
        Vec::new()
    } else {
        data.chunks(MAX_BLOCK).collect()
    };

    let mut out = Vec::with_capacity(data.len() + 64 + blocks.len() * 8);

    out.extend_from_slice(&CONTAINER_MAGIC.to_le_bytes());
    out.extend_from_slice(&1i16.to_le_bytes()); // version = 1
    out.push(0); // algorithm = 0
    out.extend_from_slice(&(MAX_BLOCK as u16).to_le_bytes());
    out.extend_from_slice(&(MAX_BLOCK as u16).to_le_bytes());
    out.extend_from_slice(&(blocks.len() as u16).to_le_bytes());

    // Block table: every block is stored, so both sizes are the block length.
    for b in &blocks {
        out.extend_from_slice(&(b.len() as u16).to_le_bytes());
        out.extend_from_slice(&(b.len() as u16).to_le_bytes());
    }

    // Then the blocks, each preceded by its checksum over the stored bytes.
    for b in &blocks {
        out.extend_from_slice(&adler32(b).to_le_bytes());
        out.extend_from_slice(b);
    }

    out
}

/// Serialize a datafile: `prefetch`, then the header table container, then the data stream container.
///
/// `resources` must be in the order the data stream should carry, with the root first.
/// `prefetch` is the original prefetch block, preserved rather than regenerated — its layout
/// (`PrefetchFileInfo`) is listed as unresolved in `FORMATS.md` §F5, so we do not invent one.
pub fn datafile(
    resources: &[bf_assets::container::Resource],
    prefetch: &[u8],
) -> Result<Vec<u8>> {
    // --- header table (decompressed container 1): u16 count, then 14-byte records ---
    let mut table = Vec::with_capacity(2 + resources.len() * 14);
    table.extend_from_slice(&(resources.len() as u16).to_le_bytes());

    let mut stream = Vec::new();
    // --- data stream (decompressed container 2): the records back to back ---
    for r in resources {
        let body = &r.body;
        let prefix = [0u8; 1]; // 0x00 for every class we currently write
        let record_size = 12 + r.name.len() + prefix.len() + body.len();

        table.extend_from_slice(&r.id.to_le_bytes());
        table.extend_from_slice(&(record_size as u32).to_le_bytes());
        table.extend_from_slice(&0u16.to_le_bytes()); // flags

        stream.extend_from_slice(&r.class.to_le_bytes());
        stream.extend_from_slice(&(body.len() as i32).to_le_bytes());
        stream.extend_from_slice(&(r.name.len() as u32).to_le_bytes());
        stream.extend_from_slice(r.name.as_bytes());
        stream.extend_from_slice(&prefix);
        stream.extend_from_slice(body);
    }

    let mut out = Vec::with_capacity(4 + prefetch.len() + table.len() + stream.len() + 128);
    out.extend_from_slice(&(prefetch.len() as u32).to_le_bytes());
    out.extend_from_slice(prefetch);
    out.extend_from_slice(&container(&table));
    out.extend_from_slice(&container(&stream));
    Ok(out)
}

/// A block's location inside a container, for verbatim copying.
#[derive(Debug, Clone, Copy)]
struct BlockLoc {
    /// Where the block's `u32` checksum sits.
    checksum_at: usize,
    /// Where the block's stored bytes start.
    data_at: usize,
    /// Stored (possibly compressed) length.
    compressed: u16,
    /// Uncompressed length.
    uncompressed: u16,
}

/// Everything needed to rebuild a container without touching blocks we did not change.
#[derive(Debug, Clone)]
struct ContainerLayout {
    at: usize,
    end: usize,
    blocks: Vec<BlockLoc>,
}

fn le_u16(b: &[u8], at: usize) -> Result<u16> {
    b.get(at..at + 2)
        .map(|s| u16::from_le_bytes([s[0], s[1]]))
        .ok_or(Error::Truncated {
            what: "u16",
            offset: at as u64,
            need: 2,
            have: b.len().saturating_sub(at),
        })
}

fn le_u32(b: &[u8], at: usize) -> Result<u32> {
    b.get(at..at + 4)
        .map(|s| u32::from_le_bytes([s[0], s[1], s[2], s[3]]))
        .ok_or(Error::Truncated {
            what: "u32",
            offset: at as u64,
            need: 4,
            have: b.len().saturating_sub(at),
        })
}

fn le_u64(b: &[u8], at: usize) -> Result<u64> {
    b.get(at..at + 8)
        .map(|s| u64::from_le_bytes(s.try_into().unwrap()))
        .ok_or(Error::Truncated {
            what: "u64",
            offset: at as u64,
            need: 8,
            have: b.len().saturating_sub(at),
        })
}

/// Parse a container's header and block table without reading the blocks.
fn container_layout(b: &[u8], at: usize) -> Result<ContainerLayout> {
    let magic = le_u64(b, at)?;
    if magic != CONTAINER_MAGIC {
        return Err(Error::BadContainerMagic {
            offset: at as u64,
            found: magic,
        });
    }
    let block_count = le_u16(b, at + 15)? as usize;
    let table_at = at + 17;

    let mut blocks = Vec::with_capacity(block_count);
    let mut pos = table_at + block_count * 4;
    for i in 0..block_count {
        let t = table_at + i * 4;
        let uncompressed = le_u16(b, t)?;
        let compressed = le_u16(b, t + 2)?;
        blocks.push(BlockLoc {
            checksum_at: pos,
            data_at: pos + 4,
            compressed,
            uncompressed,
        });
        pos += 4 + compressed as usize;
    }

    Ok(ContainerLayout {
        at,
        end: pos,
        blocks,
    })
}

/// Patch several resources inside one datafile, re-encoding only the blocks they touch.
///
/// Grouping matters: two entities usually live in the same datafile, and patching them one at a time
/// would rebuild the entry twice from the original bytes and lose the first change.
pub fn patch_datafile_many(stored: &[u8], edits: &[(u64, Vec<u8>)]) -> Result<Vec<u8>> {
    let prefetch_len = le_u32(stored, 0)? as usize;
    let c1 = container_layout(stored, 4 + prefetch_len)?;
    let c2 = container_layout(stored, c1.end)?;

    let (mut stream, _) =
        bf_assets::container::decode_container(stored, c2.at).map_err(|detail| Error::Layout {
            what: "patch_datafile/decode",
            offset: c2.at as u64,
            detail,
        })?;

    let mut changed: Vec<std::ops::Range<usize>> = Vec::with_capacity(edits.len());
    for (id, new_data) in edits {
        let (start, len) = locate_resource_data(&stream, *id)?;
        if len != new_data.len() {
            return Err(Error::Layout {
                what: "patch_datafile",
                offset: c2.at as u64,
                detail: format!(
                    "resource 0x{id:X} has {len} serialized bytes; the replacement has {}",
                    new_data.len()
                ),
            });
        }
        stream[start..start + len].copy_from_slice(new_data);
        changed.push(start..start + len);
    }

    let mut new_table: Vec<u8> = Vec::with_capacity(c2.blocks.len() * 4);
    let mut new_blocks: Vec<u8> = Vec::new();
    let mut unc_cursor = 0usize;

    for blk in &c2.blocks {
        let range = unc_cursor..unc_cursor + blk.uncompressed as usize;
        unc_cursor += blk.uncompressed as usize;

        if changed.iter().any(|c| ranges_overlap(&range, c)) {
            let bytes = &stream[range];
            let n = bytes.len() as u16;
            new_table.extend_from_slice(&n.to_le_bytes());
            new_table.extend_from_slice(&n.to_le_bytes());
            new_blocks.extend_from_slice(&adler32(bytes).to_le_bytes());
            new_blocks.extend_from_slice(bytes);
        } else {
            new_table.extend_from_slice(&blk.uncompressed.to_le_bytes());
            new_table.extend_from_slice(&blk.compressed.to_le_bytes());
            new_blocks.extend_from_slice(&stored[blk.checksum_at..blk.data_at]);
            new_blocks
                .extend_from_slice(&stored[blk.data_at..blk.data_at + blk.compressed as usize]);
        }
    }

    let mut out = Vec::with_capacity(stored.len() + 1024);
    out.extend_from_slice(&stored[..c2.at]);
    out.extend_from_slice(&CONTAINER_MAGIC.to_le_bytes());
    out.extend_from_slice(&stored[c2.at + 8..c2.at + 15]);
    out.extend_from_slice(&(c2.blocks.len() as u16).to_le_bytes());
    out.extend_from_slice(&new_table);
    out.extend_from_slice(&new_blocks);
    Ok(out)
}

/// Patch one resource inside a datafile. Thin wrapper over [`patch_datafile_many`].
pub fn patch_datafile(stored: &[u8], resource_id: u64, new_data: &[u8]) -> Result<Vec<u8>> {
    patch_datafile_many(stored, &[(resource_id, new_data.to_vec())])
}

fn ranges_overlap(a: &std::ops::Range<usize>, b: &std::ops::Range<usize>) -> bool {
    a.start < b.end && b.start < a.end
}

/// Walk a decompressed data stream and return `(offset, length)` of one resource's serialized
/// fields — the region after the 13-byte body prologue.
fn locate_resource_data(stream: &[u8], resource_id: u64) -> Result<(usize, usize)> {
    let mut pos = 0usize;
    while pos + 12 <= stream.len() {
        let body_size = le_u32(stream, pos + 4)? as usize;
        let name_len = le_u32(stream, pos + 8)? as usize;
        let mut cursor = pos + 12 + name_len;

        let prefix_len = match stream.get(cursor) {
            Some(0x00) => 1,
            Some(0x01) => {
                let n = le_u32(stream, cursor + 4)? as usize;
                8 + 12 * n
            }
            _ => 1,
        };
        cursor += prefix_len;

        let body_at = cursor;
        let body_end = body_at + body_size;
        if body_end > stream.len() {
            return Err(Error::Layout {
                what: "locate_resource_data",
                offset: pos as u64,
                detail: format!("record body runs past the stream ({body_end} > {})", stream.len()),
            });
        }

        if body_size >= 13 {
            let id = le_u64(stream, body_at + 1)?;
            if id == resource_id {
                return Ok((body_at + 13, body_size - 13));
            }
        }

        pos = body_end;
    }

    Err(Error::Layout {
        what: "locate_resource_data",
        offset: 0,
        detail: format!("resource 0x{resource_id:X} not found in the data stream"),
    })
}

/// Rebuild a `Resource` with new serialized fields, keeping its 13-byte body prologue consistent.
///
/// The body is `u8 1`, `u64 id`, `u32 class`, then the fields. `Resource::data()` returns the fields
/// only, so replacing them means re-emitting the prologue. Doing this here — rather than letting a
/// caller build a body by hand — keeps id and class from drifting out of step with the resource.
pub fn resource_with_data(
    original: &bf_assets::container::Resource,
    new_data: &[u8],
) -> bf_assets::container::Resource {
    let mut body = Vec::with_capacity(13 + new_data.len());
    body.push(1u8);
    body.extend_from_slice(&original.id.to_le_bytes());
    body.extend_from_slice(&original.class.to_le_bytes());
    body.extend_from_slice(new_data);

    bf_assets::container::Resource {
        id: original.id,
        class: original.class,
        name: original.name.clone(),
        body,
    }
}

/// Facts about a completed repack.
#[derive(Debug, Clone)]
pub struct WriteReport {
    /// Where the file was written.
    pub out: PathBuf,
    /// Bytes written.
    pub bytes: u64,
    /// Bytes in the source.
    pub source_bytes: u64,
    /// Entries copied.
    pub entries: usize,
    /// Entries whose stored bytes were replaced.
    pub replaced: usize,
    /// Offset the first data blob landed at.
    pub first_blob: u64,
    /// Replacements written in place, inside the entry's original slot.
    pub in_place: usize,
    /// Replacements appended past the original data region.
    pub appended: usize,
    /// Bytes appended past the original data region (0 when everything fitted in place).
    pub appended_bytes: u64,
    /// Which placement strategy ran: `"in-place"` or `"contiguous"`.
    pub strategy: &'static str,
    /// True if the output size is a 32 KiB multiple (oracle P0.3).
    pub padded: bool,
}

/// Rewrites a forge.
///
/// Reads the source, lets a caller replace individual datafiles' **stored bytes**, and writes a new
/// forge with consistent tables. The header and the table region are preserved; only the index and
/// info records that describe changed entries are touched.
pub struct ForgeWriter {
    source: PathBuf,
    header: ForgeHeader,
    sets: Vec<FileSet>,
    entries: Vec<EntryRecord>,
    /// Entry global index → replacement stored bytes.
    replacements: HashMap<usize, Vec<u8>>,
    /// How many replacements took the surgical (block-level) path.
    surgical: usize,
    /// How many fell back to a full datafile rebuild, and why the last one did.
    full_rebuild: usize,
    last_fallback: Option<String>,
}

impl ForgeWriter {
    /// Open a forge for rewriting. Nothing is read until an entry is replaced or `write_to` runs.
    ///
    /// Only forge v27 is writable: forge v26 (`multi/`) has read-only support, so any write path
    /// (`repack`, `move`, `apply`, `verify-repack`) refuses v26 here with a clear error instead of
    /// producing a corrupt forge.
    pub fn open(source: &Path) -> Result<Self> {
        let mut reader = FileReader::open(source)?;
        let header = layout::forge_header(&mut reader)?;
        if header.version != FORGE_VERSION {
            return Err(Error::Layout {
                what: "ForgeWriter::open",
                offset: 0,
                detail: format!(
                    "v{} read-only: writing not supported (forge version {}; this editor writes v27 forges only)",
                    header.version, header.version
                ),
            });
        }
        let sets = layout::walk_filesets(&mut reader, &header)?;
        let entries = layout::walk_entries(&mut reader, &sets, header.version)?;
        Ok(ForgeWriter {
            source: source.to_path_buf(),
            header,
            sets,
            entries,
            replacements: HashMap::new(),
            surgical: 0,
            full_rebuild: 0,
            last_fallback: None,
        })
    }

    /// The parsed header.
    pub fn header(&self) -> &ForgeHeader {
        &self.header
    }

    /// Every entry, in table order.
    pub fn entries(&self) -> &[EntryRecord] {
        &self.entries
    }

    /// Replace one datafile's stored bytes, by global index.
    pub fn set_entry_stored(&mut self, global_index: usize, bytes: Vec<u8>) -> Result<()> {
        if !self.entries.iter().any(|e| e.global_index == global_index as i64) {
            return Err(Error::Layout {
                what: "ForgeWriter::set_entry_stored",
                offset: 0,
                detail: format!("no entry with global index {global_index}"),
            });
        }
        self.replacements.insert(global_index, bytes);
        Ok(())
    }

    /// Replace several resources inside one entry in a single pass.
    ///
    /// This is the one to use when more than one resource in a datafile changes: patching them
    /// separately would rebuild the entry from the original bytes each time and keep only the last.
    pub fn replace_resources_data(
        &mut self,
        global_index: usize,
        edits: &[(u64, Vec<u8>)],
    ) -> Result<usize> {
        let entry = self
            .entries
            .iter()
            .find(|e| e.global_index == global_index as i64)
            .ok_or_else(|| Error::Layout {
                what: "replace_resources_data",
                offset: 0,
                detail: format!("no entry with global index {global_index}"),
            })?
            .clone();

        if edits.is_empty() {
            return Ok(0);
        }

        let mut reader = FileReader::open(&self.source)?;
        let mut stored = vec![0u8; entry.size_on_disk.max(0) as usize];
        reader.read_exact_at(entry.offset, &mut stored)?;

        match patch_datafile_many(&stored, edits) {
            Ok(patched) => {
                self.surgical += 1;
                self.replacements.insert(global_index, patched);
                return Ok(0);
            }
            Err(e) => {
                self.last_fallback = Some(e.to_string());
            }
        }
        self.full_rebuild += 1;

        // Fall back to a full rebuild of this datafile, applying every edit.
        let prefetch = read_prefetch(&mut reader, entry.offset)?;
        let mut resources = bf_assets::container::read_datafile(&stored).map_err(|detail| {
            Error::Layout {
                what: "replace_resources_data/decode",
                offset: entry.offset,
                detail,
            }
        })?;

        for (resource_id, new_data) in edits {
            let Some(r) = resources.iter_mut().find(|r| r.id == *resource_id) else {
                return Err(Error::Layout {
                    what: "replace_resources_data",
                    offset: entry.offset,
                    detail: format!(
                        "entry {:?} has no resource with id 0x{resource_id:X}",
                        entry.info.name
                    ),
                });
            };
            *r = resource_with_data(r, new_data);
        }

        let rebuilt = datafile(&resources, &prefetch)?;
        let n = resources.len();
        self.replacements.insert(global_index, rebuilt);
        Ok(n)
    }

    /// Replace one resource inside one entry, leaving the entry's other resources intact.
    ///
    /// When the replacement is the **same length** as the original serialized fields (true for a
    /// transform edit), this patches the existing datafile in place via [`patch_datafile`], which
    /// re-encodes only the blocks the change touches. Otherwise it rebuilds the datafile, which is
    /// larger because every block is then stored rather than compressed.
    ///
    /// Returns the number of resources in the datafile.
    pub fn replace_resource_data(
        &mut self,
        global_index: usize,
        resource_id: u64,
        new_data: &[u8],
    ) -> Result<usize> {
        let entry = self
            .entries
            .iter()
            .find(|e| e.global_index == global_index as i64)
            .ok_or_else(|| Error::Layout {
                what: "replace_resource_data",
                offset: 0,
                detail: format!("no entry with global index {global_index}"),
            })?
            .clone();

        let mut reader = FileReader::open(&self.source)?;
        let mut stored = vec![0u8; entry.size_on_disk.max(0) as usize];
        reader.read_exact_at(entry.offset, &mut stored)?;

        // Try the surgical path first: same serialized length means block boundaries are unchanged,
        // so only the touched blocks are re-encoded.
        match patch_datafile(&stored, resource_id, new_data) {
            Ok(patched) => {
                self.surgical += 1;
                self.replacements.insert(global_index, patched);
                return Ok(0);
            }
            Err(e) => {
                // Recorded, not swallowed: a fallback changes the output's size substantially, and a
                // caller should be able to see that it happened and why.
                self.last_fallback = Some(e.to_string());
            }
        }
        self.full_rebuild += 1;

        // Fall back to a full rebuild of this datafile.
        let prefetch = read_prefetch(&mut reader, entry.offset)?;
        let mut resources = bf_assets::container::read_datafile(&stored).map_err(|detail| {
            Error::Layout {
                what: "replace_resource_data/decode",
                offset: entry.offset,
                detail,
            }
        })?;

        let mut found = false;
        for r in resources.iter_mut() {
            if r.id == resource_id {
                *r = resource_with_data(r, new_data);
                found = true;
                break;
            }
        }
        if !found {
            return Err(Error::Layout {
                what: "replace_resource_data",
                offset: entry.offset,
                detail: format!(
                    "entry {:?} has no resource with id 0x{resource_id:X}",
                    entry.info.name
                ),
            });
        }

        let rebuilt = datafile(&resources, &prefetch)?;
        let n = resources.len();
        self.replacements.insert(global_index, rebuilt);
        Ok(n)
    }

    /// How many entries have been replaced.
    pub fn replaced_count(&self) -> usize {
        self.replacements.len()
    }

    /// How many replacements took the surgical block-level path, and how many were full rebuilds.
    pub fn paths_taken(&self) -> (usize, usize) {
        (self.surgical, self.full_rebuild)
    }

    /// Why the most recent replacement fell back to a full rebuild, if it did.
    pub fn last_fallback(&self) -> Option<&str> {
        self.last_fallback.as_deref()
    }

    /// Write the rebuilt forge to `out`.
    ///
    /// **Refuses to write into the game install** — that check is not left to callers.
    pub fn write_to(&self, out: &Path) -> Result<WriteReport> {
        if crate::paths::is_game_path(out) {
            return Err(Error::Layout {
                what: "ForgeWriter::write_to",
                offset: 0,
                detail: format!(
                    "refusing to write {}: it is inside the game install, which is read-only \
                     (DECISIONS.md D-003). Write to work/ and deploy deliberately.",
                    out.display()
                ),
            });
        }

        let mut reader = FileReader::open(&self.source)?;
        let source_bytes = reader.len();

        // The table region ends where the first data blob starts.
        let first_blob = self
            .entries
            .iter()
            .map(|e| e.offset)
            .min()
            .ok_or_else(|| Error::Layout {
                what: "write_to",
                offset: 0,
                detail: "forge has no entries".into(),
            })?;

        // Where the original data region ends. Retail forges have gaps between blobs, so this is
        // `max(offset + size)` rather than the file length.
        let data_end = self
            .entries
            .iter()
            .map(|e| e.offset + e.size_on_disk.max(0) as u64)
            .max()
            .unwrap_or(first_blob);

        // ---- 1. Copy the prefix (header + tables), then the original data region verbatim ----
        let mut prefix = vec![0u8; first_blob as usize];
        reader.read_exact_at(0, &mut prefix)?;

        let region_len = (data_end - first_blob) as usize;
        let mut region = vec![0u8; region_len];
        reader.read_exact_at(first_blob, &mut region)?;

        // Every entry offset that could bound a slot, so an in-place write knows its headroom.
        let mut offsets: Vec<u64> = self.entries.iter().map(|e| e.offset).collect();
        offsets.sort_unstable();
        offsets.dedup();

        let headroom = |e: &EntryRecord| -> u64 {
            let next = offsets
                .iter()
                .copied()
                .find(|o| *o > e.offset)
                .unwrap_or(data_end);
            next.saturating_sub(e.offset)
        };

        // Strategy: keep everything where it is when every patch fits its slot, so a no-change
        // repack is byte-identical and a small edit stays byte-local. If a patch will not fit,
        // rebuild the data region contiguously — offsets move, but the file grows only by the patch
        // delta instead of duplicating a multi-megabyte datafile.
        let all_fit = self
            .entries
            .iter()
            .filter_map(|e| {
                self.replacements
                    .get(&(e.global_index as usize))
                    .map(|b| b.len() as u64 <= headroom(e))
            })
            .all(|fits| fits);

        let mut appended_blobs: Vec<u8> = Vec::new();
        let mut in_place = 0usize;
        let mut appended = 0usize;
        let strategy;
        let data_region: Vec<u8>;

        if all_fit {
            strategy = "in-place";
            for e in &self.entries {
                let Some(bytes) = self.replacements.get(&(e.global_index as usize)) else {
                    continue;
                };
                let new_size = bytes.len() as u32;
                let (idx_at, info_at) = self.record_locations(e)?;

                if new_size as u64 <= headroom(e) {
                    let at = (e.offset - first_blob) as usize;
                    region[at..at + bytes.len()].copy_from_slice(bytes);
                    write_u32_at(&mut prefix, (idx_at + 0x10) as usize, new_size)?;
                    write_u32_at(&mut prefix, info_at as usize, new_size)?;
                    in_place += 1;
                } else {
                    let at = data_end + appended_blobs.len() as u64;
                    write_u64_at(&mut prefix, idx_at as usize, at)?;
                    write_u32_at(&mut prefix, (idx_at + 0x10) as usize, new_size)?;
                    write_u32_at(&mut prefix, info_at as usize, new_size)?;
                    appended_blobs.extend_from_slice(bytes);
                    appended += 1;
                }
            }
            data_region = region;
        } else {
            strategy = "contiguous";
            let mut order: Vec<&EntryRecord> = self.entries.iter().collect();
            order.sort_by_key(|e| e.offset);

            let mut rebuilt: Vec<u8> = Vec::with_capacity(region_len + 65536);
            let mut cursor = first_blob;

            for e in &order {
                let (idx_at, info_at) = self.record_locations(e)?;
                match self.replacements.get(&(e.global_index as usize)) {
                    Some(bytes) => {
                        let new_size = bytes.len() as u32;
                        write_u64_at(&mut prefix, idx_at as usize, cursor)?;
                        write_u32_at(&mut prefix, (idx_at + 0x10) as usize, new_size)?;
                        write_u32_at(&mut prefix, info_at as usize, new_size)?;
                        rebuilt.extend_from_slice(bytes);
                        cursor += new_size as u64;
                        appended += 1; // resized/rebuilt
                    }
                    None => {
                        let old_size = e.size_on_disk.max(0) as u64;
                        if cursor == e.offset {
                            in_place += 1; // unmoved
                        } else {
                            write_u64_at(&mut prefix, idx_at as usize, cursor)?;
                        }
                        let a = (e.offset - first_blob) as usize;
                        rebuilt.extend_from_slice(&region[a..a + old_size as usize]);
                        cursor += old_size;
                    }
                }
            }
            data_region = rebuilt;
        }

        // ---- 3. Assemble and pad to a 32 KiB multiple ----
        let mut out_bytes: Vec<u8> =
            Vec::with_capacity(data_region.len() + appended_blobs.len() + FORGE_PADDING as usize);
        out_bytes.extend_from_slice(&prefix);
        out_bytes.extend_from_slice(&data_region);
        out_bytes.extend_from_slice(&appended_blobs);

        let rem = out_bytes.len() as u64 % FORGE_PADDING;
        if rem != 0 {
            out_bytes.resize(out_bytes.len() + (FORGE_PADDING - rem) as usize, 0);
        }

        if let Some(parent) = out.parent() {
            if !parent.as_os_str().is_empty() {
                std::fs::create_dir_all(parent).map_err(|source| Error::Io {
                    path: parent.to_path_buf(),
                    source,
                })?;
            }
        }
        std::fs::write(out, &out_bytes).map_err(|source| Error::Io {
            path: out.to_path_buf(),
            source,
        })?;

        Ok(WriteReport {
            out: out.to_path_buf(),
            bytes: out_bytes.len() as u64,
            source_bytes,
            entries: self.entries.len(),
            replaced: self.replacements.len(),
            first_blob,
            in_place,
            appended,
            appended_bytes: appended_blobs.len() as u64,
            strategy,
            padded: out_bytes.len() as u64 % FORGE_PADDING == 0,
        })
    }

    /// Where this entry's 20-byte index record and 192-byte info record live in the table region.
    fn record_locations(&self, entry: &EntryRecord) -> Result<(u64, u64)> {
        for fs in &self.sets {
            let lo = fs.first_index as i64;
            let hi = lo + fs.n_entries as i64;
            if entry.global_index >= lo && entry.global_index < hi {
                let slot = (entry.global_index - lo) as u64;
                return Ok((
                    fs.index_table_offset + slot * 20,
                    fs.info_table_offset + slot * 192,
                ));
            }
        }
        Err(Error::Layout {
            what: "record_locations",
            offset: 0,
            detail: format!(
                "entry 0x{:016X} (index {}) is not covered by any FileSet",
                entry.file_id, entry.global_index
            ),
        })
    }
}

/// Read the prefetch block that precedes a datafile's containers.
fn read_prefetch(reader: &mut FileReader, entry_offset: u64) -> Result<Vec<u8>> {
    let len = reader.u32_at(entry_offset)? as usize;
    if len == 0 {
        return Ok(Vec::new());
    }
    let mut buf = vec![0u8; len];
    reader.read_exact_at(entry_offset + 4, &mut buf)?;
    Ok(buf)
}

fn write_u32_at(buf: &mut [u8], at: usize, v: u32) -> Result<()> {
    let slot = buf.get_mut(at..at + 4).ok_or(Error::Layout {
        what: "patch u32",
        offset: at as u64,
        detail: "out of range".into(),
    })?;
    slot.copy_from_slice(&v.to_le_bytes());
    Ok(())
}

fn write_u64_at(buf: &mut [u8], at: usize, v: u64) -> Result<()> {
    let slot = buf.get_mut(at..at + 8).ok_or(Error::Layout {
        what: "patch u64",
        offset: at as u64,
        detail: "out of range".into(),
    })?;
    slot.copy_from_slice(&v.to_le_bytes());
    Ok(())
}

/// Compare two forges entry-by-entry: same ids, names, class hashes and stored bytes, at the recorded
/// offsets. This is D-010's oracle — a repack must reproduce the source's content exactly.
#[derive(Debug, Clone, Default)]
pub struct RepackComparison {
    /// Entries in each.
    pub a_entries: usize,
    /// Entries in each.
    pub b_entries: usize,
    /// Entries whose identity matched.
    pub matched: usize,
    /// Entries whose stored bytes differed.
    pub bytes_differ: usize,
    /// Entries whose recorded offset differed.
    pub offset_differ: usize,
    /// Entries whose size differed.
    pub size_differ: usize,
    /// Identity mismatches (id/class/name), with an example.
    pub identity_problems: Vec<String>,
    /// Byte-difference examples.
    pub byte_examples: Vec<String>,
}

impl RepackComparison {
    /// True when the two forges carry identical content for every entry.
    pub fn equivalent(&self) -> bool {
        self.a_entries == self.b_entries
            && self.matched == self.a_entries
            && self.bytes_differ == 0
            && self.identity_problems.is_empty()
    }

    /// One-line verdict.
    pub fn verdict(&self) -> String {
        format!(
            "{}/{} entries matched; {} byte diffs, {} size diffs, {} offset diffs, \
             {} identity problems",
            self.matched,
            self.a_entries,
            self.bytes_differ,
            self.size_differ,
            self.offset_differ,
            self.identity_problems.len()
        )
    }
}

/// Compare two forges by content, ignoring blob order.
pub fn compare_forges(a: &Path, b: &Path) -> Result<RepackComparison> {
    let mut ra = FileReader::open(a)?;
    let ha = layout::forge_header(&mut ra)?;
    let sa = layout::walk_filesets(&mut ra, &ha)?;
    let ea = layout::walk_entries(&mut ra, &sa, ha.version)?;

    let mut rb = FileReader::open(b)?;
    let hb = layout::forge_header(&mut rb)?;
    let sb = layout::walk_filesets(&mut rb, &hb)?;
    let eb = layout::walk_entries(&mut rb, &sb, hb.version)?;

    // Key by file_id + name, since global index order is preserved but we should not depend on it.
    let mut b_index: HashMap<(u64, String), &EntryRecord> = HashMap::new();
    for e in &eb {
        b_index.insert((e.file_id, e.info.name.clone()), e);
    }

    let mut cmp = RepackComparison {
        a_entries: ea.len(),
        b_entries: eb.len(),
        ..Default::default()
    };

    for x in &ea {
        let key = (x.file_id, x.info.name.clone());
        let Some(y) = b_index.get(&key) else {
            if cmp.identity_problems.len() < 8 {
                cmp.identity_problems.push(format!(
                    "entry 0x{:016X} {:?} present in A, missing in B",
                    x.file_id, x.info.name
                ));
            }
            continue;
        };

        if x.info.type_hash != y.info.type_hash {
            if cmp.identity_problems.len() < 8 {
                cmp.identity_problems.push(format!(
                    "entry 0x{:016X} {:?}: class 0x{:08X} vs 0x{:08X}",
                    x.file_id, x.info.name, x.info.type_hash, y.info.type_hash
                ));
            }
            continue;
        }

        cmp.matched += 1;

        if x.size_on_disk != y.size_on_disk {
            cmp.size_differ += 1;
        }
        if x.offset != y.offset {
            cmp.offset_differ += 1;
        }

        let n = x.size_on_disk.max(0) as usize;
        let mut bx = vec![0u8; n];
        let mut by = vec![0u8; n];
        ra.read_exact_at(x.offset, &mut bx)?;
        rb.read_exact_at(y.offset, &mut by)?;

        if bx != by {
            cmp.bytes_differ += 1;
            if cmp.byte_examples.len() < 8 {
                let first = bx.iter().zip(by.iter()).position(|(p, q)| p != q);
                cmp.byte_examples.push(format!(
                    "entry 0x{:016X} {:?}: first difference at {} (stored {} vs {} bytes)",
                    x.file_id,
                    x.info.name,
                    first.map(|o| o.to_string()).unwrap_or_else(|| "n/a".into()),
                    x.size_on_disk,
                    y.size_on_disk
                ));
            }
        }
    }

    Ok(cmp)
}

/// CRC-32 of a class name, re-exported here so callers do not need `layout`.
pub fn hash_of_class(name: &str) -> u32 {
    class_hash(name)
}

/// The version this writer emits.
pub const EMITTED_VERSION: u32 = FORGE_VERSION;

#[cfg(test)]
mod tests {
    use super::*;

    /// An empty container is legal and must round-trip through our own reader.
    #[test]
    fn empty_container_is_well_formed() {
        let c = container(&[]);
        assert_eq!(c.len(), 17 + 0 + 0);
        let magic = u64::from_le_bytes(c[0..8].try_into().unwrap());
        assert_eq!(magic, CONTAINER_MAGIC);
        assert_eq!(u16::from_le_bytes([c[15], c[16]]), 0, "block count");
    }

    /// Every block must carry a valid Adler-32 over its stored bytes.
    #[test]
    fn container_blocks_carry_valid_checksums() {
        let data: Vec<u8> = (0..(MAX_BLOCK * 2 + 123)).map(|i| (i % 251) as u8).collect();
        let c = container(&data);

        let block_count = u16::from_le_bytes([c[15], c[16]]) as usize;
        assert_eq!(block_count, 3, "expected three blocks");

        let mut pos = 17 + block_count * 4;
        let mut total = 0usize;
        for i in 0..block_count {
            let t = 17 + i * 4;
            let uncompressed = u16::from_le_bytes([c[t], c[t + 1]]);
            let compressed = u16::from_le_bytes([c[t + 2], c[t + 3]]);
            assert_eq!(uncompressed, compressed, "blocks must be stored raw");

            let stored = u32::from_le_bytes(c[pos..pos + 4].try_into().unwrap());
            pos += 4;
            let block = &c[pos..pos + compressed as usize];
            pos += compressed as usize;

            assert_eq!(adler32(block), stored, "block {i} checksum");
            total += block.len();
        }

        assert_eq!(total, data.len());
        assert_eq!(pos, c.len(), "container must end exactly where the blocks do");
    }

    /// Replacing a resource's data must keep the id/class prologue in step.
    #[test]
    fn resource_with_data_preserves_identity() {
        let original = bf_assets::container::Resource {
            id: 0xDEAD_BEEF,
            class: 0x0984_415E,
            name: "Thing".into(),
            body: vec![1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        };
        let r = resource_with_data(&original, &[9, 9, 9]);
        assert_eq!(r.id, original.id);
        assert_eq!(r.class, original.class);
        assert_eq!(r.name, original.name);
        assert_eq!(r.data(), &[9, 9, 9]);
        assert_eq!(r.body[0], 1, "prologue marker");
    }
}
