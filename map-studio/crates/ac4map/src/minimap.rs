//! The minimap's picture of a place: `<Place>_<level>_<x>_<y>_MapDesc` files in DataPC_extra (Cozumel: level 7 is
//! 4 x 4 tiles, level 6 is 2 x 2; each file a 102-byte descriptor plus one TextureMap, 256 x 256 BC1 with no mips:
//! the last 32768 bytes of its body; `examples/minimap.rs`, 2026-12-17). The tiles are a top-down picture of the old
//! island, so an own map's minimap showed land that is not there.
//!
//! An own map gets its own copies of the place's tiles under new ids, listed in its own map table (crate::mapscreen).

use crate::datafile::Datafile;
use crate::forgeout::OutEntry;
use crate::query;
use std::path::Path;

const TEXTURE_MAP: u32 = 0xA2B7_E917;
const MAP_DESC: u32 = 0x989D_C6B2;
const SIDE: usize = 256;
const BC1: usize = SIDE * SIDE / 2;

/// A minimap tile file of the game.
pub struct Tile {
    pub level: u32,
    pub x: u32,
    pub y: u32,
    pub file: OutEntry,
}

/// Every minimap tile of `place` in `extra` (DataPC_extra.forge).
pub fn tiles(extra: &Path, place: &str) -> Result<Vec<Tile>, String> {
    let mut out = vec![];
    for e in query::load_entries(extra).map_err(|e| e.to_string())?.entries {
        let Some(rest) = e.info.name.strip_prefix(&format!("{place}_")).and_then(|r| r.strip_suffix("_MapDesc")) else { continue };
        let n: Vec<u32> = rest.split('_').filter_map(|s| s.parse().ok()).collect();
        if n.len() != 3 || e.info.type_hash != MAP_DESC {
            continue;
        }
        let stored = query::read_entry_bytes(extra, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?;
        out.push(Tile { level: n[0], x: n[1], y: n[2], file: OutEntry { file_id: e.file_id, type_hash: e.info.type_hash, name: e.info.name.clone(), stored } });
    }
    Ok(out)
}

/// The tile's picture as BC1 blocks (64 x 64 blocks of 8 bytes, rows top first).
pub fn blocks(t: &Tile) -> Result<Vec<u8>, String> {
    let d = Datafile::parse(&t.file.stored)?;
    let r = d.records.iter().find(|r| r.class == TEXTURE_MAP).ok_or_else(|| format!("{}: no picture", t.file.name))?;
    if r.body.len() < BC1 + 0x9E {
        return Err(format!("{}: picture too short", t.file.name));
    }
    Ok(r.body[r.body.len() - BC1..].to_vec())
}

/// Put new BC1 blocks into the tile.
pub fn set_blocks(t: &mut Tile, bc1: &[u8]) -> Result<(), String> {
    if bc1.len() != BC1 {
        return Err("a minimap tile is 32768 bytes of BC1".into());
    }
    let mut d = Datafile::parse(&t.file.stored)?;
    let r = d.records.iter_mut().find(|r| r.class == TEXTURE_MAP).ok_or_else(|| format!("{}: no picture", t.file.name))?;
    let n = r.body.len();
    r.body[n - BC1..].copy_from_slice(bc1);
    t.file.stored = d.serialize();
    Ok(())
}

/// One BC1 block of a single colour (RGB565), or fully transparent.
pub fn solid(rgb: Option<[u8; 3]>) -> [u8; 8] {
    match rgb {
        None => [0, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF],
        Some([r, g, b]) => {
            let c = ((r as u16 >> 3) << 11) | ((g as u16 >> 2) << 5) | (b as u16 >> 3);
            // colour0 > colour1 keeps the four-colour mode; index 0 everywhere
            let (c0, c1) = if c == 0 { (1u16, 0u16) } else { (c, c - 1) };
            let mut o = [0u8; 8];
            o[0..2].copy_from_slice(&c0.to_le_bytes());
            o[2..4].copy_from_slice(&c1.to_le_bytes());
            o
        }
    }
}
