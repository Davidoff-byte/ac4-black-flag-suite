//! The name dictionary: `Hashes.hl`.
//!
//! **It is neither compressed nor LZMA** — `docs/FORMATS.md` §1.9, `CLAIMS.md` C5′. An earlier
//! version of our own documentation claimed a fast-lzma2 frame with 276,086 names; that was wrong,
//! and the correct layout is an uncompressed record list:
//!
//! ```text
//! u32 count                                   (0x000C8345 = 820,037)
//! repeat count times:
//!     u32 crc32        the hash, stored inline — nothing needs hashing at read time
//!     u16 len
//!     char name[len]   (no NUL)
//! ```
//!
//! Parsing must consume **exactly** the file length (22,947,626 bytes); that equality is the
//! self-check.
//!
//! # It is multi-game — do not over-trust it
//!
//! This dictionary contains names from other titles sharing the container (`RuneForge`,
//! `IRuneForgeItem`, `AAE_HephaistosForgeFullyUpgraded`, `SpaceWorldMultiForgeData`). **A hit here
//! is not evidence about AC4** (`CLAIMS.md` C5″). Use it to *name* hashes we already found in AC4
//! bytes; do not use it to argue a class exists in AC4.

use std::collections::HashMap;
use std::path::Path;

use crate::error::{Error, Result};

/// The count the documented layout implies, and the value this file actually holds.
pub const EXPECTED_COUNT: u32 = 820_037;

/// The file length the documented layout implies.
pub const EXPECTED_FILE_LEN: usize = 22_947_626;

/// CRC-32 → name, plus collision accounting.
#[derive(Debug, Default)]
pub struct Dictionary {
    by_hash: HashMap<u32, String>,
    /// Hashes that appeared more than once with *different* names. Expected to be small; recorded
    /// rather than hidden, because a collision silently resolves the wrong name.
    collisions: Vec<(u32, String, String)>,
}

/// The engine's class hash: plain CRC-32 of the class name.
pub fn crc32(name: &str) -> u32 {
    crc32_of(name.as_bytes())
}

pub fn crc32_of(bytes: &[u8]) -> u32 {
    !bytes.iter().copied().fold(!0u32, |c, b| (0..8).fold(c ^ b as u32, |c, _| (c >> 1) ^ (0xEDB8_8320 & (c & 1).wrapping_neg())))
}

#[test]
fn crc32_matches_known_classes() {
    assert_eq!(crc32("Entity"), 0x0984_415E);
    assert_eq!(crc32("BoundingVolume"), 0x4AEC_3476);
}

impl Dictionary {
    /// Load and parse `Hashes.hl`.
    pub fn load(path: &Path) -> Result<Self> {
        let bytes = std::fs::read(path).map_err(|source| Error::Io {
            path: path.to_path_buf(),
            source,
        })?;
        Self::from_bytes(&bytes)
    }

    /// Only the hashes, `u32` each: enough to tell whether a number is a known name.
    pub fn from_hashes(d: &[u8]) -> Self {
        Dictionary { by_hash: d.chunks_exact(4).map(|c| (u32::from_le_bytes(c.try_into().unwrap()), String::new())).collect(), collisions: Vec::new() }
    }

    /// Parse the uncompressed record list.
    pub fn from_bytes(d: &[u8]) -> Result<Self> {
        let count = read_u32(d, 0)?;

        let mut dict = Dictionary {
            by_hash: HashMap::with_capacity(count as usize),
            collisions: Vec::new(),
        };

        let mut off = 4usize;
        for i in 0..count {
            let crc = read_u32(d, off)?;
            let len = read_u16(d, off + 4)? as usize;
            let start = off + 6;
            let end = start
                .checked_add(len)
                .ok_or_else(|| Error::Dictionary {
                    detail: format!("record {i}: length {len} overflows the cursor"),
                })?;
            if end > d.len() {
                return Err(Error::Dictionary {
                    detail: format!(
                        "record {i} at 0x{off:X}: name of {len} bytes runs past the end \
                         ({end} > {})",
                        d.len()
                    ),
                });
            }

            let name = String::from_utf8_lossy(&d[start..end]).into_owned();
            match dict.by_hash.get(&crc) {
                Some(existing) if existing != &name => {
                    dict.collisions.push((crc, existing.clone(), name));
                }
                Some(_) => {}
                None => {
                    dict.by_hash.insert(crc, name);
                }
            }
            off = end;
        }

        // The self-check: the parse must land exactly on the end of the file. A mismatch means the
        // layout is wrong, and every name we looked up would be silently shifted.
        if off != d.len() {
            return Err(Error::Dictionary {
                detail: format!(
                    "parsed {count} records ending at {off}, but the file is {} bytes — \
                     {} bytes {}",
                    d.len(),
                    d.len().abs_diff(off),
                    if off < d.len() {
                        "unaccounted for at the end"
                    } else {
                        "over-consumed"
                    }
                ),
            });
        }

        Ok(dict)
    }

    /// Resolve a hash to a name.
    pub fn lookup(&self, hash: u32) -> Option<&str> {
        self.by_hash.get(&hash).map(String::as_str)
    }

    /// How many distinct hashes resolved.
    pub fn len(&self) -> usize {
        self.by_hash.len()
    }

    /// True if nothing resolved.
    pub fn is_empty(&self) -> bool {
        self.by_hash.is_empty()
    }

    /// Hashes that resolved to more than one distinct name.
    pub fn collisions(&self) -> &[(u32, String, String)] {
        &self.collisions
    }
}

fn read_u32(b: &[u8], at: usize) -> Result<u32> {
    b.get(at..at + 4)
        .map(|s| u32::from_le_bytes([s[0], s[1], s[2], s[3]]))
        .ok_or(Error::Dictionary {
            detail: format!("truncated reading u32 at {at}"),
        })
}

fn read_u16(b: &[u8], at: usize) -> Result<u16> {
    b.get(at..at + 2)
        .map(|s| u16::from_le_bytes([s[0], s[1]]))
        .ok_or(Error::Dictionary {
            detail: format!("truncated reading u16 at {at}"),
        })
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::paths;

    #[test]
    fn parses_the_real_dictionary_exactly() {
        let path = paths::hashes_hl();
        if !path.is_file() {
            eprintln!("skipping: {} not present", path.display());
            return;
        }
        let dict = Dictionary::load(&path).expect("Hashes.hl must parse");
        assert_eq!(
            dict.len() as u32,
            EXPECTED_COUNT,
            "record count should be {EXPECTED_COUNT}"
        );
        // The documented first and last records.
        assert_eq!(dict.lookup(206_135_560), Some("FB_Brain_M"));
        assert_eq!(dict.lookup(3_000_560_144), Some("ZSTART"));
    }

    /// Our own CRC-32 must agree with the dictionary's stored hashes — a cross-check that the
    /// hash is `zlib.crc32(name)` (`CLAIMS.md` C4, C30).
    #[test]
    fn stored_hashes_match_crc32_of_their_names() {
        let path = paths::hashes_hl();
        if !path.is_file() {
            eprintln!("skipping: {} not present", path.display());
            return;
        }
        let bytes = std::fs::read(&path).unwrap();
        let count = read_u32(&bytes, 0).unwrap();

        let mut checked = 0usize;
        let mut mismatches = 0usize;
        let mut off = 4usize;
        // Sample across the whole file rather than all 820k, to keep the test quick.
        let step = (count / 500).max(1);
        for i in 0..count {
            let crc = read_u32(&bytes, off).unwrap();
            let len = read_u16(&bytes, off + 4).unwrap() as usize;
            let start = off + 6;
            let name = String::from_utf8_lossy(&bytes[start..start + len]).into_owned();
            off = start + len;

            if i % step == 0 {
                checked += 1;
                if crate::layout::class_hash(&name) != crc {
                    mismatches += 1;
                }
            }
        }

        assert!(checked > 100, "expected a decent sample, got {checked}");
        assert_eq!(
            mismatches, 0,
            "{mismatches} of {checked} sampled records had crc32(name) != stored hash"
        );
    }
}
