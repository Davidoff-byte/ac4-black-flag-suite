//! `TerrainChunkMesh`: one 32 m tile of hilly ground, as Cozumel has it (flat towns use ordinary meshes).
//!
//! `u32 vertex bytes` at 0x8A, then 20 bytes a vertex (`i16x3` position in -1/256 m, the rest normal, tangent and
//! map coordinates), `u32 index bytes`, `u16` triangle corners. The vertex count stands at 0x52, the triangle count
//! at 0x5A. All three axes are stored negated: only then do Cozumel's tiles join up (all 1300 shared border corners
//! within 5 cm; `work/edges.py`, which tries every other way round too).

pub const TERRAIN_CHUNK_MESH: u32 = 0xE1C7_2FA2;
const VERTEX: usize = 20;

/// Corners (relative to the tile's object) and triangles.
pub fn tile(body: &[u8]) -> Result<(Vec<[f32; 3]>, Vec<u32>), String> {
    let u32_at = |o: usize| body.get(o..o + 4).map(|b| u32::from_le_bytes(b.try_into().unwrap()) as usize).ok_or("ground tile is cut short");
    let (n, tris, bytes) = (u32_at(0x52)?, u32_at(0x5A)?, u32_at(0x8A)?);
    if n == 0 || bytes != n * VERTEX || u32_at(0x8E + bytes)? != tris * 6 {
        return Err(format!("ground tile not understood: {n} corners, {tris} triangles, {bytes} bytes"));
    }
    let i16_at = |o: usize| i16::from_le_bytes([body[o], body[o + 1]]) as f32 / -256.0;
    let pos = (0..n).map(|i| 0x8E + i * VERTEX).map(|o| [i16_at(o), i16_at(o + 2), i16_at(o + 4)]).collect();
    let at = 0x92 + bytes;
    let idx: Vec<u32> = body.get(at..at + tris * 6).ok_or("ground tile is cut short")?.chunks(2).map(|b| u16::from_le_bytes([b[0], b[1]]) as u32).collect();
    if idx.iter().any(|&i| i as usize >= n) {
        return Err("ground tile: a triangle names a corner that isn't there".into());
    }
    Ok((pos, idx))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{datafile::Datafile, query};

    /// Every ground tile of Cozumel reads whole, and spans at most its 32 m (far versions: up to the map's 512 m / 2).
    #[test]
    fn cozumel_ground_reads() {
        let f = crate::paths::game_dir().join("DataPC_Cozumel.forge");
        let Ok(entries) = query::load_entries(&f) else { return };
        let (mut near, mut all) = (0, 0);
        for e in entries.entries.iter().filter(|e| e.info.type_hash == TERRAIN_CHUNK_MESH) {
            let d = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
            let (p, t) = tile(&d.records[0].body).unwrap_or_else(|x| panic!("{}: {x}", e.info.name));
            assert!(!t.is_empty());
            all += 1;
            if e.info.name.contains("LOD0") {
                assert!(p.iter().all(|p| p[0].abs() <= 16.01 && p[1].abs() <= 16.01), "{}", e.info.name);
                near += 1;
            }
        }
        assert!(near > 20 && all > near, "{near} of {all}");
    }
}
