//! Byte-level forge and container layout, parsed **independently** of `bf_assets`.
//!
//! Why a second parser: `bf_assets::container::decode_container` **skips the 4-byte Adler-32
//! without reading it** and exposes no block table, block sizes or container offsets
//! (`CLAIMS.md` C52). So the phase-0 container oracles — exact end offsets and per-block checksums —
//! check something the reader genuinely does not. That is what makes them an independent
//! verification instead of a re-run of the same arithmetic.
//!
//! Layout authority: `D:\AC4-RE\ac4tweaker\related\AC4-FORGE.md`, distilled into `docs/FORMATS.md` §1.
//!
//! Nothing here decompresses. Adler-32 is computed over the **stored** bytes, and the end offset is a
//! sum of block sizes, so the whole phase-0 check runs without an LZO codec.

use std::io::{Read, Seek, SeekFrom};
use std::path::{Path, PathBuf};

use crate::adler::adler32;
use crate::error::{Error, Result};

/// `scimitar\0`.
pub const FORGE_MAGIC: &[u8; 9] = b"scimitar\0";
/// The only forge version this project targets.
pub const FORGE_VERSION: u32 = 27;
/// `CompressedFileData` magic, read as a little-endian `u64`.
pub const CONTAINER_MAGIC: u64 = 0x1004_FA99_57FB_AA33;
/// Forge table space is always reserved in blocks of this many slots.
pub const MAX_ENTRIES_PER_SET: u32 = 5000;
/// Each forge is padded to a multiple of this.
pub const FORGE_PADDING: u64 = 32 * 1024;
/// The always-present special entry.
pub const GLOBAL_META_FILE_ID: u64 = 16;

/// CRC-32 (IEEE 802.3) of an ASCII name — the engine's class hash.
///
/// Polynomial `0xEDB88320` reflected, init and final-xor `0xFFFFFFFF`. This is `zlib.crc32(name)`
/// and AnvilToolkit's `CRC32.cs` (`CLAIMS.md` C4).
pub const fn class_hash(name: &str) -> u32 {
    let bytes = name.as_bytes();
    let mut crc: u32 = 0xFFFF_FFFF;
    let mut i = 0;
    while i < bytes.len() {
        crc ^= bytes[i] as u32;
        let mut bit = 0;
        while bit < 8 {
            crc = if crc & 1 != 0 {
                (crc >> 1) ^ 0xEDB8_8320
            } else {
                crc >> 1
            };
            bit += 1;
        }
        i += 1;
    }
    crc ^ 0xFFFF_FFFF
}

/// Random-access reader over one forge file. Keeps only one block in memory at a time, so a 1.7 GB
/// forge costs a 32 KiB buffer rather than 1.7 GB of RAM.
pub struct FileReader {
    file: std::fs::File,
    path: PathBuf,
    len: u64,
}

impl FileReader {
    /// Open read-only.
    pub fn open(path: &Path) -> Result<Self> {
        let file = std::fs::File::open(path).map_err(|source| Error::Io {
            path: path.to_path_buf(),
            source,
        })?;
        let len = file
            .metadata()
            .map_err(|source| Error::Io {
                path: path.to_path_buf(),
                source,
            })?
            .len();
        Ok(FileReader {
            file,
            path: path.to_path_buf(),
            len,
        })
    }

    /// The file's name, for reports.
    pub fn path(&self) -> &Path {
        &self.path
    }

    /// Total length in bytes.
    pub fn len(&self) -> u64 {
        self.len
    }

    /// True if the file is empty.
    pub fn is_empty(&self) -> bool {
        self.len == 0
    }

    /// Read exactly `buf.len()` bytes at `offset`.
    pub fn read_exact_at(&mut self, offset: u64, buf: &mut [u8]) -> Result<()> {
        if offset + buf.len() as u64 > self.len {
            return Err(Error::Truncated {
                what: "read",
                offset,
                need: buf.len(),
                have: self.len.saturating_sub(offset) as usize,
            });
        }
        self.file
            .seek(SeekFrom::Start(offset))
            .and_then(|_| self.file.read_exact(buf))
            .map_err(|source| Error::Io {
                path: self.path.clone(),
                source,
            })
    }

    /// Read a little-endian scalar.
    pub fn u16_at(&mut self, offset: u64) -> Result<u16> {
        let mut b = [0u8; 2];
        self.read_exact_at(offset, &mut b)?;
        Ok(u16::from_le_bytes(b))
    }

    /// Read a little-endian `u32`.
    pub fn u32_at(&mut self, offset: u64) -> Result<u32> {
        let mut b = [0u8; 4];
        self.read_exact_at(offset, &mut b)?;
        Ok(u32::from_le_bytes(b))
    }

    /// Read a little-endian `i32`.
    pub fn i32_at(&mut self, offset: u64) -> Result<i32> {
        Ok(self.u32_at(offset)? as i32)
    }

    /// Read a little-endian `u64`.
    pub fn u64_at(&mut self, offset: u64) -> Result<u64> {
        let mut b = [0u8; 8];
        self.read_exact_at(offset, &mut b)?;
        Ok(u64::from_le_bytes(b))
    }

    /// Read a little-endian `i64`.
    pub fn i64_at(&mut self, offset: u64) -> Result<i64> {
        Ok(self.u64_at(offset)? as i64)
    }
}

/// The forge's file header plus `DataHeader1`.
#[derive(Debug, Clone)]
pub struct ForgeHeader {
    /// Forge format version (27 for retail AC4).
    pub version: u32,
    /// Offset of `DataHeader1` (1050 for v27).
    pub data_header_offset: u64,
    /// Entry count claimed by `DataHeader1`.
    pub entry_count: u32,
    /// Number of `FileSet`s claimed.
    pub fileset_count: u32,
    /// Offset of the first `FileSet`.
    pub first_fileset_offset: u64,
    /// Reserved slots per set (5000).
    pub max_entries_per_set: u32,
}

/// One `FileSet` header — 48 bytes, singly linked.
#[derive(Debug, Clone)]
pub struct FileSet {
    /// Where this header starts.
    pub at: u64,
    /// How many slots are populated (not the reserved 5000).
    pub n_entries: u32,
    /// Where the 20-byte index records begin.
    pub index_table_offset: u64,
    /// Offset of the next set, or negative for the end of the chain.
    pub next_fileset_offset: i64,
    /// First global index in this set.
    pub first_index: i32,
    /// Last global index in this set.
    pub last_index: i32,
    /// Where the 192-byte info records begin.
    pub info_table_offset: u64,
    /// End of the reserved info table.
    pub info_table_end: u64,
}

/// The 192-byte info record: the useful identity of an entry.
#[derive(Debug, Clone)]
pub struct InfoRecord {
    /// Size of the stored datafile in bytes.
    pub size_on_disk: i32,
    /// UMAC hash.
    pub umac: u64,
    /// Engine version field (0 in retail).
    pub engine_version: i32,
    /// Class hash of the root resource.
    pub type_hash: u32,
    /// Timestamp.
    pub timestamp: u32,
    /// Hidden flag.
    pub is_hidden: u32,
    /// Linked-list neighbours.
    pub next_index: i32,
    /// Linked-list neighbours.
    pub prev_index: i32,
    /// Parent entry index.
    pub parent: i32,
    /// The entry name, NUL-terminated in a 128-byte field.
    pub name: String,
}

/// A 20-byte index record joined with its 192-byte info record.
#[derive(Debug, Clone)]
pub struct EntryRecord {
    /// Global index across the chain.
    pub global_index: i64,
    /// Absolute offset of the stored datafile.
    pub offset: u64,
    /// The entry's `file_id`.
    pub file_id: u64,
    /// Stored size, from the index record.
    pub size_on_disk: i32,
    /// The info record at the same slot.
    pub info: InfoRecord,
}

impl EntryRecord {
    /// The special `GlobalMetaFile` entry that is always slot 0.
    pub fn is_global_meta_file(&self) -> bool {
        self.file_id == GLOBAL_META_FILE_ID
    }
}

/// Parse the forge header.
pub fn forge_header(reader: &mut FileReader) -> Result<ForgeHeader> {
    let mut magic = [0u8; 9];
    reader.read_exact_at(0, &mut magic)?;
    if &magic != FORGE_MAGIC {
        return Err(Error::BadForgeMagic {
            offset: 0,
            found: magic,
        });
    }

    let version = reader.u32_at(9)?;
    if version != FORGE_VERSION {
        return Err(Error::UnsupportedVersion {
            found: version,
            expected: FORGE_VERSION,
        });
    }

    let data_header_offset = reader.u64_at(13)?;
    let entry_count = reader.u32_at(data_header_offset)?;
    let max_entries_per_set = reader.u32_at(data_header_offset + 0x1C)?;
    let fileset_count = reader.u32_at(data_header_offset + 0x20)?;
    let first_fileset_offset = reader.u64_at(data_header_offset + 0x24)?;

    Ok(ForgeHeader {
        version,
        data_header_offset,
        entry_count,
        fileset_count,
        first_fileset_offset,
        max_entries_per_set,
    })
}

/// Parse one `FileSet` header.
pub fn parse_fileset(reader: &mut FileReader, at: u64) -> Result<FileSet> {
    let n_entries = reader.u32_at(at)?;
    let index_table_offset = reader.u64_at(at + 0x08)?;
    let next_fileset_offset = reader.i64_at(at + 0x10)?;
    let first_index = reader.i32_at(at + 0x18)?;
    let last_index = reader.i32_at(at + 0x1C)?;
    let info_table_offset = reader.u64_at(at + 0x20)?;
    let info_table_end = reader.u64_at(at + 0x28)?;

    Ok(FileSet {
        at,
        n_entries,
        index_table_offset,
        next_fileset_offset,
        first_index,
        last_index,
        info_table_offset,
        info_table_end,
    })
}

/// Walk the `FileSet` chain.
pub fn walk_filesets(reader: &mut FileReader, header: &ForgeHeader) -> Result<Vec<FileSet>> {
    let mut sets = Vec::new();
    let mut at = header.first_fileset_offset;

    loop {
        if sets.len() >= 4096 {
            return Err(Error::Layout {
                what: "FileSet chain",
                offset: at,
                detail: "chain longer than 4096 sets — refusing to loop forever".into(),
            });
        }
        let fs = parse_fileset(reader, at)?;
        let next = fs.next_fileset_offset;
        sets.push(fs);

        if next < 0 {
            break;
        }
        if next as u64 == at {
            return Err(Error::Layout {
                what: "FileSet chain",
                offset: at,
                detail: "next_fileset_offset points at itself".into(),
            });
        }
        at = next as u64;
    }

    Ok(sets)
}

/// Read the info record at `at`.
pub fn parse_info(reader: &mut FileReader, at: u64) -> Result<InfoRecord> {
    let size_on_disk = reader.i32_at(at)?;
    let umac = reader.u64_at(at + 0x04)?;
    let engine_version = reader.i32_at(at + 0x0C)?;
    let type_hash = reader.u32_at(at + 0x10)?;
    let next_index = reader.i32_at(at + 0x1C)?;
    let prev_index = reader.i32_at(at + 0x20)?;
    let parent = reader.i32_at(at + 0x24)?;
    let timestamp = reader.u32_at(at + 0x28)?;

    let mut raw = [0u8; 128];
    reader.read_exact_at(at + 0x2C, &mut raw)?;
    let end = raw.iter().position(|&b| b == 0).unwrap_or(raw.len());
    let name = String::from_utf8_lossy(&raw[..end]).into_owned();

    let is_hidden = reader.u32_at(at + 0xBC)?;

    Ok(InfoRecord {
        size_on_disk,
        umac,
        engine_version,
        type_hash,
        timestamp,
        is_hidden,
        next_index,
        prev_index,
        parent,
        name,
    })
}

/// Read every populated entry across the chain.
pub fn walk_entries(reader: &mut FileReader, sets: &[FileSet]) -> Result<Vec<EntryRecord>> {
    let mut out = Vec::new();

    for fs in sets {
        for slot in 0..fs.n_entries as u64 {
            let idx_at = fs.index_table_offset + slot * 20;
            let offset = reader.u64_at(idx_at)?;
            let file_id = reader.u64_at(idx_at + 0x08)?;
            let size_on_disk = reader.i32_at(idx_at + 0x10)?;

            let info_at = fs.info_table_offset + slot * 192;
            let info = parse_info(reader, info_at)?;

            out.push(EntryRecord {
                global_index: fs.first_index as i64 + slot as i64,
                offset,
                file_id,
                size_on_disk,
                info,
            });
        }
    }

    Ok(out)
}

/// Per-block checksum result.
#[derive(Debug, Clone)]
pub struct BlockCheck {
    /// Block index within its container.
    pub index: u16,
    /// Declared uncompressed size.
    pub uncompressed: u16,
    /// Declared stored size.
    pub compressed: u16,
    /// The checksum found on disk.
    pub stored_checksum: u32,
    /// The checksum we computed over the stored bytes.
    pub computed_checksum: u32,
}

impl BlockCheck {
    /// Whether the stored bytes hash to the stored checksum.
    pub fn ok(&self) -> bool {
        self.stored_checksum == self.computed_checksum
    }

    /// True when the block is stored rather than compressed.
    pub fn is_raw(&self) -> bool {
        self.uncompressed == self.compressed
    }
}

/// One `CompressedFileData` container, walked with every block checksummed.
#[derive(Debug, Clone)]
pub struct ContainerWalk {
    /// Offset the container starts at.
    pub at: u64,
    /// Offset just past the container.
    pub end: u64,
    /// Container format version.
    pub version: i16,
    /// Compression algorithm byte.
    pub algorithm: u8,
    /// Max uncompressed block size.
    pub max_uncompressed_block: u16,
    /// Max compressed block size.
    pub max_compressed_block: u16,
    /// Every block, in order.
    pub blocks: Vec<BlockCheck>,
}

impl ContainerWalk {
    /// How many blocks failed their checksum.
    pub fn checksum_mismatches(&self) -> usize {
        self.blocks.iter().filter(|b| !b.ok()).count()
    }

    /// Total bytes as stored (including per-block checksums).
    pub fn stored_bytes(&self) -> u64 {
        self.blocks
            .iter()
            .map(|b| b.compressed as u64 + 4)
            .sum::<u64>()
    }

    /// Total bytes once decompressed.
    pub fn uncompressed_bytes(&self) -> u64 {
        self.blocks.iter().map(|b| b.uncompressed as u64).sum()
    }

    /// Blocks stored rather than compressed.
    pub fn raw_blocks(&self) -> usize {
        self.blocks.iter().filter(|b| b.is_raw()).count()
    }
}

/// Walk and checksum one container at `at`.
pub fn walk_container(reader: &mut FileReader, at: u64) -> Result<ContainerWalk> {
    let mut head = [0u8; 17];
    reader.read_exact_at(at, &mut head)?;

    let magic = u64::from_le_bytes(head[0..8].try_into().unwrap());
    if magic != CONTAINER_MAGIC {
        return Err(Error::BadContainerMagic {
            offset: at,
            found: magic,
        });
    }

    let version = i16::from_le_bytes([head[8], head[9]]);
    let algorithm = head[10];
    let max_uncompressed_block = u16::from_le_bytes([head[11], head[12]]);
    let max_compressed_block = u16::from_le_bytes([head[13], head[14]]);
    let block_count = u16::from_le_bytes([head[15], head[16]]);

    let mut table = vec![0u8; block_count as usize * 4];
    reader.read_exact_at(at + 17, &mut table)?;

    let mut cursor = at + 17 + table.len() as u64;
    let mut blocks = Vec::with_capacity(block_count as usize);
    let mut scratch: Vec<u8> = Vec::new();

    for i in 0..block_count {
        let t = i as usize * 4;
        let uncompressed = u16::from_le_bytes([table[t], table[t + 1]]);
        let compressed = u16::from_le_bytes([table[t + 2], table[t + 3]]);

        let stored_checksum = reader.u32_at(cursor)?;
        cursor += 4;

        scratch.resize(compressed as usize, 0);
        reader.read_exact_at(cursor, &mut scratch)?;
        cursor += compressed as u64;

        let computed_checksum = adler32(&scratch);

        blocks.push(BlockCheck {
            index: i,
            uncompressed,
            compressed,
            stored_checksum,
            computed_checksum,
        });
    }

    Ok(ContainerWalk {
        at,
        end: cursor,
        version,
        algorithm,
        max_uncompressed_block,
        max_compressed_block,
        blocks,
    })
}

/// One entry's stored datafile, structurally walked.
#[derive(Debug, Clone)]
pub struct EntryWalk {
    /// Where the datafile starts.
    pub entry_offset: u64,
    /// The size the index record declared.
    pub declared_size: i32,
    /// `prefetch_len` — the skipped prefetch block.
    pub prefetch_len: u32,
    /// The compressed header table.
    pub header_table: ContainerWalk,
    /// The compressed data stream.
    pub data_stream: ContainerWalk,
    /// Where walking finished.
    pub end: u64,
}

impl EntryWalk {
    /// Does walking end exactly where the index record says it should?
    ///
    /// This is oracle P0.1. A mismatch means our model of the datafile is wrong, and every
    /// downstream offset would be silently shifted.
    pub fn ends_exactly(&self) -> bool {
        self.end == self.entry_offset + self.declared_size.max(0) as u64
    }

    /// Signed distance from the expected end; 0 is pass.
    pub fn overrun(&self) -> i64 {
        self.end as i64 - (self.entry_offset as i64 + self.declared_size.max(0) as i64)
    }

    /// Total checksum mismatches across both containers.
    pub fn checksum_mismatches(&self) -> usize {
        self.header_table.checksum_mismatches() + self.data_stream.checksum_mismatches()
    }

    /// Total blocks across both containers.
    pub fn block_count(&self) -> usize {
        self.header_table.blocks.len() + self.data_stream.blocks.len()
    }

    /// Whether any block exceeds the 32 KiB cap the `u16` sizes imply.
    pub fn block_size_ok(&self) -> bool {
        self.header_table
            .blocks
            .iter()
            .chain(self.data_stream.blocks.iter())
            .all(|b| b.compressed <= 0x8000 && b.uncompressed <= 0x8000)
    }
}

/// Walk one entry's stored datafile: `prefetch`, then two containers.
pub fn walk_entry(reader: &mut FileReader, entry_offset: u64, declared_size: i32) -> Result<EntryWalk> {
    let prefetch_len = reader.u32_at(entry_offset)?;
    let after_prefetch = entry_offset + 4 + prefetch_len as u64;

    let header_table = walk_container(reader, after_prefetch)?;
    let data_stream = walk_container(reader, header_table.end)?;
    let end = data_stream.end;

    Ok(EntryWalk {
        entry_offset,
        declared_size,
        prefetch_len,
        header_table,
        data_stream,
        end,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Known class hashes from `docs/FORMATS.md` §6 must reproduce.
    #[test]
    fn class_hash_matches_known_values() {
        assert_eq!(class_hash("Entity"), 0x0984_415E);
        assert_eq!(class_hash("Visual"), 0xEC65_8D29);
        assert_eq!(class_hash("World"), 0xFBB6_3E47);
        assert_eq!(class_hash("GridCellDataBlock"), 0xAC2B_BF68);
        assert_eq!(class_hash("MeshShape"), 0xB22B_3E61);
        assert_eq!(class_hash("BuildTable"), 0x22EC_BE63);
    }

    /// Two independent sources agree on this one (`CLAIMS.md` C30).
    #[test]
    fn class_hash_matches_the_documented_navigation_manager_value() {
        assert_eq!(class_hash("NavigationManager"), 0x09B9_C3F3);
    }

    /// Our CRC-32 must agree with the crate we depend on. If these ever diverge, one of the two is
    /// wrong and everything downstream is suspect.
    #[test]
    fn class_hash_agrees_with_bf_assets() {
        for name in [
            "Entity",
            "World",
            "Mesh",
            "Material",
            "Visual",
            "GridCellDataBlock",
            "TerrainChunkMesh",
            "NavigationManager",
            "LODSelector",
        ] {
            assert_eq!(
                class_hash(name),
                bf_assets::class_hash(name),
                "class_hash({name}) disagrees with bf_assets"
            );
        }
    }

    /// Guard against the padding constant drifting from the spec.
    #[test]
    fn constants_match_the_spec() {
        assert_eq!(CONTAINER_MAGIC, 0x1004_FA99_57FB_AA33);
        assert_eq!(MAX_ENTRIES_PER_SET, 5000);
        assert_eq!(FORGE_PADDING, 32 * 1024);
        assert_eq!(FORGE_VERSION, 27);
    }
}
