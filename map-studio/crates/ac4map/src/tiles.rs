//! New ground tiles where a map has none, so ground made with the brushes shows up close everywhere in its box.
//!
//! A map's near ground is a grid of 32 m tiles (`*_LOD0_Chunk_*`): an entity in a place (`Cell*`) that names its
//! `TerrainChunkMesh` file twice (+0x8C, +0xA2 of the entity body in Cozumel) and the tile of the next detail level as
//! its parent (+0x6F; `examples/entdump.rs`, 2026-12-17). Cozumel has them in only 105 of the 192 spots of its box
//! (`examples/tilemap.rs`), so land raised outside the old island showed only from far away (LOD3), in game.
//! Each missing spot gets a copy of the nearest tile, with ids of its own, put into the top place (always loaded),
//! with no parent: it has no coarser tile to give way to. `ground::reshape` then shapes it like every other tile.

use crate::datafile::Datafile;
use crate::entity::ENTITY_CLASS;
use crate::forgeout::OutEntry;
use crate::modmap::{add_companion, companion_flags, insert_ref, GRID_CELL_DATA_BLOCK};
use crate::terrain::TERRAIN_CHUNK_MESH;

const SIZE: f32 = 32.0;
const MATERIAL: u32 = 0x85C8_17C3;
/// Where a tile mesh names its material, from the end of its body (as in `paint.rs`).
const TILE_MATERIAL: usize = 122 - 0x1F;
const POSITION: usize = 14 + 48;
/// Where a near tile names the tile of the next detail level, after a zero byte.
const PARENT: usize = 0x6F;
/// Where a ground material names its mask (as in `paint.rs`).
const MASK: usize = 0x1C1;

fn put_u64(b: &mut [u8], old: u64, new: u64) -> usize {
    let mut n = 0;
    for o in 0..b.len().saturating_sub(7) {
        if u64::from_le_bytes(b[o..o + 8].try_into().unwrap()) == old {
            b[o..o + 8].copy_from_slice(&new.to_le_bytes());
            n += 1;
        }
    }
    n
}

/// Fill every missing 32 m spot between `lo` and `hi` (metres, spot corners) with a copy of the nearest near tile.
/// `base`: the first id to use (two for each new tile). Returns how many were made.
pub fn grow(out: &mut Vec<OutEntry>, lo: [f32; 2], hi: [f32; 2], base: u64) -> Result<usize, String> {
    // The near tiles: where they stand, which place holds them, their mesh file.
    let cells: Vec<usize> = (0..out.len()).filter(|&i| out[i].type_hash == GRID_CELL_DATA_BLOCK && out[i].name.starts_with("Cell")).collect();
    let top = *cells.iter().max_by(|&&a, &&b| out[a].name.cmp(&out[b].name)).ok_or("no places")?;
    // Every tile mesh by its name (a copied file's own name has the map's name added, and some files hold more than
    // one mesh), with the file it is in.
    let mut meshes: std::collections::HashMap<String, (crate::datafile::Record, u64)> = Default::default();
    for e in out.iter().filter(|e| e.type_hash == TERRAIN_CHUNK_MESH || e.type_hash == GRID_CELL_DATA_BLOCK) {
        let Ok(d) = Datafile::parse(&e.stored) else { continue };
        for r in d.records.into_iter().filter(|r| r.class == TERRAIN_CHUNK_MESH) {
            meshes.entry(r.name.clone()).or_insert((r, e.file_id));
        }
    }
    struct Tile { at: [f32; 3], rec: crate::datafile::Record, mesh: crate::datafile::Record, flag: u8 }
    let mut taken: std::collections::HashSet<(i32, i32)> = Default::default();
    // the material of each 64 m square that has tiles
    let mut squares: std::collections::HashMap<(i32, i32), u64> = Default::default();
    let spot = |v: f32| ((v - SIZE / 2.0) / SIZE).round() as i32;
    let mut have: Vec<Tile> = vec![];
    for &c in &cells {
        let d = Datafile::parse(&out[c].stored)?;
        let flags = companion_flags(&d.prefetch)?;
        for r in d.records.iter().filter(|r| r.class == ENTITY_CLASS && r.name.contains("_LOD0_Chunk_")) {
            let Some(b) = r.body.get(POSITION..POSITION + 12) else { continue };
            let at: [f32; 3] = std::array::from_fn(|k| f32::from_le_bytes(b[4 * k..4 * k + 4].try_into().unwrap()));
            taken.insert((spot(at[0]), spot(at[1])));
            if let Some(o) = meshes.get(&r.name).and_then(|m| m.0.body.len().checked_sub(TILE_MATERIAL).map(|o| (o, &m.0.body))) {
                squares.insert((spot(at[0]).div_euclid(2), spot(at[1]).div_euclid(2)), u64::from_le_bytes(o.1[o.0..o.0 + 8].try_into().unwrap()));
            }
            // only a tile whose mesh is a file of its own is copied
            let Some((m, file)) = meshes.get(&r.name) else { continue };
            if m.id != *file {
                continue;
            }
            let flag = flags.iter().find(|f| f.0 == *file).map_or(0, |f| f.1);
            if have.iter().all(|t| t.at != at) {
                have.push(Tile { at, rec: r.clone(), mesh: m.clone(), flag });
            }
        }
    }
    if have.is_empty() {
        return Err("this map has no near ground tiles".into());
    }
    let mut top_d = Datafile::parse(&out[top].stored)?;
    // Materials of the ground (class 0x85C817C3) and the files each one names (its mask): a near tile's material is
    // kept in the files of the coarser tiles over it (`examples/filedump.rs`: COZ_Terrain_000_LOD2_Chunk_0005 holds
    // COZ_Terrain_000_30 and lists its mask), which are not loaded far from there, so a copy far away was plain grey.
    // The new tile's own file gets the material and lists the mask, as those files do.
    // A material and the files it names, as its tiles' files ask for them.
    let mut mats: std::collections::HashMap<u64, (crate::datafile::Record, Vec<(u64, u8)>)> = Default::default();
    for e in out.iter().filter(|e| e.type_hash == TERRAIN_CHUNK_MESH || e.type_hash == GRID_CELL_DATA_BLOCK) {
        let Ok(d) = Datafile::parse(&e.stored) else { continue };
        let files = companion_flags(&d.prefetch)?;
        for r in d.records.iter().filter(|r| r.class == MATERIAL) {
            let named: Vec<(u64, u8)> = files.iter().filter(|f| r.body.windows(8).any(|w| u64::from_le_bytes(w.try_into().unwrap()) == f.0)).copied().collect();
            let slot = mats.entry(r.id).or_insert_with(|| (r.clone(), vec![]));
            if slot.1.len() < named.len() {
                slot.1 = named;
            }
        }
    }
    let mut asked: std::collections::HashMap<u64, u8> = Default::default();
    for e in out.iter() {
        if let Ok(d) = Datafile::parse(&e.stored) {
            if let Ok(c) = companion_flags(&d.prefetch) {
                asked.extend(c);
            }
        }
    }
    // file id -> its type, first of each id as `out.iter().find` gave it (a search of every file at every byte of a
    // material cost seconds, 2026-12-18)
    let mut kind_of: std::collections::HashMap<u64, u32> = Default::default();
    for e in out.iter() {
        kind_of.entry(e.file_id).or_insert(e.type_hash);
    }
    let mut own_mats: std::collections::HashSet<u64> = Default::default();
    let mut new_masks: Vec<(u64, u64)> = vec![];
    let all: Vec<Datafile> = cells.iter().filter(|&&c| c != top).map(|&c| Datafile::parse(&out[c].stored)).collect::<Result<_, _>>()?;
    let mut made = 0u64;
    let mut new_files = vec![];
    for sx in (lo[0] / SIZE).floor() as i32..(hi[0] / SIZE).ceil() as i32 {
        for sy in (lo[1] / SIZE).floor() as i32..(hi[1] / SIZE).ceil() as i32 {
            if taken.contains(&(sx, sy)) {
                continue;
            }
            if made * 2 + 1 > 0xFFF {
                return Err("too many new ground tiles".into());
            }
            let at = [sx as f32 * SIZE + SIZE / 2.0, sy as f32 * SIZE + SIZE / 2.0];
            // the nearest tile in the same quarter of its 64 m square (a square's tiles share one material and mask)
            let same = |t: &&Tile| spot(t.at[0]).rem_euclid(2) == sx.rem_euclid(2) && spot(t.at[1]).rem_euclid(2) == sy.rem_euclid(2);
            let near = |t: &&Tile| (t.at[0] - at[0]).hypot(t.at[1] - at[1]);
            let t = have.iter().filter(same).min_by(|a, b| near(a).total_cmp(&near(b))).or_else(|| have.iter().min_by(|a, b| near(a).total_cmp(&near(b)))).unwrap();
            let (eid, mid) = (base | (made * 2), base | (made * 2 + 1));
            let name = format!("{}_new_{}_{}", t.rec.name, sx, sy);
            // the mesh file: the mesh alone, under the new id and name
            let old_mesh = t.mesh.id;
            let mut m = t.mesh.clone();
            put_u64(&mut m.body, old_mesh, mid);
            m.id = mid;
            rename(&mut m, &name);
            let pre = out.iter().find(|e| e.file_id == old_mesh).and_then(|e| Datafile::parse(&e.stored).ok()).map_or(vec![0; 4], |d| d.prefetch);
            let mut md = Datafile { prefetch: pre, records: vec![m] };
            // What the mesh names in its place (its material, the material's textures and their files) goes into the
            // top place too, or the tile shows plain grey (in game 2026-12-17).
            share(&all, &md, &mut top_d)?;
            let b = &md.records[0].body;
            let mo = b.len().checked_sub(TILE_MATERIAL).ok_or("a tile mesh too short")?;
            let mat = u64::from_le_bytes(b[mo..mo + 8].try_into().unwrap());
            // One material and mask for each 64 m square, as the game's own ground has (`examples/sqmats.rs`: 33 of
            // Cozumel's squares, each one material): a square with tiles of its own keeps theirs; a square of only new
            // tiles gets its own copy, so painting it does not paint the square the copy came from (in game
            // 2026-12-17: rock painted at one place showed on far new tiles).
            let sq = (sx.div_euclid(2), sy.div_euclid(2));
            let mine = match squares.get(&sq) {
                Some(&m) => m,
                None => {
                    let (r, files) = mats.get(&mat).ok_or_else(|| format!("{}: its material is not in the map", t.rec.name))?;
                    let mask = u64::from_le_bytes(r.body.get(MASK..MASK + 8).ok_or("a ground material too short")?.try_into().unwrap());
                    let (nm, nk) = (base | 0x1000 | (squares.len() as u64 * 2), base | 0x1000 | (squares.len() as u64 * 2 + 1));
                    if squares.len() * 2 + 1 > 0xFFF {
                        return Err("too many new ground squares".into());
                    }
                    let src = out.iter().chain(new_files.iter()).find(|e| e.file_id == mask).ok_or("the mask of a ground is not in the map")?;
                    let mut kd = Datafile::parse(&src.stored)?;
                    let kname = format!("{}_new_{}_{}", kd.records[0].name, sq.0, sq.1);
                    for k in kd.records.iter_mut() {
                        if k.id == mask {
                            put_u64(&mut k.body, mask, nk);
                            k.id = nk;
                            rename(k, &kname);
                        }
                    }
                    if kd.records.iter().all(|k| k.id != nk) {
                        return Err("the mask file of a ground holds no mask".into());
                    }
                    new_files.push(OutEntry { file_id: nk, type_hash: src.type_hash, name: kname, stored: kd.serialize() });
                    let mut m = r.clone();
                    put_u64(&mut m.body, mask, nk);
                    put_u64(&mut m.body, m.id, nm);
                    m.id = nm;
                    let mname = format!("{}_new_{}_{}", m.name, sq.0, sq.1);
                    rename(&mut m, &mname);
                    // every file the material names comes with it, as other files ask for it: the copy has no file of
                    // its own that the game loads anyway
                    let mut flags: Vec<(u64, u8)> = files.iter().map(|&(id, f)| (if id == mask { nk } else { id }, f)).collect();
                    for o in 0..m.body.len().saturating_sub(7) {
                        let v = u64::from_le_bytes(m.body[o..o + 8].try_into().unwrap());
                        // as other files ask for it, else as a texture (2) or a material template (1) is asked for
                        let f = asked.get(&v).copied().or_else(|| kind_of.get(&v).map(|&t| if t == 0xBCFB_3C7A { 1 } else { 2 }));
                        if let Some(f) = f {
                            if flags.iter().all(|x| x.0 != v) {
                                flags.push((v, f));
                            }
                        }
                    }
                    // A material the tiles name is looked up as a file of that id (the game loaded "file 0x2D20B3D042"
                    // and crashed when it was only a record in the tile's file, 2026-12-17): the copy is a file of its own.
                    let mut mf = Datafile { prefetch: vec![0; 4], records: vec![m.clone()] };
                    for &(id, f) in &flags {
                        add_companion(&mut mf.prefetch, id, f)?;
                    }
                    new_files.push(OutEntry { file_id: nm, type_hash: MATERIAL, name: mname.clone(), stored: mf.serialize() });
                    let flag = out.iter().filter(|e| e.type_hash == MATERIAL).find_map(|e| asked.get(&e.file_id).copied()).unwrap_or(2);
                    mats.insert(nm, (m, vec![(nm, flag)]));
                    own_mats.insert(nm);
                    squares.insert(sq, nm);
                    new_masks.push((mask, nk));
                    nm
                }
            };
            // the mesh names its material twice (+0x2345 and +0x2389 in a 9120-byte Cozumel tile, `examples/mentions.rs`)
            put_u64(&mut md.records[0].body, mat, mine);
            let (r, files) = mats.get(&mine).ok_or_else(|| format!("{name}: material {mine:#x} is not in the map"))?;
            md.records.push(r.clone());
            if own_mats.contains(&mine) {
                if let Some(Ok(d)) = new_files.iter().find(|e| e.file_id == mine).map(|e| Datafile::parse(&e.stored)) {
                    for (id, f) in companion_flags(&d.prefetch)? {
                        add_companion(&mut md.prefetch, id, f)?;
                    }
                }
            }
            for &(id, flag) in files {
                add_companion(&mut md.prefetch, id, flag)?;
            }
            new_files.push(OutEntry { file_id: mid, type_hash: TERRAIN_CHUNK_MESH, name: name.clone(), stored: md.serialize() });
            // the entity: new id, new mesh, no parent, new place
            let mut e = t.rec.clone();
            let old_parent = u64::from_le_bytes(e.body[PARENT..PARENT + 8].try_into().unwrap());
            put_u64(&mut e.body, e.id, eid);
            put_u64(&mut e.prefix, old_mesh, mid);
            if put_u64(&mut e.body, old_mesh, mid) == 0 {
                return Err(format!("{}: its mesh is not named in it", t.rec.name));
            }
            if old_parent != 0 {
                e.body[PARENT..PARENT + 8].copy_from_slice(&0u64.to_le_bytes());
            }
            e.body[POSITION..POSITION + 4].copy_from_slice(&at[0].to_le_bytes());
            e.body[POSITION + 4..POSITION + 8].copy_from_slice(&at[1].to_le_bytes());
            e.id = eid;
            rename(&mut e, &name);
            let first = top_d.records.iter().position(|r| r.class == ENTITY_CLASS).unwrap_or(top_d.records.len());
            top_d.records.insert(first, e);
            insert_ref(&mut top_d.records[0], eid)?;
            add_companion(&mut top_d.prefetch, mid, t.flag)?;
            made += 1;
        }
    }
    // the far look of each new mask: a copy of its original's proxy picture under the new id
    for r in top_d.records.iter_mut().filter(|r| r.class == PROXY_TEXTURES) {
        for &(old, new) in &new_masks {
            proxy_copy(&mut r.body, old as u32, new as u32)?;
        }
    }
    out[top].stored = top_d.serialize();
    out.extend(new_files);
    Ok(made as usize)
}

fn rename(r: &mut crate::datafile::Record, name: &str) {
    r.name = name.to_string();
    r.name_len_raw = (r.name_len_raw & 0xFF00_0000) | name.len() as u32;
}

/// Copy into `to` every record of the places `from` (no entities) that the records of `mesh` name, and what those
/// name in turn, with the files they list.
fn share(from: &[Datafile], mesh: &Datafile, to: &mut Datafile) -> Result<(usize, usize), String> {
    let (mut nr, mut nf) = (0, 0);
    use std::collections::HashSet;
    let flags: Vec<(u64, u8)> = from.iter().map(|d| companion_flags(&d.prefetch)).collect::<Result<Vec<_>, _>>()?.into_iter().flatten().collect();
    let known: HashSet<u64> = from.iter().flat_map(|d| d.records[1..].iter()).filter(|r| r.class != ENTITY_CLASS).map(|r| r.id).chain(flags.iter().map(|f| f.0)).collect();
    let mut todo: Vec<u64> = mesh.records.iter().flat_map(|r| crate::modmap::named(r, &known)).collect();
    let mut seen: HashSet<u64> = HashSet::new();
    let have: HashSet<u64> = to.records.iter().map(|r| r.id).collect();
    let listed: HashSet<u64> = companion_flags(&to.prefetch)?.into_iter().map(|f| f.0).collect();
    while let Some(id) = todo.pop() {
        if !seen.insert(id) {
            continue;
        }
        if let Some(r) = from.iter().flat_map(|d| d.records[1..].iter()).find(|r| r.id == id && r.class != ENTITY_CLASS) {
            todo.extend(crate::modmap::named(r, &known));
            if !have.contains(&id) {
                to.records.push(r.clone());
                nr += 1;
            }
        } else if let Some(f) = flags.iter().find(|f| f.0 == id) {
            if !listed.contains(&id) {
                add_companion(&mut to.prefetch, id, f.1)?;
                nf += 1;
            }
        }
    }
    Ok((nr, nf))
}

/// `ProxyTextures` (crc32 "ProxyTextures"), one record in the top place: small pictures the ground shows from far
/// away, one for each texture, keyed by the low 32 bits of the texture's id (`COZ_Terrain_000_28_Mask_Map` 0x2B20B30100
/// has one keyed 0x20B30100). Read 2026-12-17 from Cozumel's (`examples/recdump.rs`): after the header (1, id, class)
/// a u32 count, then entries of 8 zero bytes, `ProxyTexture` (0xE9DF284A), a zero byte, the key, a format, a length,
/// that many bytes, and 12 more (sizes). A new mask without one looked dark from far away; with a copy it looks like
/// its original (in game 2026-12-17, evidence/far_look.png). The copy is not repainted: far away a painted new square
/// shows the paint it was copied from.
pub(crate) const PROXY_TEXTURES: u32 = 0x8DEE_B8AD;
/// Every entry of a `ProxyTextures` body: (key, the entry's bytes).
pub(crate) fn proxy_entries(body: &[u8]) -> Result<Vec<(u64, Vec<u8>)>, String> {
    const MARK: [u8; 4] = 0xE9DF_284Au32.to_le_bytes();
    let mut o = 0x11;
    let count = u32::from_le_bytes(body.get(0x0D..0x11).ok_or("proxy pictures too short")?.try_into().unwrap());
    let mut out = Vec::new();
    for _ in 0..count {
        if body.get(o + 8..o + 12) != Some(&MARK[..]) {
            return Err(format!("proxy pictures not understood at {o:#x}"));
        }
        let at = |k: usize| u32::from_le_bytes(body[o + k..o + k + 4].try_into().unwrap());
        let end = o + 25 + at(21) as usize + 12;
        if end > body.len() {
            return Err("proxy pictures too short".into());
        }
        out.push((u64::from_le_bytes(body[o + 13..o + 21].try_into().unwrap()), body[o..end].to_vec()));
        o = end;
    }
    Ok(out)
}
/// Adds an entry (from `proxy_entries`, maybe of another map) under a new key.
/// The key is the texture's whole id (8 bytes; a copy made by `proxy_copy` keeps its original's upper half).
pub(crate) fn proxy_add(body: &mut Vec<u8>, entry: &[u8], key: u64) -> Result<(), String> {
    let count = u32::from_le_bytes(body.get(0x0D..0x11).ok_or("proxy pictures too short")?.try_into().unwrap());
    let mut e = entry.to_vec();
    e[13..21].copy_from_slice(&key.to_le_bytes());
    body.extend_from_slice(&e);
    body[0x0D..0x11].copy_from_slice(&(count + 1).to_le_bytes());
    Ok(())
}
fn proxy_copy(body: &mut Vec<u8>, old: u32, new: u32) -> Result<bool, String> {
    const MARK: [u8; 4] = 0xE9DF_284Au32.to_le_bytes();
    let mut o = 0x11;
    let count = u32::from_le_bytes(body.get(0x0D..0x11).ok_or("proxy pictures too short")?.try_into().unwrap());
    for _ in 0..count {
        if body.get(o + 8..o + 12) != Some(&MARK[..]) {
            return Err(format!("proxy pictures not understood at {o:#x}"));
        }
        let at = |k: usize| u32::from_le_bytes(body[o + k..o + k + 4].try_into().unwrap());
        let (key, len) = (at(13), at(21) as usize);
        let end = o + 25 + len + 12;
        if end > body.len() {
            return Err("proxy pictures too short".into());
        }
        if key == old {
            let mut e = body[o..end].to_vec();
            e[13..17].copy_from_slice(&new.to_le_bytes());
            body.extend_from_slice(&e);
            body[0x0D..0x11].copy_from_slice(&(count + 1).to_le_bytes());
            return Ok(true);
        }
        o = end;
    }
    if o != body.len() {
        return Err(format!("proxy pictures: {} bytes left over", body.len() - o));
    }
    Ok(false)
}

