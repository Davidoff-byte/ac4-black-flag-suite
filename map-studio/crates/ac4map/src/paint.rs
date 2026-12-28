//! What the ground is made of. Every 64 m square of a map's ground has a material with four layers (normal, diffuse and
//! specular texture each, and how often they repeat) and a mask of its own that mixes them: 256 x 256 pixels of four
//! bytes, one per layer, that add up to 255 in every pixel (Cozumel, `work/ter/mats.py`).

use std::collections::{BTreeMap, BTreeSet};

use serde::{Deserialize, Serialize};

use crate::datafile::Datafile;
use crate::modmap::{add_companion, companion_flags, TEXTURE_MAP};
use crate::ground::{position, tile_size};
use crate::terrain::TERRAIN_CHUNK_MESH;

pub(crate) const MATERIAL: u32 = 0x85C8_17C3;
/// The ground material's size, and where it names its textures: normal, diffuse and specular of each layer.
const SIZE: usize = 1061;
const LAYERS: [[usize; 3]; 4] = [[0xBD, 0x202, 0x419], [0xFE, 0x243, 0x3D8], [0x13F, 0x298, 0x397], [0x180, 0x2D9, 0x356]];
/// One number of each layer (0.35 for dirt, 0.15 for moss, whichever slot they are in). Most likely its gloss (TerrainSpecGloss0 to 3,
/// matched by count and order in the ground's shaders, 2026-12-28), not a repeat: every layer uses the same texture coordinates there.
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
pub const KINDS: [(&str, &str, u64); 19] = [
    ("dirt", "SEL_SoilMudPebble", 0x5_37DA_997B),
    ("mud", "GEN_Mud", 0x6_7EB9_A8C2),
    ("moss", "SEL_Jungle_MossPlant", 0x5_37DA_997D),
    ("rock", "GEN_RockJaggedGrass", 0x5_37DA_9B1D),
    ("leaves", "GEN_DeadLeaves", 0x7_3B59_7D71),
    ("sand", "GEN_BeachSandFlat", 0x4_609A_6CA6),
    ("roughsand", "GEN_BeachSandDirty", 0x5_16D9_AA8E),
    ("wetsand", "SEL_BeachSandWet", 0x5_37DA_99C9),
    // Principe's own ground (DataPC_Principe.forge): its layers and textures come from there (`foreign`).
    ("eroded", "PRI_SoilEroded", 0x8_5566_8367),
    ("pleaves", "PRI_DeadLeaves", 0x8_5566_8389),
    ("psand", "PRI_BeachSandDirty", 0x8_4AD3_67B9),
    ("pwetsand", "PRI_BeachSandWet", 0x8_4AD3_6797),
    // Charleston's swamp and gardens, Providencia's jungle floor
    ("swampmoss", "CHA_Swamp_MossGround_01", 0x6_9AD9_5789),
    ("moss2", "CHA_Swamp_Moss_01", 0x6_9AD9_5986),
    ("lawn", "CHA_ALL_Garden_Grass", 0x6_E859_29BA),
    ("gravel", "CHA_ALL_Garden_DirtGravel", 0x6_E859_290D),
    ("jungleleaves", "SEL_Jungle_LeaveDead", 0x5_37DA_98A7),
    // rock formations' own textures (no ground anywhere uses them: `MADE`)
    ("cliff", "NAV_RockFlatCliff", 0x5_37DA_A8E7),
    ("darkrock", "NAV_RockRoughDark", 0x6_94F8_9A06),
];
/// The kinds a map takes from another map's ground, and which map.
const FOREIGN: [(&str, &str); 11] = [
    ("eroded", "Principe"),
    ("pleaves", "Principe"),
    ("psand", "Principe"),
    ("pwetsand", "Principe"),
    ("swampmoss", "Charleston"),
    ("moss2", "Charleston"),
    ("lawn", "Charleston"),
    ("gravel", "Charleston"),
    ("jungleleaves", "ProvidenciaIsland"),
    ("cliff", "Principe"),
    ("darkrock", "Principe"),
];
/// The other map whose files hold the texture of a kind of ground (None: the island's own).
pub fn lender(texture: u64) -> Option<&'static str> {
    let k = KINDS.iter().find(|k| k.2 == texture)?;
    FOREIGN.iter().find(|f| f.0 == k.0).map(|f| f.1)
}
/// Kinds no ground layer uses, made from another kind's layer of the same map with the textures swapped:
/// (kind, its normal map, the kind whose layer and texture set it copies). The set gets an id of its own (`MADE_SET`).
const MADE: [(&str, u64, &str); 2] = [("cliff", 0x5_37DA_A8ED, "eroded"), ("darkrock", 0x6_94F8_9A0F, "eroded")];
/// A made kind's texture set: a made-up id (no file has it) that the build renames like the copied sets.
fn made_set(diffuse: u64) -> u64 {
    diffuse | 0x7E << 40
}

/// Texture files of another map that painting put into this map's ground: the build adds them to the mod forge.
pub static CARRY: std::sync::Mutex<Vec<crate::forgeout::OutEntry>> = std::sync::Mutex::new(Vec::new());
/// The `TextureSet` records (class 0xD70E6670, crc32 "TextureSet") their layers point at: the 8 bytes before each
/// texture of a layer are the id of a set in the material's own file, which holds the layer's three textures. Without
/// it in the world the copied ground showed flat and blurry, while a copy of this island's own mud (whose set the
/// world has) was sharp (in game 2026-12-18).
pub const TEXTURE_SET: u32 = 0xD70E_6670;
pub static SETS: std::sync::Mutex<Vec<crate::datafile::Record>> = std::sync::Mutex::new(Vec::new());
/// Their far-away pictures: (texture id, ProxyTextures entry of the other map).
pub static PROXIES: std::sync::Mutex<Vec<(u64, Vec<u8>)>> = std::sync::Mutex::new(Vec::new());

/// `ground-looks`: every kind's own textures as `<kind>_n.dds` (normal), `_d.dds` (diffuse) and `_s.dds` (specular, where
/// there is one), blocks and mips exactly as the game stores them. Returns a line per file.
pub fn looks(game: &std::path::Path, out: &std::path::Path) -> Result<Vec<String>, String> {
    use bf_assets::{container::Resource, texture};
    const TEXTURE: u32 = 0xA2B7_E917;
    let io = |e: std::io::Error| format!("{}: {e}", out.display());
    std::fs::create_dir_all(out).map_err(io)?;
    let mut log = vec![];
    let mut found: BTreeSet<&str> = BTreeSet::new();
    let maps: BTreeSet<&str> = KINDS.iter().map(|k| lender(k.2).unwrap_or("Cozumel")).collect();
    for m in maps {
        let f = game.join(format!("DataPC_{m}.forge"));
        let es = crate::query::load_entries(&f).map_err(|e| format!("{}: {e}", f.display()))?.entries;
        let open = |e: &crate::layout::EntryRecord| crate::query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).ok().and_then(|b| Datafile::parse(&b).ok());
        let mut want: BTreeMap<u64, &str> = KINDS.iter().filter(|k| lender(k.2).unwrap_or("Cozumel") == m).map(|k| (k.2, k.0)).collect();
        // what each kind's three textures are: a made kind names them itself, any other is read from a ground material
        let mut of: Vec<(&str, [u64; 3])> = vec![];
        for (k, normal, _) in MADE {
            let d = KINDS.iter().find(|x| x.0 == k).map(|x| x.2).unwrap_or(0);
            if want.remove(&d).is_some() {
                of.push((k, [normal, d, 0]));
            }
        }
        let chunk = |e: &&crate::layout::EntryRecord| e.info.name.contains("_Terrain_") && e.info.name.contains("_Chunk_");
        let cell = |e: &&crate::layout::EntryRecord| e.info.type_hash == crate::modmap::GRID_CELL_DATA_BLOCK;
        for e in es.iter().filter(chunk).chain(es.iter().filter(cell)) {
            if want.is_empty() {
                break;
            }
            let Some(d) = open(e) else { continue };
            for r in d.records.iter().filter(|r| r.class == MATERIAL && r.body.len() == SIZE) {
                for l in &LAYERS {
                    if let Some(k) = want.remove(&id(&r.body, l[1])) {
                        of.push((k, l.map(|o| id(&r.body, o))));
                    }
                }
            }
        }
        if let Some(k) = want.values().next() {
            return Err(format!("{m} has no ground of {k}"));
        }
        // a texture is a file of its own, or one of the records of the island's shared file
        let shared = if m == "Cozumel" { es.iter().find(|e| e.file_id == crate::newmap::COZUMEL.fakes).and_then(open) } else { None };
        for (k, ids) in of {
            for (what, t) in ["n", "d", "s"].iter().zip(ids).filter(|t| t.1 != 0) {
                let file = es.iter().find(|e| e.file_id == t && e.info.type_hash == TEXTURE).and_then(open);
                let r = file.iter().chain(shared.iter()).flat_map(|d| &d.records).find(|r| r.id == t && r.class == TEXTURE).ok_or_else(|| format!("{m}: no texture {t:#x} ({k})"))?;
                let x = texture::decode_texture(&Resource { id: r.id, class: r.class, name: r.name.clone(), body: r.body.clone() }).map_err(|e| format!("{}: {e}", r.name))?;
                std::fs::write(out.join(format!("{k}_{what}.dds")), texture::to_dds(&x)).map_err(io)?;
                log.push(format!("{k}_{what}.dds {}x{} {:?}{} {} mips {}", x.width, x.height, x.format, if x.srgb() { " sRGB" } else { "" }, x.mips.len(), r.name));
            }
            found.insert(k);
        }
    }
    if found.len() != KINDS.len() {
        return Err(format!("{} of {} kinds found", found.len(), KINDS.len()));
    }
    log.sort();
    Ok(log)
}

/// A foreign kind's layer (from a ground material of its map), how that map lists its textures, and the textures' files.
fn foreign(asked_for: &BTreeSet<usize>) -> Result<(BTreeMap<usize, Layer>, BTreeMap<u64, u8>, BTreeMap<u64, crate::forgeout::OutEntry>), String> {
    let (mut layers, mut flags, mut files) = (BTreeMap::new(), BTreeMap::new(), BTreeMap::new());
    let kind = |w: &str| KINDS.iter().position(|k| k.0 == w).unwrap();
    let mut kinds = asked_for.clone();
    kinds.extend(MADE.iter().filter(|m| asked_for.contains(&kind(m.0))).map(|m| kind(m.2)));
    let kinds = &kinds;
    let maps: BTreeSet<&str> = FOREIGN.iter().filter(|f| kinds.iter().any(|&k| KINDS[k].0 == f.0)).map(|f| f.1).collect();
    for m in maps {
        let f = crate::paths::game_dir().join(format!("DataPC_{m}.forge"));
        let es = crate::query::load_entries(&f).map_err(|e| e.to_string())?.entries;
        let by: BTreeMap<u64, &crate::layout::EntryRecord> = es.iter().map(|e| (e.file_id, e)).collect();
        let want: Vec<usize> = kinds.iter().copied().filter(|&k| FOREIGN.iter().any(|f| f.1 == m && f.0 == KINDS[k].0) && !MADE.iter().any(|x| x.0 == KINDS[k].0)).collect();
        let mut elsewhere: BTreeSet<u64> = BTreeSet::new();
        for e in es.iter().filter(|e| e.info.name.contains("_Terrain_") && e.info.name.contains("_Chunk_")) {
            if want.iter().all(|k| layers.contains_key(k)) {
                break;
            }
            let Ok(raw) = crate::query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue };
            let Ok(d) = Datafile::parse(&raw) else { continue };
            let asked: BTreeMap<u64, u8> = companion_flags(&d.prefetch)?.into_iter().collect();
            for r in d.records.iter().filter(|r| r.class == MATERIAL && r.body.len() == SIZE) {
                for s in 0..4 {
                    let Some(&k) = want.iter().find(|&&k| id(&r.body, LAYERS[s][1]) == KINDS[k].2) else { continue };
                    if layers.contains_key(&k) {
                        continue;
                    }
                    let l = layer(&r.body, s);
                    let set = id(&r.body, LAYERS[s][1] - BEFORE);
                    // (a set kept in another file of its map is looked for below)
                    if let Some(sr) = d.records.iter().find(|x| x.id == set && x.class == TEXTURE_SET) {
                        SETS.lock().map_err(|_| "paint: lock")?.push(sr.clone());
                    } else {
                        elsewhere.insert(set);
                    }
                    for &o in &LAYERS[s] {
                        let t = id(&r.body, o);
                        if t == 0 {
                            continue;
                        }
                        // a file that does not list it itself: 2, as every ground texture is listed (2026-12-18, Cozumel and Principe)
                        let flag = asked.get(&t).copied().unwrap_or(2);
                        flags.insert(t, flag);
                        let te = by.get(&t).ok_or_else(|| format!("{m}: no texture file {t:#x}"))?;
                        let stored = crate::query::read_entry_bytes(&f, te.offset, te.size_on_disk as u32).map_err(|e| e.to_string())?;
                        files.insert(t, crate::forgeout::OutEntry { file_id: t, type_hash: te.info.type_hash, name: te.info.name.clone(), stored });
                    }
                    layers.insert(k, l);
                }
            }
        }
        if let Some(k) = want.iter().find(|k| !layers.contains_key(k)) {
            return Err(format!("{m} has no ground of {}", KINDS[*k].0));
        }
        if !elsewhere.is_empty() {
            let mut sets = SETS.lock().map_err(|_| "paint: lock")?;
            for e in es.iter().filter(|e| e.info.name.contains("_Terrain_") || e.info.type_hash == crate::modmap::GRID_CELL_DATA_BLOCK) {
                if elsewhere.is_empty() {
                    break;
                }
                let Ok(raw) = crate::query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue };
                let Ok(d) = Datafile::parse(&raw) else { continue };
                for r in &d.records {
                    if r.class == TEXTURE_SET && elsewhere.remove(&r.id) {
                        sets.push(r.clone());
                    }
                }
            }
            if let Some(s) = elsewhere.first() {
                return Err(format!("{m}: no texture set {s:#x} for its ground"));
            }
        }
        // the made kinds of this map: the template's layer and set, with its textures swapped for theirs
        for &(w, normal, from) in MADE.iter().filter(|x| kinds.contains(&kind(x.0)) && FOREIGN.iter().any(|f| f.0 == x.0 && f.1 == m)) {
            let (k, diffuse) = (kind(w), KINDS[kind(w)].2);
            let t = layers.get(&kind(from)).ok_or_else(|| format!("{m}: no {from} to make {w} from"))?;
            let tid = |i: usize| u64::from_le_bytes(t.textures[i][10..18].try_into().unwrap());
            let (tset, tnormal, tdiffuse, tspec) = (u64::from_le_bytes(t.textures[1][..8].try_into().unwrap()), tid(0), tid(1), tid(2));
            if tspec != 0 {
                return Err(format!("{m}: {from} has a specular map, {w} has none"));
            }
            let set = made_set(diffuse);
            let mut l = Layer { textures: t.textures, scale: t.scale };
            for (i, new) in [(0, normal), (1, diffuse)] {
                l.textures[i][10..18].copy_from_slice(&new.to_le_bytes());
            }
            for r in l.textures.iter_mut() {
                r[..8].copy_from_slice(&set.to_le_bytes());
            }
            let mut sets = SETS.lock().map_err(|_| "paint: lock")?;
            let mut sr = sets.iter().find(|r| r.id == tset).cloned().ok_or_else(|| format!("{m}: no texture set for {from}"))?;
            sr.id = set;
            sr.body[1..9].copy_from_slice(&set.to_le_bytes());
            crate::datafile::replace_u64(&mut sr.body, tnormal, normal);
            crate::datafile::replace_u64(&mut sr.body, tdiffuse, diffuse);
            sets.push(sr);
            for tex in [normal, diffuse] {
                let te = by.get(&tex).ok_or_else(|| format!("{m}: no texture file {tex:#x}"))?;
                let stored = crate::query::read_entry_bytes(&f, te.offset, te.size_on_disk as u32).map_err(|e| e.to_string())?;
                files.insert(tex, crate::forgeout::OutEntry { file_id: tex, type_hash: te.info.type_hash, name: te.info.name.clone(), stored });
                flags.insert(tex, 2);
            }
            layers.insert(k, l);
        }
        // their far-away pictures (keyed by the id), from the map's ProxyTextures
        let keys: BTreeSet<u64> = files.keys().copied().collect();
        let mut px = PROXIES.lock().map_err(|_| "paint: lock")?;
        'cells: for e in es.iter().filter(|e| e.info.type_hash == crate::modmap::GRID_CELL_DATA_BLOCK && e.info.name.starts_with("Cell")) {
            let Ok(raw) = crate::query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue };
            let Ok(d) = Datafile::parse(&raw) else { continue };
            for r in d.records.iter().filter(|r| r.class == crate::tiles::PROXY_TEXTURES) {
                for (k, entry) in crate::tiles::proxy_entries(&r.body)? {
                    if keys.contains(&k) {
                        px.push((k, entry));
                    }
                }
                break 'cells;
            }
        }
    }
    Ok((layers, flags, files))
}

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

/// For the in-game editor's live paint: each 64 m square's material and mask ids and the kind of each of its four layers
/// ("square SX SY MATERIAL MASK k0 k1 k2 k3", kinds as our words), and the layer textures of every kind seen
/// ("layer KIND NORMAL DIFFUSE SPECULAR SCALE", ids as the material names them).
pub fn live_squares(files: &[Datafile]) -> String {
    use std::fmt::Write;
    let mut out = String::new();
    let Ok((squares, layers)) = read(files) else { return out };
    for ((sx, sy), q) in &squares {
        let _ = writeln!(out, "square {sx} {sy} {:X} {:X} {}", q.material, q.mask, q.kinds.map(|k| KINDS[k].0).join(" "));
    }
    for (k, l) in &layers {
        let t = |i: usize| u64::from_le_bytes(l.textures[i][BEFORE..BEFORE + 8].try_into().unwrap());
        let _ = writeln!(out, "layer {} {:X} {:X} {:X} {}", KINDS[*k].0, t(0), t(1), t(2), f32::from_le_bytes(l.scale));
    }
    out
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
    let (squares, mut layers) = read(files)?;
    let used: BTreeSet<usize> = dabs.iter().filter_map(|d| KINDS.iter().position(|k| k.0 == d.kind)).filter(|k| !layers.contains_key(k)).collect();
    let (far_layers, far_flags, mut far_files) = if used.is_empty() { Default::default() } else { foreign(&used)? };
    layers.extend(far_layers);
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
        // A square shows four kinds. The first four painted on it stay and a fifth is left out, as the in-game editor shows it
        // (overlay.cpp LpApply); a kind painted over almost wholly (under 1%) makes room.
        let mut painted: Vec<usize> = Vec::new();
        for (d, kind) in near {
            let off = |c: f32, low: f32| c.clamp(low, low + SQUARE) - c;
            if off(d.x, low[0]).hypot(off(d.y, low[1])) >= d.radius * 0.95 {
                continue; // only its faint rim reaches this square
            }
            if !painted.contains(&kind) {
                if painted.len() == 4 {
                    let much = |k: usize| all.iter().map(|w| w[k] as f64).sum::<f64>();
                    let (i, least) = painted.iter().map(|&k| much(k)).enumerate().min_by(|a, b| a.1.total_cmp(&b.1)).unwrap();
                    if least >= 0.01 * 255.0 * (WIDE * WIDE) as f64 {
                        continue;
                    }
                    painted.remove(i);
                }
                painted.push(kind);
            }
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
        if keep.is_empty() {
            continue;
        }
        if std::env::var("AC4MAP_PAINTDEBUG").is_ok() && painted.iter().any(|k| *k >= 8) {
            eprintln!("square {sx},{sy}: painted {:?} keep {:?} much {:?}", painted.iter().map(|k| KINDS[*k].0).collect::<Vec<_>>(), keep.iter().map(|k| KINDS[*k].0).collect::<Vec<_>>(), much.iter().map(|m| (KINDS[m.1].0, m.0 as u32)).collect::<Vec<_>>());
        }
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
    let mut asked: BTreeMap<u64, u8> = far_flags;
    for f in files.iter() {
        asked.extend(companion_flags(&f.prefetch)?);
    }
    let mut listed: BTreeSet<u64> = BTreeSet::new();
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
                listed.insert(i);
            }
        }
    }
    // The other map's textures a material now names go into the mod forge with it (the own map's forge has none of them).
    let mut carry = CARRY.lock().map_err(|_| "paint: lock")?;
    carry.extend(listed.iter().filter_map(|i| far_files.remove(i)));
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
        assert!(squares.len() > 25 && layers.len() == KINDS.len() - FOREIGN.len());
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
