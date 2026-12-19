//! Entry queries: listing a forge's entries, and intersecting `file_id` sets across forges.
//!
//! This exists to answer a specific open question with real data rather than with the prior art's
//! *assumption*: `AC4-FORGE.md` says the patch forge "override[s] the same `file_id`s at load time
//! (**UNVERIFIED load order**)" and that lookup should go "**patch forge first, assumed**". If the
//! patch forge's `file_id`s actually collide with a base forge's, that is evidence for a
//! `file_id`-keyed override layer (`CLAIMS.md` C41, `DECISIONS.md` D-012). If they do not collide,
//! the patch forge is simply additional content and the assumption is wrong.

use std::collections::HashMap;
use std::path::Path;

use crate::error::{Error, Result};
use crate::layout::{self, EntryRecord, FileReader, ForgeHeader};

/// A forge's header plus every entry, without reading any resource data.
#[derive(Debug, Clone)]
pub struct ForgeEntries {
    /// The parsed header.
    pub header: ForgeHeader,
    /// Every entry across the `FileSet` chain.
    pub entries: Vec<EntryRecord>,
}

impl ForgeEntries {
    /// Distinct `file_id`s in this forge.
    pub fn distinct_ids(&self) -> usize {
        self.entries
            .iter()
            .map(|e| e.file_id)
            .collect::<std::collections::HashSet<_>>()
            .len()
    }

    /// Entries whose name contains `needle` (case-insensitive), up to `limit`.
    pub fn grep(&self, needle: &str, limit: usize) -> Vec<&EntryRecord> {
        let needle = needle.to_ascii_lowercase();
        self.entries
            .iter()
            .filter(|e| e.info.name.to_ascii_lowercase().contains(&needle))
            .take(limit)
            .collect()
    }
}

/// Load a forge's tables only — no datafile is read, so this is fast even on 12k entries.
pub fn load_entries(path: &Path) -> Result<ForgeEntries> {
    let mut reader = FileReader::open(path)?;
    let header = layout::forge_header(&mut reader)?;
    let sets = layout::walk_filesets(&mut reader, &header)?;
    let entries = layout::walk_entries(&mut reader, &sets, header.version)?;
    Ok(ForgeEntries { header, entries })
}

/// One `file_id` present in both forges.
#[derive(Debug, Clone)]
pub struct SharedId {
    /// The shared `file_id`.
    pub file_id: u64,
    /// The name in forge A.
    pub a_name: String,
    /// The name in forge B.
    pub b_name: String,
    /// Root class hash in forge A.
    pub a_type: u32,
    /// Root class hash in forge B.
    pub b_type: u32,
    /// Stored size in forge A.
    pub a_size: i32,
    /// Stored size in forge B.
    pub b_size: i32,
}

impl SharedId {
    /// Same class in both — the shape a true override would take.
    pub fn same_type(&self) -> bool {
        self.a_type == self.b_type
    }

    /// The two forges carry different bytes for the same id. This is the evidence that the
    /// duplication is a *replacement* and not an accidental repeat: if the second copy were
    /// identical, there would be no reason to ship it.
    pub fn sizes_differ(&self) -> bool {
        self.a_size != self.b_size
    }
}

/// The relationship between two forges' `file_id` sets.
#[derive(Debug, Clone)]
pub struct Overlap {
    /// Names for reporting.
    pub a_label: String,
    /// Names for reporting.
    pub b_label: String,
    /// Entry counts.
    pub a_entries: usize,
    /// Entry counts.
    pub b_entries: usize,
    /// Distinct ids in A.
    pub a_ids: usize,
    /// Distinct ids in B.
    pub b_ids: usize,
    /// How many ids appear in both.
    pub shared: usize,
    /// How many shared ids have the *same* root class hash (override-shaped).
    pub shared_same_type: usize,
    /// How many shared ids have different root class hashes (shadow-shaped, suspicious).
    pub shared_diff_type: usize,
    /// How many shared ids carry different stored sizes — i.e. the duplication is a replacement.
    pub shared_size_differs: usize,
    /// Whether the universal `GlobalMetaFile` (file_id 16) was seen in both. Every forge has it, so
    /// it is excluded from the collision count and reported separately — counting it would make
    /// unrelated forges look like they collided.
    pub global_meta_file_in_both: bool,
    /// Up to a bounded number of examples.
    pub examples: Vec<SharedId>,
}

impl Overlap {
    /// Is there any evidence at all of a `file_id`-keyed relationship?
    ///
    /// `GlobalMetaFile` does not count: it is file_id 16 in *every* forge.
    pub fn has_collisions(&self) -> bool {
        self.shared > 0
    }

    /// One-line verdict, deliberately cautious.
    pub fn verdict(&self) -> String {
        if self.shared == 0 {
            format!(
                "NO COLLISION — {} distinct ids vs {} distinct ids, 0 shared \
                 (GlobalMetaFile in both: {}). Additional content, not an override.",
                self.a_ids, self.b_ids, self.global_meta_file_in_both
            )
        } else {
            format!(
                "{} shared ids, {} same class, {} different class, {} with different stored size \
                 — the shape of a file_id-keyed override",
                self.shared,
                self.shared_same_type,
                self.shared_diff_type,
                self.shared_size_differs
            )
        }
    }
}

/// Compare two loaded forges by `file_id`.
pub fn overlap(a_label: &str, a: &ForgeEntries, b_label: &str, b: &ForgeEntries, max_examples: usize) -> Overlap {
    let mut b_by_id: HashMap<u64, &EntryRecord> = HashMap::with_capacity(b.entries.len());
    for e in &b.entries {
        if e.is_placeholder() {
            continue;
        }
        b_by_id.entry(e.file_id).or_insert(e);
    }

    let a_ids: std::collections::HashSet<u64> = a
        .entries
        .iter()
        .filter(|e| !e.is_placeholder())
        .map(|e| e.file_id)
        .collect();
    let b_ids: std::collections::HashSet<u64> = b
        .entries
        .iter()
        .filter(|e| !e.is_placeholder())
        .map(|e| e.file_id)
        .collect();

    let mut shared = 0usize;
    let mut same_type = 0usize;
    let mut diff_type = 0usize;
    let mut size_differs = 0usize;
    let mut examples = Vec::new();
    let mut seen: std::collections::HashSet<u64> = std::collections::HashSet::new();
    let mut global_meta_in_both = false;

    for e in &a.entries {
        if e.is_placeholder() {
            continue;
        }
        // Count each shared id once, even if A lists it more than once.
        if !seen.insert(e.file_id) {
            continue;
        }
        let Some(other) = b_by_id.get(&e.file_id) else {
            continue;
        };

        // file_id 16 is GlobalMetaFile in every forge; it is a format constant, not a collision.
        if e.file_id == crate::layout::GLOBAL_META_FILE_ID {
            global_meta_in_both = true;
            continue;
        }

        shared += 1;
        if e.info.type_hash == other.info.type_hash {
            same_type += 1;
        } else {
            diff_type += 1;
        }
        if e.size_on_disk != other.size_on_disk {
            size_differs += 1;
        }
        if examples.len() < max_examples {
            examples.push(SharedId {
                file_id: e.file_id,
                a_name: e.info.name.clone(),
                b_name: other.info.name.clone(),
                a_type: e.info.type_hash,
                b_type: other.info.type_hash,
                a_size: e.size_on_disk,
                b_size: other.size_on_disk,
            });
        }
    }

    Overlap {
        a_label: a_label.to_string(),
        b_label: b_label.to_string(),
        a_entries: a.entries.len(),
        b_entries: b.entries.len(),
        a_ids: a_ids.len(),
        b_ids: b_ids.len(),
        shared,
        shared_same_type: same_type,
        shared_diff_type: diff_type,
        shared_size_differs: size_differs,
        global_meta_file_in_both: global_meta_in_both,
        examples,
    }
}

/// Read one entry's raw stored bytes (prefetch + both containers), exactly as on disk.
pub fn read_entry_bytes(path: &Path, offset: u64, size: u32) -> Result<Vec<u8>> {
    let mut reader = FileReader::open(path)?;
    let mut buf = vec![0u8; size as usize];
    reader.read_exact_at(offset, &mut buf)?;
    Ok(buf)
}

/// Decode one entry's resources.
///
/// Deliberately decodes bytes **we** read, rather than calling `bf_assets::Forge::read` — that
/// method consults the `BF_MODS` overlay first and can return *patched* bytes (`CLAIMS.md` C53).
/// Reading the stored bytes ourselves keeps the comparison honest.
pub fn read_entry_resources(path: &Path, e: &EntryRecord) -> Result<Vec<bf_assets::container::Resource>> {
    let raw = read_entry_bytes(path, e.offset, e.size_on_disk.max(0) as u32)?;
    if crate::v26::is_v26_datafile(&raw) {
        // Forge-v26 datafile (`FILEDATA` header, 9-byte body headers, 32-bit ids); normalised to
        // v27-style Resources so the entity/transform consumers below work unchanged.
        return crate::v26::read_datafile_v26(&raw).map_err(|detail| Error::Layout {
            what: "v26 datafile",
            offset: e.offset,
            detail,
        });
    }
    bf_assets::container::read_datafile(&raw).map_err(|detail| Error::Layout {
        what: "datafile",
        offset: e.offset,
        detail,
    })
}

/// How two copies of the same resource relate.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ResourceDelta {
    /// Same serialized fields, byte for byte.
    Identical,
    /// Same serialized length, different bytes.
    ContentDiffers,
    /// Different serialized length.
    LengthDiffers,
}

/// One resource compared across two forges.
#[derive(Debug, Clone)]
pub struct ResourceDiff {
    /// Resource id.
    pub id: u64,
    /// Class hash.
    pub class: u32,
    /// Name.
    pub name: String,
    /// How the two copies relate.
    pub delta: ResourceDelta,
    /// `data()` length in A.
    pub a_len: usize,
    /// `data()` length in B.
    pub b_len: usize,
    /// First differing offset within `data()`, if any.
    pub first_diff: Option<usize>,
}

/// The comparison of one datafile as stored in two forges.
#[derive(Debug, Clone, Default)]
pub struct DatafileDiff {
    /// Resources in A.
    pub a_resources: usize,
    /// Resources in B.
    pub b_resources: usize,
    /// Resources present in both by id.
    pub matched: usize,
    /// Matched and byte-identical.
    pub identical: usize,
    /// Matched with equal length but different bytes.
    pub content_differs: usize,
    /// Matched with different length.
    pub length_differs: usize,
    /// Present in A only.
    pub only_in_a: usize,
    /// Present in B only.
    pub only_in_b: usize,
    /// Details for the resources that are not identical.
    pub examples: Vec<ResourceDiff>,
}

impl DatafileDiff {
    /// Are the two copies the *same* entry — same resources, same dependencies, same bytes?
    ///
    /// Deliberately strict: a missing or extra embedded resource counts as a difference, not as
    /// sameness. The first version of this only compared matched resources, which reported the
    /// candle case — 1 resource in one forge against 11 in the other — as "same content". A checker
    /// that lenient would have understated every later number.
    pub fn identical_content(&self) -> bool {
        self.matched > 0
            && self.content_differs == 0
            && self.length_differs == 0
            && self.only_in_a == 0
            && self.only_in_b == 0
    }

    /// A one-line verdict, counting structural differences as differences.
    pub fn verdict(&self) -> String {
        if self.identical_content() {
            format!(
                "IDENTICAL — {} resources matched, all byte-identical, no extras",
                self.matched
            )
        } else {
            format!(
                "DIFFERENT — {} matched ({} identical, {} same-length-different-bytes, \
                 {} different-length), {} only in A, {} only in B",
                self.matched,
                self.identical,
                self.content_differs,
                self.length_differs,
                self.only_in_a,
                self.only_in_b
            )
        }
    }
}

/// Compare the same `file_id` as stored in two different forges.
pub fn diff_datafiles(
    a_path: &Path,
    a: &EntryRecord,
    b_path: &Path,
    b: &EntryRecord,
    max_examples: usize,
) -> Result<DatafileDiff> {
    use std::collections::HashMap;

    let a_res = read_entry_resources(a_path, a)?;
    let b_res = read_entry_resources(b_path, b)?;

    let mut b_by_id: HashMap<u64, &bf_assets::container::Resource> = HashMap::new();
    for r in &b_res {
        b_by_id.entry(r.id).or_insert(r);
    }

    let mut out = DatafileDiff {
        a_resources: a_res.len(),
        b_resources: b_res.len(),
        ..Default::default()
    };

    // Which ids exist in A, so we can compute only-in-B at the end.
    let a_ids: std::collections::HashSet<u64> = a_res.iter().map(|r| r.id).collect();

    for ra in &a_res {
        let Some(rb) = b_by_id.get(&ra.id) else {
            out.only_in_a += 1;
            continue;
        };

        out.matched += 1;
        let (da, db) = (ra.data(), rb.data());

        let delta = if da == db {
            out.identical += 1;
            ResourceDelta::Identical
        } else if da.len() == db.len() {
            out.content_differs += 1;
            ResourceDelta::ContentDiffers
        } else {
            out.length_differs += 1;
            ResourceDelta::LengthDiffers
        };

        if delta != ResourceDelta::Identical && out.examples.len() < max_examples {
            let first_diff = da
                .iter()
                .zip(db.iter())
                .position(|(x, y)| x != y)
                .or(if da.len() == db.len() { None } else { Some(da.len().min(db.len())) });
            out.examples.push(ResourceDiff {
                id: ra.id,
                class: ra.class,
                name: ra.name.clone(),
                delta,
                a_len: da.len(),
                b_len: db.len(),
                first_diff,
            });
        }
    }

    for rb in &b_res {
        if !a_ids.contains(&rb.id) {
            out.only_in_b += 1;
        }
    }

    Ok(out)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::paths;

    /// The question this module exists for. Ignored by default: it reads the retail install.
    #[test]
    #[ignore = "reads the retail install"]
    fn patch_forge_id_relationship() {
        let dir = paths::game_dir();
        let patch = load_entries(&dir.join("DataPC_patch.forge")).expect("patch forge loads");

        println!(
            "DataPC_patch.forge: {} entries, {} distinct ids",
            patch.entries.len(),
            patch.distinct_ids()
        );
        for e in &patch.entries {
            println!(
                "  idx={:<5} file_id=0x{:016X} type=0x{:08X} size={:<8} {:?}",
                e.global_index, e.file_id, e.info.type_hash, e.size_on_disk, e.info.name
            );
        }

        for base in ["DataPC.forge", "DataPC_CaribbeanSea.forge", "DataPC_extra.forge"] {
            let b = load_entries(&dir.join(base)).expect("base forge loads");
            let o = overlap("patch", &patch, base, &b, 10);
            println!("\npatch vs {base}: {}", o.verdict());
            for x in &o.examples {
                println!(
                    "  0x{:016X} patch={:?}/0x{:08X} {base}={:?}/0x{:08X} same_class={}",
                    x.file_id,
                    x.a_name,
                    x.a_type,
                    x.b_name,
                    x.b_type,
                    x.same_type()
                );
            }
        }
    }
}
