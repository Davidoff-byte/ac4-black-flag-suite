//! Write a new, small forge (version 27) holding a list of datafiles.
//!
//! Layout copied from retail `DataPC_TitleScreen.forge` (read 2026-12-14, ac4map
//! `FORMATS.md` §1.1-1.4): file header, data header at 0x41A, one FileSet at 1094 with
//! 5000 reserved index (20 B) and info (192 B) slots, then the datafiles back to back,
//! padded to 32 KiB. Entry 0 is the GlobalMetaFile (id 16), copied from that forge.
//! Info record values follow the retail ones (linked next/prev indices, tail 4,0,4,0);
//! the UMAC field is a name hash, as AnvilToolkit's `CreateForgeEntry` writes it.

use std::path::Path;

pub struct OutEntry {
    pub file_id: u64,
    pub type_hash: u32,
    pub name: String,
    pub stored: Vec<u8>,
}

const SLOTS: usize = 5000;
const SET_AT: usize = 1094;

fn fnv64(s: &str) -> u64 {
    let mut h: u64 = 0xcbf2_9ce4_8422_2325;
    for b in s.bytes() {
        h ^= b as u64;
        h = h.wrapping_mul(0x100_0000_01b3);
    }
    h
}

/// GlobalMetaFile stored bytes and its info record, read from a retail forge.
pub fn global_meta(game_dir: &Path) -> Result<(Vec<u8>, Vec<u8>), String> {
    let p = game_dir.join("DataPC_TitleScreen.forge");
    let b = std::fs::read(&p).map_err(|e| format!("{}: {e}", p.display()))?;
    let rd64 = |o: usize| i64::from_le_bytes(b[o..o + 8].try_into().unwrap());
    let set = rd64(0x41A + 0x24) as usize;
    let index = rd64(set + 8) as usize;
    let info = rd64(set + 0x20) as usize;
    let off = rd64(index) as usize;
    let id = u64::from_le_bytes(b[index + 8..index + 16].try_into().unwrap());
    let size = i32::from_le_bytes(b[index + 16..index + 20].try_into().unwrap()) as usize;
    if id != 16 {
        return Err(format!("TitleScreen entry 0 is {id:#x}, expected the GlobalMetaFile (16)"));
    }
    Ok((b[off..off + size].to_vec(), b[info..info + 192].to_vec()))
}

pub fn write_forge(out: &Path, game_dir: &Path, entries: &[OutEntry]) -> Result<u64, String> {
    write_forge_meta(out, game_dir, entries, None)
}

/// As `write_forge`, with the GlobalMetaFile bytes replaced (a ModPackage forge names its
/// package there).
pub fn write_forge_meta(out: &Path, game_dir: &Path, entries: &[OutEntry], meta_override: Option<&[u8]>) -> Result<u64, String> {
    let (mut meta, meta_info) = global_meta(game_dir)?;
    if let Some(m) = meta_override {
        meta = m.to_vec();
    }
    let n = entries.len() + 1;
    if n > SLOTS {
        return Err(format!("{n} entries > {SLOTS}"));
    }
    let index_at = SET_AT + 48;
    let info_at = index_at + SLOTS * 20;
    let info_end = info_at + SLOTS * 192;
    let mut b = vec![0u8; info_end];
    b[..9].copy_from_slice(b"scimitar\0");
    b[9..13].copy_from_slice(&27u32.to_le_bytes());
    b[0x0D..0x15].copy_from_slice(&0x41Au64.to_le_bytes());
    b[0x15..0x1D].copy_from_slice(&16u64.to_le_bytes());
    b[0x1D..0x21].copy_from_slice(&1u32.to_le_bytes());
    let dh = 0x41A;
    b[dh..dh + 4].copy_from_slice(&(n as u32).to_le_bytes());
    b[dh + 4..dh + 8].copy_from_slice(&2u32.to_le_bytes());
    b[dh + 0x14..dh + 0x18].copy_from_slice(&(-1i32).to_le_bytes());
    b[dh + 0x18..dh + 0x1C].copy_from_slice(&(-1i32).to_le_bytes());
    b[dh + 0x1C..dh + 0x20].copy_from_slice(&(SLOTS as u32).to_le_bytes());
    b[dh + 0x20..dh + 0x24].copy_from_slice(&1u32.to_le_bytes());
    b[dh + 0x24..dh + 0x2C].copy_from_slice(&(SET_AT as i64).to_le_bytes());
    let s = SET_AT;
    b[s..s + 4].copy_from_slice(&(n as u32).to_le_bytes());
    b[s + 4..s + 8].copy_from_slice(&2u32.to_le_bytes());
    b[s + 8..s + 16].copy_from_slice(&(index_at as i64).to_le_bytes());
    b[s + 16..s + 24].copy_from_slice(&(-1i64).to_le_bytes());
    b[s + 24..s + 28].copy_from_slice(&0i32.to_le_bytes());
    b[s + 28..s + 32].copy_from_slice(&((SLOTS - 1) as i32).to_le_bytes());
    b[s + 32..s + 40].copy_from_slice(&(info_at as i64).to_le_bytes());
    b[s + 40..s + 48].copy_from_slice(&(info_end as i64).to_le_bytes());

    let stamp = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map(|d| d.as_secs() as u32).unwrap_or(0);
    let mut data: Vec<u8> = Vec::new();
    // entry 0: GlobalMetaFile
    let mut put = |b: &mut Vec<u8>, i: usize, id: u64, stored: &[u8], info: Option<&[u8]>, type_hash: u32, name: &str, data: &mut Vec<u8>| {
        let off = info_end + data.len();
        data.extend_from_slice(stored);
        let ix = index_at + i * 20;
        b[ix..ix + 8].copy_from_slice(&(off as i64).to_le_bytes());
        b[ix + 8..ix + 16].copy_from_slice(&id.to_le_bytes());
        b[ix + 16..ix + 20].copy_from_slice(&(stored.len() as i32).to_le_bytes());
        let m = info_at + i * 192;
        if let Some(src) = info {
            b[m..m + 192].copy_from_slice(src);
        } else {
            b[m..m + 4].copy_from_slice(&(stored.len() as i32).to_le_bytes());
            b[m + 4..m + 12].copy_from_slice(&fnv64(name).to_le_bytes());
            b[m + 0x10..m + 0x14].copy_from_slice(&type_hash.to_le_bytes());
            b[m + 0x28..m + 0x2C].copy_from_slice(&stamp.to_le_bytes());
            let nb = name.as_bytes();
            let k = nb.len().min(127);
            b[m + 0x2C..m + 0x2C + k].copy_from_slice(&nb[..k]);
            b[m + 0xAC..m + 0xB0].copy_from_slice(&4u32.to_le_bytes());
            b[m + 0xB8..m + 0xBC].copy_from_slice(&4u32.to_le_bytes());
        }
        // linked list: next / prev
        let next: i32 = if i + 1 < n { (i + 1) as i32 } else { -1 };
        let prev: i32 = if i == 0 { -1 } else { (i - 1) as i32 };
        b[m + 0x1C..m + 0x20].copy_from_slice(&next.to_le_bytes());
        b[m + 0x20..m + 0x24].copy_from_slice(&prev.to_le_bytes());
        b[m..m + 4].copy_from_slice(&(stored.len() as i32).to_le_bytes());
    };
    put(&mut b, 0, 16, &meta, Some(&meta_info), 0, "GlobalMetaFile", &mut data);
    for (i, e) in entries.iter().enumerate() {
        put(&mut b, i + 1, e.file_id, &e.stored, None, e.type_hash, &e.name, &mut data);
    }
    b.extend_from_slice(&data);
    let rem = b.len() % 0x8000;
    if rem != 0 {
        b.resize(b.len() + 0x8000 - rem, 0);
    }
    if let Some(p) = out.parent() {
        std::fs::create_dir_all(p).map_err(|e| e.to_string())?;
    }
    // Whole or not at all: a temp file beside it, flushed, then renamed over (a stopped build leaves the old file).
    let tmp = out.with_extension("forge.part");
    {
        use std::io::Write;
        let mut f = std::fs::File::create(&tmp).map_err(|e| format!("{}: {e}", tmp.display()))?;
        f.write_all(&b).and_then(|_| f.sync_all()).map_err(|e| { let _ = std::fs::remove_file(&tmp); format!("{}: {e}", tmp.display()) })?;
    }
    std::fs::rename(&tmp, out).map_err(|e| { let _ = std::fs::remove_file(&tmp); format!("{}: {e}", out.display()) })?;
    Ok(b.len() as u64)
}
