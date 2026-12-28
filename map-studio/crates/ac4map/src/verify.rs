//! Phase-0 container oracles, run against real retail bytes.
//!
//! The oracles are defined in `docs/ROADMAP.md` and encoded in [`crate::oracle`]; this module
//! implements them. The prior art reports these as already passing (`CLAIMS.md` C40), so this is an
//! **independent re-run** — which is exactly the check the project rules require on someone else's
//! claim about our target bytes.
//!
//! Read-only throughout. Nothing here opens a file for writing.

use std::path::{Path, PathBuf};

use crate::error::{Error, Result};
use crate::hashes::Dictionary;
use crate::layout::{self, class_hash, EntryRecord, FileReader, ForgeHeader, FORGE_PADDING};

/// How many failure examples to keep per forge, so a systemic problem does not consume all memory.
const MAX_EXAMPLES: usize = 8;

/// One entry that failed a structural check.
#[derive(Debug, Clone)]
pub struct EntryFailure {
    /// The entry's `file_id`.
    pub file_id: u64,
    /// The entry's name.
    pub name: String,
    /// Where its datafile starts.
    pub offset: u64,
    /// Why it failed.
    pub reason: String,
}

/// One block whose checksum disagreed.
#[derive(Debug, Clone)]
pub struct ChecksumFailure {
    /// The entry's `file_id`.
    pub file_id: u64,
    /// Which container: `header_table` or `data_stream`.
    pub container: &'static str,
    /// Block index.
    pub block: u16,
    /// What was stored.
    pub stored: u32,
    /// What we computed.
    pub computed: u32,
}

/// The result of running the phase-0 oracles against one forge.
#[derive(Debug, Clone)]
pub struct ForgeReport {
    /// The file checked.
    pub path: PathBuf,
    /// Its size in bytes.
    pub file_len: u64,
    /// Parsed header, if the header parsed at all.
    pub header: Option<ForgeHeader>,
    /// `FileSet`s walked.
    pub filesets: usize,
    /// Entries read from the index/info tables.
    pub entries_read: usize,
    /// Entries whose datafile was walked.
    pub entries_walked: usize,
    /// Entries exempt from the walk because the spec marks them special: slot 0, `GlobalMetaFile`
    /// (`file_id` 16, 280 B, type 0, not a prefetch+containers datafile — `AC4-FORGE.md`).
    /// Counted and reported, never silently skipped.
    pub entries_exempt: usize,
    /// Entries whose walk ended exactly at `offset + size_on_disk` (P0.1).
    pub entries_exact: usize,
    /// Per-entry structural failures (P0.1).
    pub entry_failures: Vec<EntryFailure>,
    /// Total blocks checksummed (P0.2).
    pub blocks_checked: u64,
    /// Blocks whose Adler-32 disagreed (P0.2).
    pub checksum_mismatches: u64,
    /// Examples of those mismatches.
    pub checksum_examples: Vec<ChecksumFailure>,
    /// True if the file size is a 32 KiB multiple (P0.3).
    pub padding_ok: bool,
    /// Type hashes that resolved to a name (P0.5).
    pub type_hashes_resolved: usize,
    /// Distinct type hashes seen.
    pub type_hashes_seen: usize,
    /// A sample of unresolved type hashes with the entry they came from.
    pub unresolved_examples: Vec<(u32, String)>,
    /// Blocks stored rather than compressed, across the whole forge.
    pub raw_blocks: u64,
    /// Total bytes after decompression, across the whole forge.
    pub uncompressed_bytes: u64,
    /// The special slot-0 entry, if present.
    pub global_meta_file: Option<(u64, String, i32)>,
    /// Whether name resolution (P0.5) actually ran. False when no dictionary was supplied, in which
    /// case P0.5 reports `SKIP` rather than a pass or a failure.
    pub names_evaluated: bool,
    /// A fatal error that stopped the walk.
    pub fatal: Option<String>,
}

/// One oracle's outcome.
#[derive(Debug, Clone)]
pub struct OracleResult {
    /// Oracle id, matching [`crate::oracle`].
    pub id: &'static str,
    /// Whether it passed. Meaningless when `evaluated` is false.
    pub passed: bool,
    /// False when the check could not run — e.g. name resolution with no dictionary supplied.
    /// Reported as `SKIP`, never folded into a pass or a failure.
    pub evaluated: bool,
    /// Numbers behind the verdict.
    pub detail: String,
}

impl ForgeReport {
    /// Did every *evaluated* oracle pass?
    ///
    /// An oracle that could not run (see `OracleResult::evaluated`) is not counted as a pass.
    pub fn passed(&self) -> bool {
        self.fatal.is_none() && self.oracles().iter().all(|o| !o.evaluated || o.passed)
    }

    /// The five phase-0 oracles, with the numbers behind each verdict.
    pub fn oracles(&self) -> Vec<OracleResult> {
        if let Some(f) = &self.fatal {
            return vec![OracleResult {
                id: "P0.x",
                passed: false,
                evaluated: true,
                detail: format!("fatal: {f}"),
            }];
        }

        let p01 = self.entries_walked > 0 && self.entries_exact == self.entries_walked;
        let p02 = self.blocks_checked > 0 && self.checksum_mismatches == 0;
        let p03 = self.padding_ok;
        let p04 = self
            .header
            .as_ref()
            .map(|h| h.entry_count as usize == self.entries_read)
            .unwrap_or(false);
        let p05 = self.type_hashes_seen > 0 && self.unresolved_examples.is_empty();
        let exempt_label = if self.header.as_ref().is_some_and(|h| h.is_v26()) {
            "GlobalMetaFile/placeholder"
        } else {
            "GlobalMetaFile"
        };

        vec![
            OracleResult {
                id: "P0.1",
                passed: p01,
                evaluated: true,
                detail: format!(
                    "{}/{} datafiles end exactly at offset+size_on_disk, {} failed, {} exempt ({exempt_label})",
                    self.entries_exact,
                    self.entries_walked,
                    self.entries_walked - self.entries_exact,
                    self.entries_exempt
                ),
            },
            OracleResult {
                id: "P0.2",
                passed: p02,
                evaluated: true,
                detail: format!(
                    "{} blocks checksummed, {} mismatches",
                    self.blocks_checked, self.checksum_mismatches
                ),
            },
            OracleResult {
                id: "P0.3",
                passed: p03,
                evaluated: true,
                detail: format!(
                    "size {} mod 32768 = {}",
                    self.file_len,
                    self.file_len % FORGE_PADDING
                ),
            },
            OracleResult {
                id: "P0.4",
                passed: p04,
                evaluated: true,
                detail: format!(
                    "DataHeader1 says {} entries, the FileSet chain yielded {}",
                    self.header.as_ref().map(|h| h.entry_count).unwrap_or(0),
                    self.entries_read
                ),
            },
            OracleResult {
                id: "P0.5",
                passed: p05,
                evaluated: self.names_evaluated,
                detail: if self.names_evaluated {
                    format!(
                        "{} of {} distinct type hashes resolved to a name (type 0 excluded: GlobalMetaFile)",
                        self.type_hashes_resolved, self.type_hashes_seen
                    )
                } else {
                    "not evaluated — no dictionary supplied".to_string()
                },
            },
        ]
    }
}

/// Run the phase-0 oracles against one forge.
///
/// `dict` supplies name resolution for P0.5; pass `None` to skip it (the others still run).
/// `limit_entries` stops the per-entry walk early — useful for a fast smoke test.
pub fn verify_forge(
    path: &Path,
    dict: Option<&Dictionary>,
    limit_entries: Option<usize>,
) -> Result<ForgeReport> {
    let mut reader = FileReader::open(path)?;

    let mut report = ForgeReport {
        path: path.to_path_buf(),
        file_len: reader.len(),
        header: None,
        filesets: 0,
        entries_read: 0,
        entries_walked: 0,
        entries_exempt: 0,
        entries_exact: 0,
        entry_failures: Vec::new(),
        blocks_checked: 0,
        checksum_mismatches: 0,
        checksum_examples: Vec::new(),
        padding_ok: reader.len() % FORGE_PADDING == 0,
        type_hashes_resolved: 0,
        type_hashes_seen: 0,
        unresolved_examples: Vec::new(),
        raw_blocks: 0,
        uncompressed_bytes: 0,
        global_meta_file: None,
        names_evaluated: false,
        fatal: None,
    };

    let header = match layout::forge_header(&mut reader) {
        Ok(h) => h,
        Err(e) => {
            report.fatal = Some(e.to_string());
            return Ok(report);
        }
    };
    let header_version = header.version;

    let sets = match layout::walk_filesets(&mut reader, &header) {
        Ok(s) => s,
        Err(e) => {
            report.header = Some(header);
            report.fatal = Some(e.to_string());
            return Ok(report);
        }
    };

    let entries = match layout::walk_entries(&mut reader, &sets, header_version) {
        Ok(e) => e,
        Err(e) => {
            report.header = Some(header);
            report.filesets = sets.len();
            report.fatal = Some(e.to_string());
            return Ok(report);
        }
    };

    report.filesets = sets.len();
    report.entries_read = entries.len();
    report.header = Some(header);

    // Name resolution is per *distinct* type hash, so count distinct rather than per entry.
    let mut seen_hashes: std::collections::HashMap<u32, String> = std::collections::HashMap::new();
    for entry in &entries {
        record_entry_identity(&mut report, entry);
        seen_hashes
            .entry(entry.info.type_hash)
            .or_insert_with(|| entry.info.name.clone());
    }

    if let Some(d) = dict {
        report.names_evaluated = true;
        for (hash, sample_name) in &seen_hashes {
            // Type hash 0 is the GlobalMetaFile slot; it has no class name by design.
            if *hash == 0 {
                continue;
            }
            if d.lookup(*hash).is_some() {
                report.type_hashes_resolved += 1;
            } else if report.unresolved_examples.len() < MAX_EXAMPLES {
                report.unresolved_examples.push((*hash, sample_name.clone()));
            }
        }
        report.type_hashes_seen = seen_hashes.keys().filter(|h| **h != 0).count();
    }

    let walk_count = limit_entries.unwrap_or(entries.len());
    for entry in entries.iter().take(walk_count) {
        walk_one(&mut reader, entry, &mut report, header_version);
    }

    Ok(report)
}

/// Record the slot-0 special entry.
fn record_entry_identity(report: &mut ForgeReport, entry: &EntryRecord) {
    if entry.is_global_meta_file() && report.global_meta_file.is_none() {
        report.global_meta_file = Some((entry.file_id, entry.info.name.clone(), entry.size_on_disk));
    }
}

/// Walk one entry's datafile and fold the outcome into the report.
fn walk_one(reader: &mut FileReader, entry: &EntryRecord, report: &mut ForgeReport, version: u32) {
    // Slot 0 is special by spec: `file_id` 16 / `GlobalMetaFile`, 280 bytes, type hash 0, and *not*
    // a prefetch+containers datafile. Confirmed on retail bytes three ways — name "GlobalMetaFile",
    // `file_id` 16, `size_on_disk` 280, `type_hash` 0 — so exempt it EXPLICITLY. A silent skip would
    // be worse than a failure: it would hide a real regression behind a special case.
    //
    // Forge v26 also has zero-id/zero-size placeholder slots in some archives (file_id 0, size 0,
    // uninitialised info bytes; T-003/T-011); they carry no datafile, so they are exempt the same
    // explicit way (counted in `entries_exempt`, never walked and never silently dropped).
    let is_v26 = version == layout::FORGE_VERSION_V26;
    let is_placeholder = is_v26 && entry.is_placeholder();
    if entry.is_global_meta_file() || is_placeholder {
        report.entries_exempt += 1;
        return;
    }

    report.entries_walked += 1;

    match layout::walk_entry(reader, entry.offset, entry.size_on_disk, version) {
        Ok(w) => {
            if w.ends_exactly() {
                report.entries_exact += 1;
            } else if report.entry_failures.len() < MAX_EXAMPLES {
                report.entry_failures.push(EntryFailure {
                    file_id: entry.file_id,
                    name: entry.info.name.clone(),
                    offset: entry.offset,
                    reason: format!(
                        "walk ended at 0x{:X}, expected 0x{:X} (overrun {:+})",
                        w.end,
                        entry.offset as i64 + entry.size_on_disk as i64,
                        w.overrun()
                    ),
                });
            }

            for (label, container) in [
                ("header_table", &w.header_table),
                ("data_stream", &w.data_stream),
            ] {
                report.blocks_checked += container.blocks.len() as u64;
                report.raw_blocks += container.raw_blocks() as u64;
                report.uncompressed_bytes += container.uncompressed_bytes();

                for b in &container.blocks {
                    if !b.ok() {
                        report.checksum_mismatches += 1;
                        if report.checksum_examples.len() < MAX_EXAMPLES {
                            report.checksum_examples.push(ChecksumFailure {
                                file_id: entry.file_id,
                                container: label,
                                block: b.index,
                                stored: b.stored_checksum,
                                computed: b.computed_checksum,
                            });
                        }
                    }
                }
            }
        }
        Err(e) => {
            if report.entry_failures.len() < MAX_EXAMPLES {
                report.entry_failures.push(EntryFailure {
                    file_id: entry.file_id,
                    name: entry.info.name.clone(),
                    offset: entry.offset,
                    reason: e.to_string(),
                });
            }
        }
    }
}

/// Aggregate over many forges.
#[derive(Debug, Clone, Default)]
pub struct Summary {
    /// One report per forge.
    pub reports: Vec<ForgeReport>,
}

impl Summary {
    /// Run the oracles across every path given.
    pub fn run(paths: &[PathBuf], dict: Option<&Dictionary>, limit: Option<usize>) -> Result<Self> {
        let mut reports = Vec::with_capacity(paths.len());
        for p in paths {
            match verify_forge(p, dict, limit) {
                Ok(r) => reports.push(r),
                Err(e) => {
                    // A forge we cannot even open is still a result, not a reason to stop.
                    let mut r = blank_report(p);
                    r.fatal = Some(e.to_string());
                    reports.push(r);
                }
            }
        }
        Ok(Summary { reports })
    }

    /// Total checksum mismatches across every forge.
    pub fn total_mismatches(&self) -> u64 {
        self.reports.iter().map(|r| r.checksum_mismatches).sum()
    }

    /// Total blocks checksummed.
    pub fn total_blocks(&self) -> u64 {
        self.reports.iter().map(|r| r.blocks_checked).sum()
    }

    /// Entries walked.
    pub fn total_entries(&self) -> usize {
        self.reports.iter().map(|r| r.entries_walked).sum()
    }

    /// Forges where every oracle passed.
    pub fn passing(&self) -> usize {
        self.reports.iter().filter(|r| r.passed()).count()
    }

    /// A markdown table for `docs/evidence/`.
    pub fn to_markdown(&self) -> String {
        let mut s = String::new();

        s.push_str("| forge | size | entries | exact | blocks | mismatches | pad | count ok | names |\n");
        s.push_str("|---|---|---|---|---|---|---|---|---|\n");
        for r in &self.reports {
            let pad = if r.padding_ok { "ok" } else { "**FAIL**" };
            let count_ok = r
                .header
                .as_ref()
                .map(|h| h.entry_count as usize == r.entries_read)
                .unwrap_or(false);
            s.push_str(&format!(
                "| `{}` | {} | {} | {}/{} | {} | {} | {} | {} | {}/{} |\n",
                r.path
                    .file_name()
                    .map(|n| n.to_string_lossy().into_owned())
                    .unwrap_or_default(),
                r.file_len,
                r.entries_read,
                r.entries_exact,
                r.entries_walked,
                r.blocks_checked,
                r.checksum_mismatches,
                pad,
                if count_ok { "ok" } else { "**FAIL**" },
                r.type_hashes_resolved,
                r.type_hashes_seen,
            ));
        }

        s.push_str(&format!(
            "\nTotals: {} forges, {} passing; {} entries walked; {} blocks checksummed; \
             {} mismatches; {} raw blocks.\n",
            self.reports.len(),
            self.passing(),
            self.total_entries(),
            self.total_blocks(),
            self.total_mismatches(),
            self.reports.iter().map(|r| r.raw_blocks).sum::<u64>(),
        ));

        s
    }
}

fn blank_report(path: &Path) -> ForgeReport {
    ForgeReport {
        path: path.to_path_buf(),
        file_len: 0,
        header: None,
        filesets: 0,
        entries_read: 0,
        entries_walked: 0,
        entries_exempt: 0,
        entries_exact: 0,
        entry_failures: Vec::new(),
        blocks_checked: 0,
        checksum_mismatches: 0,
        checksum_examples: Vec::new(),
        padding_ok: false,
        type_hashes_resolved: 0,
        type_hashes_seen: 0,
        unresolved_examples: Vec::new(),
        raw_blocks: 0,
        uncompressed_bytes: 0,
        global_meta_file: None,
        names_evaluated: false,
        fatal: None,
    }
}

/// Every `*.forge` in a directory, sorted by name. Includes non-retail strays, because a file that
/// fails the padding check is a finding, not something to silently skip.
pub fn forges_in(dir: &Path) -> Result<Vec<PathBuf>> {
    let mut out = Vec::new();
    let rd = std::fs::read_dir(dir).map_err(|source| Error::Io {
        path: dir.to_path_buf(),
        source,
    })?;
    for e in rd.flatten() {
        let p = e.path();
        if p.is_file()
            && p.extension()
                .map(|x| x.eq_ignore_ascii_case("forge"))
                .unwrap_or(false)
        {
            out.push(p);
        }
    }
    out.sort();
    Ok(out)
}

/// A convenience used in tests and reports: the CRC-32 of a class name.
pub fn hash_of(name: &str) -> u32 {
    class_hash(name)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::paths;

    /// The decisive smoke test: `DataPC_CaribbeanSea.forge` is the open world (71k entities,
    /// `CLAIMS.md` C43), so if the model is wrong it will show here first.
    ///
    /// Ignored by default because it reads a 1.7 GB file; run with
    /// `cargo test -p ac4map -- --ignored --nocapture`.
    #[test]
    #[ignore = "reads ~1.7 GB from the retail install"]
    fn caribbean_sea_passes_the_container_oracles() {
        let path = paths::game_dir().join("DataPC_CaribbeanSea.forge");
        let dict = Dictionary::load(&paths::hashes_hl()).ok();

        let report = verify_forge(&path, dict.as_ref(), None).expect("walk must not error");
        for o in report.oracles() {
            println!("{} {} {}", o.id, if o.passed { "PASS" } else { "FAIL" }, o.detail);
        }
        assert!(report.fatal.is_none(), "fatal: {:?}", report.fatal);
        assert_eq!(
            report.entries_exact, report.entries_walked,
            "P0.1: {} datafiles did not end exactly; first failures: {:?}",
            report.entries_walked - report.entries_exact,
            report.entry_failures
        );
        assert_eq!(
            report.checksum_mismatches, 0,
            "P0.2: {} block checksums mismatched; examples: {:?}",
            report.checksum_mismatches, report.checksum_examples
        );
        assert!(report.padding_ok, "P0.3: file size is not a 32 KiB multiple");
    }
}
