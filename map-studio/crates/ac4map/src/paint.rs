//! What the ground is made of. Every 64 m square of a map's ground has a material with four layers (normal, diffuse and
//! specular texture each, and how often they repeat) and a mask of its own that mixes them: 256 x 256 pixels of four
//! bytes, one per layer, that add up to 255 in every pixel (Cozumel, `work/ter/mats.py`).

use std::collections::{BTreeMap, BTreeSet};

use serde::{Deserialize, Serialize};

use crate::datafile::Datafile;
use crate::modmap::{add_companion, companion_flags, TEXTURE_MAP};
use crate::ground::{position, tile_size};
use crate::terrain::TERRAIN_CHUNK_MESH;

const MATERIAL: u32 = 0x85C8_17C3;
/// The ground material's size, and where it names its textures: normal, diffuse and specular of each layer.
const SIZE: usize = 1061;
const LAYERS: [[usize; 3]; 4] = [[0xBD, 0x202, 0x419], [0xFE, 0x243, 0x3D8], [0x13F, 0x298, 0x397], [0x180, 0x2D9, 0x356]];
/// Repeats per metre of each layer (0.35 for dirt, 0.15 for moss, whichever slot they are in).
const SCALES: [usize; 4] = [0x25F, 0x31D, 0x309, 0x2F5];
const MASK: usize = 0x1C1;
/// A named texture is the id of its set, two bytes and its own id.
const BEFORE: usize = 10;
/// Pixels of a mask, and where they start.
const WIDE: usize = 256;
const PIXELS: usize = 0x9E;
const MIPS: usize = 349_524;
/// Which byte of a pixel belongs to each layer: the first layer's comes last (seen in the game, runs gf and gg).
const BYTE: [usize; 4] = [3, 0, 1, 2];
/// Metres a mask covers.
const SQUARE: f32 = 64.0;
/// In a tile, from its end: the id of its material.
const TILE_MATERIAL: usize = 122 - 0x1F;

/// What the brush can paint: our word, the diffuse texture's name, its id in the game's files.
pub const KINDS: [(&str, &str, u64); 8] = [
    ("dirt", "SEL_SoilMudPebble", 0x5_37DA_997B),
    ("mud", "GEN_Mud", 0x6_7EB9_A8C2),
    ("moss", "SEL_Jungle_MossPlant", 0x5_37DA_997D),
    ("rock", "GEN_RockJaggedGrass", 0x5_37DA_9B1D),
    ("leaves", "GEN_DeadLeaves", 0x7_3B59_7D71),
    ("sand", "GEN_BeachSandFlat", 0x4_609A_6CA6),
    ("roughsand", "GEN_BeachSandDirty", 0x5_16D9_AA8E),
    ("wetsand", "SEL_BeachSandWet", 0x5_37DA_99C9),
];

/// One touch of the paint brush.
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize)]
pub struct Dab {
    pub x: f32,
    pub y: f32,
    pub radius: f32,
    /// How much of it lands in the middle; it fades out to the rim.
    pub strength: f32,
    pub kind: String,
}

#[derive(Clone)]
struct Layer {
    textures: [[u8; 18]; 3],
    scale: [u8; 4],
}

fn id(b: &[u8], o: usize) -> u64 {
    b.get(o..o + 8).map_or(0, |b| u64::from_le_bytes(b.try_into().unwrap()))
}

fn layer(m: &[u8], k: usize) -> Layer {
    Layer { textures: LAYERS[k].map(|o| m[o - BEFORE..o + 8].try_into().unwrap()), scale: m[SCALES[k]..SCALES[k] + 4].try_into().unwrap() }
}

/// What a mask square of the ground is made of: its material and mask, and the kind of each layer.
pub struct Square {
    material: u64,
    mask: u64,
    kinds: [usize; 4],
}

/// Whether painting needs to see this texture: a mask of a ground, or a picture that tells what a layer is.
pub fn needs(name: &str) -> bool {
    name.contains("_Terrain_") && name.contains("_Mask_Map") || KINDS.iter().any(|k| name.strip_prefix(k.1).is_some_and(|r| r.starts_with("_DiffuseMap")))
}

type Squares = BTreeMap<(i32, i32), Square>;

fn read(files: &[Datafile]) -> Result<(Squares, BTreeMap<usize, Layer>), String> {
    let mut names: BTreeMap<u64, &str> = BTreeMap::new();
    let (mut at, mut materials) = (BTreeMap::new(), BTreeMap::new());
    for r in files.iter().flat_map(|f| &f.records) {
        if r.class == TEXTURE_MAP {
            names.insert(r.id, &r.name);
        } else if r.class == MATERIAL && r.body.len() == SIZE {
            materials.insert(r.id, &r.body);
        } else if r.class == crate::entity::ENTITY_CLASS && tile_size(&r.name) == Some(32.0) {
            at.insert(&r.name, position(&r.body)?);
        }
    }
    let kind = |m: &[u8], k: usize| {
        let i = id(m, LAYERS[k][1]);
        KINDS.iter().position(|(_, name, own)| *own == i && i != 0 || names.get(&i).is_some_and(|n| n.strip_prefix(name).is_some_and(|r| r.starts_with("_DiffuseMap"))))
    };
    let (mut squares, mut layers) = (Squares::new(), BTreeMap::new());
    for r in files.iter().flat_map(|f| &f.records).filter(|r| r.class == TERRAIN_CHUNK_MESH && tile_size(&r.name) == Some(32.0)) {
        let material = id(&r.body, r.body.len().saturating_sub(TILE_MATERIAL));
        let (Some(p), Some(m)) = (at.get(&r.name), materials.get(&material)) else { continue };
        let mut kinds = [0; 4];
        for (k, q) in kinds.iter_mut().enumerate() {
            *q = kind(m, k).ok_or_else(|| format!("{}: ground layer {:x} not known", r.name, id(m, LAYERS[k][1])))?;
            layers.entry(*q).or_insert_with(|| layer(m, k));
        }
        squares.insert(((p[0] / SQUARE).floor() as i32, (p[1] / SQUARE).floor() as i32), Square { material, mask: id(m, MASK), kinds });
    }
    Ok((squares, layers))
}

/// The layers of the ground at a place and the bytes that mix them, for looking into a file.
pub fn at(files: &[Datafile], x: f32, y: f32) -> Result<String, String> {
    let (squares, _) = read(files)?;
    let s = ((x / SQUARE).floor(), (y / SQUARE).floor());
    let q = squares.get(&(s.0 as i32, s.1 as i32)).ok_or("no ground there")?;
    let m = files.iter().flat_map(|f| &f.records).find(|r| r.id == q.mask).ok_or("no mask")?;
    let i = |v: f32, s: f32| ((v / SQUARE - s) * WIDE as f32) as usize;
    let o = PIXELS + 4 * (i(y, s.1) * WIDE + i(x, s.0));
    Ok(format!("{:?} {:?}, mask {}", q.kinds.map(|k| KINDS[k].0), &m.body[o..o + 4], m.name))
}

/// How much of each kind the ground has, at `per` pixels a metre (4 or fewer) from the corner at `low`: a byte a kind.
pub fn weights(files: &[Datafile], low: (i32, i32), size: (usize, usize), per: usize) -> Result<Vec<u8>, String> {
    let (squares, _) = read(files)?;
    let mut o = vec![0u8; size.0 * size.1 * KINDS.len()];
    let step = WIDE / SQUARE as usize / per;
    for (&(sx, sy), q) in &squares {
        let Some(m) = files.iter().flat_map(|f| &f.records).find(|r| r.id == q.mask) else { continue };
        for y in 0..SQUARE as usize * per {
            for x in 0..SQUARE as usize * per {
                let at = ((sx * SQUARE as i32 - low.0) * per as i32 + x as i32, (sy * SQUARE as i32 - low.1) * per as i32 + y as i32);
                if at.0 < 0 || at.1 < 0 || at.0 as usize >= size.0 || at.1 as usize >= size.1 {
                    continue;
                }
                let (p, w) = (PIXELS + 4 * (y * step * WIDE + x * step), (at.1 as usize * size.0 + at.0 as usize) * KINDS.len());
                for (k, b) in q.kinds.iter().zip(BYTE) {
                    o[w + k] = o[w + k].saturating_add(m.body[p + b]);
                }
            }
        }
    }
    Ok(o)
}

/// Paint the ground of a map. Returns how many 64 m squares changed.
pub fn paint(files: &mut [Datafile], dabs: &[Dab]) -> Result<usize, String> {
    if dabs.is_empty() {
        return Ok(0);
    }
    let (squares, layers) = read(files)?;
    let kinds = dabs.iter().map(|d| KINDS.iter().position(|k| k.0 == d.kind).ok_or_else(|| format!("no ground called {}", d.kind))).collect::<Result<Vec<_>, _>>()?;
    if let Some(d) = dabs.iter().find(|d| ![d.x, d.y, d.radius, d.strength].iter().all(|v| v.is_finite()) || d.radius <= 0.0) {
        return Err(format!("a paint stroke at {}, {} can't be used", d.x, d.y));
    }
    let mut new: BTreeMap<u64, Vec<u8>> = BTreeMap::new();
    let mut done = 0;
    for (&(sx, sy), sq) in &squares {
        let low = [sx as f32 * SQUARE, sy as f32 * SQUARE];
        let near: Vec<(&Dab, usize)> = dabs.iter().zip(kinds.iter().copied()).filter(|(d, _)| d.x + d.radius >= low[0] && d.x - d.radius <= low[0] + SQUARE && d.y + d.radius >= low[1] && d.y - d.radius <= low[1] + SQUARE).collect();
        if near.is_empty() {
            continue;
        }
        let find = |id: u64| files.iter().flat_map(|f| &f.records).find(|r| r.id == id).map(|r| r.body.clone());
        let mut mask = find(sq.mask).ok_or("the paint of this ground is missing")?;
        let mut material = find(sq.material).unwrap();
        if mask.len() != PIXELS + MIPS || mask[PIXELS - 4..PIXELS] != (MIPS as u32).to_le_bytes() {
            return Err("the paint of this ground is not understood".into());
        }
        let mut all = vec![[0f32; KINDS.len()]; WIDE * WIDE];
        for (w, p) in all.iter_mut().zip(mask[PIXELS..].chunks(4)) {
            for (k, &o) in sq.kinds.iter().zip(&BYTE) {
                w[*k] += p[o] as f32;
            }
        }
        let painted: BTreeSet<usize> = near.iter().map(|n| n.1).collect();
        for (d, kind) in near {
            let span = |c: f32, low: f32| {
                let i = |v: f32| ((v - low) / SQUARE * WIDE as f32).clamp(0.0, WIDE as f32) as usize;
                i(c - d.radius)..i(c + d.radius + 0.25)
            };
            for y in span(d.y, low[1]) {
                for x in span(d.x, low[0]) {
                    let m = |i: usize, low: f32| low + (i as f32 + 0.5) * SQUARE / WIDE as f32;
                    let far = (m(x, low[0]) - d.x).hypot(m(y, low[1]) - d.y) / d.radius;
                    let s = (2.0 * (1.0 - far)).clamp(0.0, 1.0);
                    let by = s * s * (3.0 - 2.0 * s) * d.strength.clamp(0.0, 1.0);
                    let w = &mut all[y * WIDE + x];
                    w.iter_mut().for_each(|v| *v *= 1.0 - by);
                    w[kind] += 255.0 * by;
                }
            }
        }
        // A square shows four kinds: what was painted here, then what it has most of. The ones it had keep their place.
        let mut much: Vec<(f32, usize)> = (0..KINDS.len()).map(|k| (all.iter().map(|w| w[k]).sum(), k)).filter(|m| m.0 > 0.0).collect();
        much.sort_by(|a, b| painted.contains(&b.1).cmp(&painted.contains(&a.1)).then(b.0.total_cmp(&a.0)));
        let keep: Vec<usize> = much.iter().take(4).map(|m| m.1).collect();
        let mut slots = [None; 4];
        for (s, k) in slots.iter_mut().zip(sq.kinds) {
            *s = Some(k).filter(|k| keep.contains(k));
        }
        let seen: BTreeSet<usize> = slots.iter().flatten().copied().collect();
        for k in keep.iter().filter(|k| !seen.contains(k)) {
            let s = slots.iter().position(|s| s.is_none()).or_else(|| (1..4).find(|&i| slots[..i].contains(&slots[i]))).unwrap();
            slots[s] = Some(*k);
            let l = layers.get(k).ok_or_else(|| format!("this map has no {} to paint with", KINDS[*k].0))?;
            for (o, t) in LAYERS[s].iter().zip(&l.textures) {
                material[o - BEFORE..o + 8].copy_from_slice(t);
            }
            material[SCALES[s]..SCALES[s] + 4].copy_from_slice(&l.scale);
        }
        let mut level: Vec<[f32; 4]> = all.iter().map(|w| {
            let mut p = [0.0; 4];
            for (s, k) in slots.iter().enumerate() {
                if let Some(k) = k.filter(|k| !slots[..s].contains(&Some(*k))) {
                    p[s] = w[k];
                }
            }
            let sum: f32 = p.iter().sum();
            if sum < 1.0 { std::array::from_fn(|s| if slots[s] == Some(keep[0]) && !slots[..s].contains(&slots[s]) { 255.0 } else { 0.0 }) } else { p.map(|v| v * 255.0 / sum) }
        }).collect();
        let (mut o, mut wide) = (PIXELS, WIDE);
        loop {
            for p in &level {
                let w = whole(*p);
                (0..4).for_each(|s| mask[o + BYTE[s]] = w[s]);
                o += 4;
            }
            if wide == 1 {
                break;
            }
            let half = wide / 2;
            level = (0..half * half).map(|i| {
                let (x, y) = (i % half * 2, i / half * 2);
                std::array::from_fn(|k| [(0, 0), (1, 0), (0, 1), (1, 1)].iter().map(|d| level[(y + d.1) * wide + x + d.0][k]).sum::<f32>() / 4.0)
            }).collect();
            wide = half;
        }
        new.insert(sq.mask, mask);
        new.insert(sq.material, material);
        done += 1;
    }
    // A file lists what has to be loaded with it: textures a material did not have before come with how another file asks for them.
    let mut asked: BTreeMap<u64, u8> = BTreeMap::new();
    for f in files.iter() {
        asked.extend(companion_flags(&f.prefetch)?);
    }
    for f in files.iter_mut() {
        let have: BTreeSet<u64> = companion_flags(&f.prefetch)?.into_iter().map(|c| c.0).collect();
        let mut more = BTreeSet::new();
        for r in &mut f.records {
            let Some(b) = new.get(&r.id) else { continue };
            r.body = b.clone();
            if r.class == MATERIAL {
                more.extend(LAYERS.iter().flatten().flat_map(|&o| [id(b, o - BEFORE), id(b, o)]).filter(|i| *i != 0 && !have.contains(i)));
            }
        }
        for i in more {
            if let Some(&flag) = asked.get(&i) {
                add_companion(&mut f.prefetch, i, flag)?;
            }
        }
    }
    Ok(done)
}

/// Four weights as bytes that add up to 255.
fn whole(p: [f32; 4]) -> [u8; 4] {
    let mut b = p.map(|v| v.round().clamp(0.0, 255.0) as i32);
    let most = (0..4).max_by_key(|&k| b[k]).unwrap();
    b[most] += 255 - b.iter().sum::<i32>();
    b.map(|v| v.clamp(0, 255) as u8)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::query;

    /// Every square of Cozumel's ground is made of kinds we know, its mask adds up, and paint lands where it should.
    #[test]
    fn cozumel_takes_paint() {
        let f = crate::paths::game_dir().join("DataPC_Cozumel.forge");
        let Ok(l) = query::load_entries(&f) else { return };
        let mut files: Vec<Datafile> = l.entries.iter().filter(|e| e.info.name.contains("_DataBlock") || e.info.name.contains("COZ_Terrain_000")).map(|e| Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap()).collect();
        let (squares, layers) = read(&files).unwrap();
        println!("{} squares, kinds {:?}", squares.len(), layers.keys().collect::<Vec<_>>());
        assert!(squares.len() > 25 && layers.len() == KINDS.len());
        let body = |files: &[Datafile], id| files.iter().flat_map(|f| &f.records).find(|r| r.id == id).unwrap().body.clone();
        for s in squares.values() {
            assert!(body(&files, s.mask)[PIXELS..PIXELS + WIDE * WIDE * 4].chunks(4).all(|p| (253..=257).contains(&p.iter().map(|&v| v as u32).sum::<u32>())));
        }
        let before: Vec<Vec<u8>> = squares.values().map(|s| body(&files, s.mask)).collect();
        let dab = Dab { x: 67.0, y: -20.0, radius: 5.0, strength: 1.0, kind: "wetsand".into() };
        assert_eq!(paint(&mut files, &[dab]).unwrap(), 2);
        let (after, _) = read(&files).unwrap();
        let s = &after[&(1, -1)];
        let slot = BYTE[s.kinds.iter().position(|&k| KINDS[k].0 == "wetsand").unwrap()];
        let at = |x: f32, y: f32| PIXELS + 4 * (((y + 64.0) * 4.0) as usize * WIDE + ((x - 64.0) * 4.0) as usize);
        let wet = files.iter().filter(|f| f.records.iter().any(|r| r.id == s.material)).all(|f| companion_flags(&f.prefetch).unwrap().iter().any(|c| c.0 == KINDS[7].2));
        assert!(wet, "the file does not ask for the new texture");
        let m = body(&files, s.mask);
        assert_eq!((m[at(67.0, -20.0) + slot], m[at(80.0, -20.0) + slot]), (255, 0));
        let same = after.iter().zip(&before).filter(|((_, s), b)| body(&files, s.mask) == **b).count();
        assert_eq!(same, squares.len() - 2);
    }
}
