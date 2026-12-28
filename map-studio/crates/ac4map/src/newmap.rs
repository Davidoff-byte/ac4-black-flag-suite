//! A map of its own: a small world of the game under another world's name, with its places emptied.
//!
//! The game's bootstrap still lists test worlds that never shipped. A forge that brings the world record of such a name
//! needs no change to any shared file. How to get there: one `FastTravelEntry` in the map's own content pack.

use std::collections::{BTreeMap, BTreeSet, HashSet};
use std::path::Path;

use serde::{Deserialize, Serialize};

use crate::datafile::{replace_u64, Datafile};
use crate::entity::ENTITY_CLASS;
use crate::forgeout::OutEntry;
use crate::ids;
use crate::mission::Sky;
use crate::modmap::{add_companion, carry, companion_flags, drop_refs, named, remove_companion, BOUNDING_VOLUME, GRID_CELL_DATA_BLOCK, TEXTURE_MAP};
use crate::terrain::TERRAIN_CHUNK_MESH;
use crate::{query, quest};

pub const WORLD: u32 = 0xFBB6_3E47;
const NAV_MESH: u32 = 0x0B4C_E0E0;
/// Mesh, its list of detail levels, and its collision.
const MESHES: [u32; 3] = [0x415D_9568, 0x51DC_6B80, 0xB22B_3E61];
/// `COZ_spawn`, in Cozumel's world file.
const COZ_SPAWN: u64 = 0x6_B393_15CE;
/// Material, its texture set, texture, material template.
const LOOKS: [u32; 4] = [0x85C8_17C3, 0xD70E_6670, TEXTURE_MAP, 0xBCFB_3C7A];
const FAST_TRAVEL_ADDON: u64 = 0xB_8853_8C65;
const FAST_TRAVEL_ENTRY: u32 = 0x9FF4_770F;

/// What a map of its own starts from.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Land {
    /// Open water, nothing else.
    Sea,
    /// The base map's bare ground.
    Island,
}

/// Edits that make a map of their own instead of changing the base map.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct OwnMap {
    pub land: Land,
    /// Where the player arrives.
    pub start: [f32; 3],
    /// Which way the player faces, in degrees.
    #[serde(default)]
    pub turn: f32,
    /// The weather it always has, the hour on arrival, the waves. Without: the game's own changing weather.
    #[serde(default, skip_serializing_if = "Sky::is_empty")]
    pub sky: Sky,
    /// Land the map's own pieces make, as circles `[x, y, radius]`: ships steer around them and the Jackdaw moors off them.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub shores: Vec<[f32; 3]>,
    /// The map's name on the map screen. Without: the mod's name, words split at capitals.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub title: Option<String>,
}

/// `GEN_Default_Season`, the list of weathers every world uses.
const SEASON: u64 = 0x3_6832_40DA;

/// Worlds the game lists but does not ship: name and id, from the bootstrap record.
pub const FREE_WORLDS: &[(&str, u64)] = &[("AI_Integration", 0x608B_0FF8)];

/// The world a blank map is cut from.
pub struct Base {
    /// File name of its forge.
    pub forge: &'static str,
    world: u64,
    /// File of the far-away stand-ins for buildings.
    pub(crate) fakes: u64,
    /// The start point: its entity, its portal, the retail fast travel entry that leads there.
    spawn: (u64, u64, u64),
}
pub const COZUMEL: Base = Base { forge: "DataPC_Cozumel.forge", world: 0x6_B393_15CB, fakes: 0x8_FAE9_8411, spawn: (0x9_8055_F660, 0x8_0460_2B42, 0x9_8055_F666) };

/// A stand-in with one empty part: size, and where its part count stands.
const EMPTY_FAKE: usize = 255;
const PART_COUNT: usize = 14 + 64;

/// Small records in the places that the world's layers are drawn with: where people and animals may appear, which
/// sounds play. The world's map of a layer stays, so these must too: nobody appears where the one of the place is
/// missing (read in the running game, 2026-12-16: the guard's request waited for `NoCrowd_Mission`).
const REGIONS: [u32; 2] = [0x5B8B_9990, 0xF02F_BD93];

type Entry = crate::layout::EntryRecord;

/// The base map's bare ground and the grass on it.
pub fn ground(name: &str) -> bool {
    name.starts_with("COZ_Terrain")
}

/// What stays of the place that covers the whole map: sea, sky, weather. The rest is land, far and near, and the old
/// island's invisible walls (`COZ_OOB`, "area not available" in the middle of a lagoon in game 2026-12-16).
fn stays(name: &str) -> bool {
    !["CAR_", "COZ_CAR_", "COZ_Terrain", "NAV_", "COZ_N", "COZ_Jungle_ShadowCaster", "COZ_Reflection_Proxy", "COZ_OOB"].iter().any(|p| name.starts_with(p))
}

fn open(forge: &Path, e: &Entry) -> Result<Datafile, String> {
    Datafile::parse(&query::read_entry_bytes(forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)
}

fn is_place(e: &Entry) -> bool {
    e.info.type_hash == GRID_CELL_DATA_BLOCK && e.info.name.starts_with("Cell")
}

/// Every place of the base map, emptied.
pub(crate) fn places<'a>(forge: &Path, entries: &'a [Entry], land: Land) -> Result<BTreeMap<String, (&'a Entry, Datafile)>, String> {
    let top = entries.iter().filter(|e| is_place(e)).map(|e| e.info.name.as_str()).max().ok_or("this map has no places")?;
    let mut out = BTreeMap::new();
    for e in entries.iter().filter(|e| is_place(e)) {
        let mut d = open(forge, e)?;
        let root = e.info.name == top;
        let keep = |r: &crate::datafile::Record| match r.class {
            ENTITY_CLASS => root && stays(&r.name) || land == Land::Island && ground(&r.name),
            NAV_MESH => land == Land::Island,
            c if REGIONS.contains(&c) => true,
            _ => root,
        };
        let body = &d.records[0].body;
        let n = u32::from_le_bytes(body[13..17].try_into().unwrap()) as usize;
        let listed: Vec<u64> = (0..n).filter_map(|i| body.get(19 + 10 * i..27 + 10 * i)).map(|x| u64::from_le_bytes(x.try_into().unwrap())).collect();
        // The big place also lists objects that live in the world record, and the map does not start without those.
        let gone: HashSet<u64> = listed.into_iter().filter(|id| d.records[1..].iter().find(|r| r.id == *id).map_or(!root, |r| !keep(r))).collect();
        drop_refs(&mut d.records[0], &gone)?;
        if root {
            d.records.retain(|r| !gone.contains(&r.id));
        } else {
            only_used(&mut d, &keep)?;
        }
        out.insert(e.info.name.clone(), (e, d));
    }
    Ok(out)
}

/// Keep the objects of a place that `keep` picks, with the shared records and files they name.
fn only_used(d: &mut Datafile, keep: &dyn Fn(&crate::datafile::Record) -> bool) -> Result<(), String> {
    let files = companion_flags(&d.prefetch)?;
    let known: HashSet<u64> = d.records[1..].iter().filter(|r| r.class != ENTITY_CLASS).map(|r| r.id).chain(files.iter().map(|f| f.0)).collect();
    let mut used: HashSet<u64> = d.records[1..].iter().filter(|r| keep(r)).map(|r| r.id).collect();
    let mut todo: Vec<u64> = used.iter().copied().collect();
    while let Some(id) = todo.pop() {
        if let Some(r) = d.find(id) {
            todo.extend(named(r, &known).into_iter().filter(|x| used.insert(*x)));
        }
    }
    let root = d.records[0].id;
    d.records.retain(|r| r.id == root || used.contains(&r.id));
    for (id, _) in files {
        if !used.contains(&id) {
            remove_companion(&mut d.prefetch, id)?;
        }
    }
    if d.records.len() == 1 {
        d.prefetch = 0u32.to_le_bytes().to_vec();
    }
    Ok(())
}

/// The base map's file of far-away stand-ins, with nothing standing in it. The world does not start without one.
fn no_fakes(mut f: Datafile) -> Result<Datafile, String> {
    // The shared materials stay: the ground names some that only this file holds, and waits for them.
    f.records.retain(|r| !MESHES.contains(&r.class));
    let empty = f.records.iter().find(|r| r.class == ENTITY_CLASS && r.body.len() == EMPTY_FAKE).ok_or("no empty stand-in")?.body.clone();
    let box_at = |b: &[u8]| b.windows(4).position(|w| w == BOUNDING_VOLUME.to_le_bytes()).map(|o| o - 8).ok_or("a stand-in without bounds");
    for r in f.records.iter_mut().filter(|r| r.class == ENTITY_CLASS && r.body.len() != EMPTY_FAKE) {
        let (from, to) = (box_at(&r.body)?, box_at(&empty)?);
        let mut n = empty.clone();
        n[..PART_COUNT].copy_from_slice(&r.body[..PART_COUNT]);
        n[PART_COUNT + 6..PART_COUNT + 14].copy_from_slice(&r.body[PART_COUNT + 6..PART_COUNT + 14]);
        n[to..to + 8].copy_from_slice(&r.body[from..from + 8]);
        r.body = n;
    }
    Ok(f)
}

/// Give every place the materials its models name and only the biggest place holds. In game (2026-12-16) a palm whose
/// bark only the biggest place held stayed grey, and the near ground did not replace the blurry far one.
/// `big`: the biggest place, of this map or (`lent`) of another one that things were taken from. This map's biggest place
/// holds its own looks already, but not another map's: things land in it too, and their walls and roofs stayed plain grey
/// (in game 2026-12-29, Havana and Kingston houses).
fn own_looks(forge: &Path, entries: &[Entry], big: &Datafile, places: &mut [(&Entry, Datafile)], lent: bool) -> Result<(), String> {
    let by_id: BTreeMap<u64, &Entry> = entries.iter().map(|e| (e.file_id, e)).collect();
    let top = (0..places.len()).max_by_key(|&i| places[i].0.info.name.clone()).ok_or("this map has no places")?;
    let shared: BTreeMap<u64, crate::datafile::Record> = big.records.iter().filter(|r| LOOKS.contains(&r.class)).map(|r| (r.id, r.clone())).collect();
    let files: BTreeMap<u64, u8> = companion_flags(&big.prefetch)?.into_iter().collect();
    // only ids that can matter below (a shared look or a listed file): the rest did nothing but fill the list
    let kf = crate::modmap::Low16::of(shared.keys().chain(files.keys()));
    let ids = |b: &[u8]| (0..b.len().saturating_sub(7)).filter(|&o| kf.may(b, o)).map(|o| u64::from_le_bytes(b[o..o + 8].try_into().unwrap())).filter(|v| *v > u32::MAX as u64 && (shared.contains_key(v) || files.contains_key(v))).collect::<Vec<_>>();
    for (i, (e, d)) in places.iter_mut().enumerate() {
        if i == top && !lent {
            continue;
        }
        let mut listed: BTreeSet<u64> = companion_flags(&d.prefetch)?.into_iter().map(|c| c.0).collect();
        let mut has: HashSet<u64> = d.records.iter().map(|r| r.id).collect();
        let mut todo: Vec<u64> = d.records.iter().filter(|r| r.class != TEXTURE_MAP).flat_map(|r| ids(&r.body)).collect();
        for f in &listed {
            if let Some(m) = by_id.get(f).filter(|m| [MESHES[0], TERRAIN_CHUNK_MESH].contains(&m.info.type_hash)) {
                let m = open(forge, m)?;
                has.extend(m.records.iter().map(|r| r.id));
                todo.extend(m.records.iter().filter(|r| r.class != TEXTURE_MAP).flat_map(|r| ids(&r.body)));
            }
        }
        while let Some(id) = todo.pop() {
            if let Some(r) = shared.get(&id).filter(|_| has.insert(id)) {
                if r.class != TEXTURE_MAP {
                    todo.extend(ids(&r.body));
                }
                d.records.push(r.clone());
            } else if let Some(&flag) = files.get(&id).filter(|_| !has.contains(&id) && by_id.get(&id).is_some_and(|f| LOOKS.contains(&f.info.type_hash)) && listed.insert(id)) {
                add_companion(&mut d.prefetch, id, flag).map_err(|x| format!("{}: {x}", e.info.name))?;
            }
        }
    }
    Ok(())
}

/// Where people, animals and ships may appear. The game keeps a mesh of the ground for it, looks up the triangle that the
/// player is on, and lets nobody appear outside the triangles near that one. The base map's has the old island's shape and
/// ends at its shore, so a map of its own gets one triangle that reaches `REACH` metres to every side of the middle.
fn everywhere(w: &mut Datafile, places: &mut [(&Entry, Datafile)]) -> Result<(), String> {
    const REACH: f32 = crate::chart::REACH as f32;
    let known = || "the layers of this map are not what I know".to_string();
    // The weather sounds' layer is a square of 512 m made of two triangles. The right angle of the first is at its low
    // corner, so four times the reach wide and moved up by one reach, that triangle alone holds the whole map.
    let sky = w.find(WEATHER_LAYER).ok_or_else(known)?.body.clone();
    let filter = crate::hashes::crc32("DataLayerFilter").to_le_bytes();
    let tail = |b: &[u8]| b.windows(4).rposition(|x| x == filter).map(|i| i - 8);
    let end = 412;
    if sky.len() != 458 || tail(&sky) != Some(438) || sky[end - 1] != 3 {
        return Err(known());
    }
    let region = places.iter().find_map(|p| p.1.find(NO_CROWD)).ok_or_else(known)?.clone();
    let mut cell = sky[25..end].to_vec();
    let grow = REACH * 8.0 / 1024.0;
    let put = |cell: &mut Vec<u8>, o: usize, f: &dyn Fn(f32) -> f32| {
        let v = f32::from_le_bytes(cell[o - 25..o - 21].try_into().unwrap());
        cell[o - 25..o - 21].copy_from_slice(&f(v).to_le_bytes());
    };
    let spot = |v: f32| v * grow + REACH;
    if cell[58 - 25..66 - 25] != 0xC_F8FD_5243u64.to_le_bytes() || cell[375 - 25..379 - 25] != (512f32 * 512.0).to_le_bytes() {
        return Err(known());
    }
    for o in [141, 145].into_iter().chain((0..4).flat_map(|i| [163 + 12 * i, 167 + 12 * i])) {
        put(&mut cell, o, &spot);
    }
    put(&mut cell, 153, &|v| v / grow);
    for o in [282, 298, 331, 347, 379, 395] {
        put(&mut cell, o, &spot);
        put(&mut cell, o + 4, &spot);
    }
    put(&mut cell, 375, &|v| v * grow * grow);
    cell[58 - 25..66 - 25].copy_from_slice(&NO_CROWD.to_le_bytes());
    let layer = w.find_mut(CROWD_LAYER).ok_or_else(known)?;
    // The crowd's own settings of a piece of ground, which the game reads without checking that they are there.
    let set = layer.body.windows(4).position(|x| x == CROWD_SETTINGS.to_le_bytes()).ok_or_else(known)?;
    let set = layer.body.get(set - 9..set + 33).filter(|s| s[13] == 0 && s[38..] == [0; 4]).ok_or_else(known)?;
    cell.pop();
    cell.extend(set);
    // What the crowd counts this cell's area as. It keeps the area it has switched on near the player under a circle of
    // 20 m (sub_1C12860) and switches off the worst first (sub_1C4B7A0); a whole map is far over, so at Edward's first
    // step the cell went off and every ship more than 60 m from him with it (sub_198F080). Counted as nothing it stays.
    // The island's own cells have no settings and count nothing either (in game 2026-12-17).
    let n = cell.len();
    cell[n - 8..n - 4].copy_from_slice(&0f32.to_le_bytes());
    for o in 0..cell.len() - 7 {
        if cell[o..o + 8] == WEATHER_LAYER.to_le_bytes() {
            cell[o..o + 8].copy_from_slice(&CROWD_LAYER.to_le_bytes());
        }
    }
    // The triangles themselves: whom each has behind its three sides.
    let mut two = 2u32.to_le_bytes().to_vec();
    for other in [1u16, 0] {
        two.extend([0; 8]);
        two.extend(crate::hashes::crc32("RegionCellTriangle").to_le_bytes());
        two.extend([0xFF; 4]);
        two.extend(other.to_le_bytes());
    }
    if cell[80 - 25..88 - 25] != [0; 8] {
        return Err(known());
    }
    cell.splice(84 - 25..88 - 25, two);
    let rest = tail(&layer.body).ok_or_else(known)?;
    let mut body = layer.body[..21].to_vec();
    body.extend(1u32.to_le_bytes());
    body.extend(cell);
    body.push(3); // no list of shapes that load later
    body.extend(&layer.body[rest..]);
    layer.body = body;

    for (_, d) in places.iter_mut() {
        let gone: HashSet<u64> = d.records.iter().filter(|r| r.class == region.class).map(|r| r.id).collect();
        drop_refs(&mut d.records[0], &gone)?;
        d.records.retain(|r| !gone.contains(&r.id));
    }
    let root = places.iter_mut().max_by(|a, b| a.0.info.name.cmp(&b.0.info.name)).ok_or("this map has no places")?;
    crate::modmap::insert_ref(&mut root.1.records[0], region.id)?;
    root.1.records.push(region);
    Ok(())
}

/// `GEN_DockingPoint_Cozumel`: where the Jackdaw lies. On other land that was in the middle of an island (in game
/// 2026-12-16).
const DOCK: u64 = 0xA_E80D_9EE5;

/// Give the map the chart of its own water and put the Jackdaw in it; `height` is its ground.
pub(crate) fn sail(files: &mut [OutEntry], height: &dyn Fn(f32, f32) -> Option<f32>, start: [f32; 3], tag: u16) -> Result<(), String> {
    let at = crate::chart::mooring(height, [start[0], start[1]]).ok_or("there is no open water for the Jackdaw. Leave some deep sea around the land.")?;
    let mut found = false;
    for f in files.iter_mut().filter(|f| f.type_hash == GRID_CELL_DATA_BLOCK) {
        let mut d = Datafile::parse(&f.stored)?;
        let Some(r) = d.records.iter_mut().find(|r| r.id == DOCK) else { continue };
        r.body[62..66].copy_from_slice(&at[0].to_le_bytes());
        r.body[66..70].copy_from_slice(&at[1].to_le_bytes());
        f.stored = d.serialize();
        found = true;
    }
    if !found {
        return Err("no place for the Jackdaw".into());
    }
    // Not the first one: a map with guests from the sea carries a copy of the sea's world too.
    let f = files.iter_mut().find(|f| f.file_id == FREE_WORLDS[0].1).ok_or("no world file")?;
    let mut w = Datafile::parse(&f.stored)?;
    let class = crate::hashes::crc32("NavalMeshStruct");
    let r = w.records.iter_mut().find(|r| r.class == class).ok_or("no chart for ships")?;
    r.body = crate::chart::chart(r.id, height, ids::base(ids::Space::Chart, tag));
    f.stored = w.serialize();
    Ok(())
}
/// `FoamShallowTopologyTexture_Cozumel_Map`, a record beside the world: how the sea looks around the old island, 32 x 32
/// points (BC1, no smaller sizes) over x and y -256..256, first row at the lowest y. Blue: turquoise shallow water; green:
/// foam. On a flooded map the old island's turquoise band (x 78..217, y -198..132) and square fields of foam stayed in the
/// open sea (in game 2026-12-28; the older top view `evidence/top_h.png` has the same outline). Beyond its box the game
/// shows the border's value, which is 0: with 0 everywhere the sea is the same inside and out.
const SEA_LOOK: u64 = 0x8_9C55_8C07;
const SEA_LOOK_AT: usize = 158;
const SEA_LOOK_LEN: usize = 32 / 4 * (32 / 4) * 8;

/// Take the old island's shallows and foam out of the sea. Says whether anything changed.
pub(crate) fn clear_sea(files: &mut [OutEntry]) -> Result<bool, String> {
    let f = files.iter_mut().find(|f| f.file_id == FREE_WORLDS[0].1).ok_or("no world file")?;
    let mut w = Datafile::parse(&f.stored)?;
    let r = w.find_mut(SEA_LOOK).ok_or("no picture of the sea's shallows")?;
    let changed = blank_sea(r)?;
    f.stored = w.serialize();
    Ok(changed)
}

fn blank_sea(r: &mut crate::datafile::Record) -> Result<bool, String> {
    let u = |o: usize| r.body.get(o..o + 4).map(|b| u32::from_le_bytes(b.try_into().unwrap()) as usize);
    if r.class != TEXTURE_MAP || r.body.len() != SEA_LOOK_AT + SEA_LOOK_LEN || [u(13), u(17), u(SEA_LOOK_AT - 4)] != [Some(32), Some(32), Some(SEA_LOOK_LEN)] {
        return Err("the picture of the sea's shallows is not what I know".into());
    }
    let p = &mut r.body[SEA_LOOK_AT..];
    let changed = p.iter().any(|b| *b != 0);
    p.fill(0);
    Ok(changed)
}

/// A look (material, set, picture, template) that is a file of its own must not also sit inside the place that is always
/// loaded: on the wide city the palms and trees whose template was both were plain grey, while looks that are only a file,
/// listed by that place, were right. Takes such records out of it and lists the file instead. Returns how many.
pub(crate) fn looks_once(out: &mut [crate::forgeout::OutEntry]) -> Result<usize, String> {
    let files: HashSet<u64> = out.iter().filter(|e| LOOKS.contains(&e.type_hash)).map(|e| e.file_id).collect();
    let top = out.iter_mut().filter(|e| e.type_hash == crate::modmap::GRID_CELL_DATA_BLOCK && e.name.starts_with("Cell")).max_by(|a, b| a.name.cmp(&b.name)).ok_or("this map has no places")?;
    let mut d = Datafile::parse(&top.stored)?;
    let (gone, stay): (Vec<_>, Vec<_>) = std::mem::take(&mut d.records).into_iter().partition(|r| LOOKS.contains(&r.class) && files.contains(&r.id));
    d.records = stay;
    let listed: HashSet<u64> = companion_flags(&d.prefetch)?.into_iter().map(|c| c.0).collect();
    for r in gone.iter().filter(|r| !listed.contains(&r.id)) {
        add_companion(&mut d.prefetch, r.id, if r.class == TEXTURE_MAP { 2 } else { 1 })?;
    }
    top.stored = d.serialize();
    Ok(gone.len())
}

#[cfg(test)]
mod sea_tests {
    use super::*;

    /// The colour of one point of a BC1 picture 32 wide: (green, blue), 0..63 and 0..31.
    fn point(p: &[u8], x: usize, y: usize) -> (u16, u16) {
        let b = &p[(y / 4 * 8 + x / 4) * 8..][..8];
        let c = [u16::from_le_bytes([b[0], b[1]]), u16::from_le_bytes([b[2], b[3]])];
        let k = u32::from_le_bytes(b[4..].try_into().unwrap()) >> (2 * (y % 4 * 4 + x % 4)) & 3;
        let mix = |s: u32, m: u16| {
            let [a, b] = c.map(|c| c >> s & m);
            match (k, c[0] > c[1]) {
                (0, _) => a,
                (1, _) => b,
                (2, true) => (2 * a + b) / 3,
                (3, true) => (a + 2 * b) / 3,
                (2, false) => (a + b) / 2,
                _ => 0,
            }
        };
        (mix(5, 63), mix(0, 31))
    }

    #[test]
    fn the_old_islands_shallows_go() {
        let f = crate::paths::game_dir().join(COZUMEL.forge);
        let Ok(l) = query::load_entries(&f) else { return };
        let mut w = open(&f, l.entries.iter().find(|e| e.file_id == COZUMEL.world).unwrap()).unwrap();
        let r = w.find_mut(SEA_LOOK).unwrap();
        let at = |r: &crate::datafile::Record, x: f32, y: f32| point(&r.body[SEA_LOOK_AT..], ((x + 256.0) / 512.0 * 31.0).round() as usize, ((y + 256.0) / 512.0 * 31.0).round() as usize);
        // Seen in game: turquoise at the first two, foam and no turquoise at the third, neither at the picture's border.
        assert!(at(r, 180.0, 60.0).1 == 31 && at(r, 200.0, -30.0).1 == 31);
        assert_eq!((at(r, -150.0, -160.0), at(r, 256.0, 256.0)), ((63, 0), (0, 0)));
        let old = r.clone();
        assert_eq!(blank_sea(r), Ok(true));
        assert_eq!((r.body.len(), &r.body[..SEA_LOOK_AT]), (old.body.len(), &old.body[..SEA_LOOK_AT]));
        for y in 0..32 {
            for x in 0..32 {
                assert_eq!(point(&r.body[SEA_LOOK_AT..], x, y), (0, 0));
            }
        }
        assert_eq!(blank_sea(r), Ok(false));
        r.body.pop();
        assert!(blank_sea(r).is_err());
    }
}
const WEATHER_LAYER: u64 = 0xC_F8FD_5240;
const CROWD_LAYER: u64 = 0x7_44B6_8AAB;
const CROWD_SETTINGS: u32 = 0x3CAE_DBA5;
const NO_CROWD: u64 = 0x8_BDBC_5A01;

/// The files of a map of its own made of `places`, and the part its content pack needs (see [`quest::content_pack`]).
pub(crate) fn finish(forge: &Path, entries: &[Entry], lent: &crate::modmap::Lent, places: Vec<(&Entry, Datafile)>, map: &OwnMap, animals: &[(Datafile, crate::guests::Guests, std::collections::HashSet<u32>)], tag: u16, name: &str, log: &mut Vec<String>) -> Result<(Vec<OutEntry>, (u64, u64, u64)), String> {
    let game = forge.parent().ok_or("no game folder")?;
    let b = &COZUMEL;
    if forge.file_name().is_none_or(|f| f != b.forge) {
        return Err("a map of its own can only be made from Cozumel for now".into());
    }
    if map.start.iter().any(|v| !v.is_finite()) || !map.turn.is_finite() {
        return Err("the start point is not a place".into());
    }
    let (slot, world) = FREE_WORLDS[0];
    let own = |n: u64| ids::base(ids::Space::World, tag) | n;
    let entry = |id: u64| entries.iter().find(|e| e.file_id == id).ok_or_else(|| format!("no file {id:#x}"));

    // Ids of its own: the world, its places, its start point.
    let mut ids: BTreeMap<u64, u64> = BTreeMap::from([(b.world, world), (b.fakes, own(0xF006)), (b.spawn.0, own(0xF001)), (b.spawn.1, own(0xF002))]);
    for (e, _) in &places {
        ids.insert(e.file_id, own(e.info.name[4..9].parse().map_err(|_| "cell name")?));
    }
    let mut w = open(forge, entry(b.world)?)?;
    let r = w.find_mut(b.spawn.0).ok_or("no start point")?;
    if r.class != ENTITY_CLASS || r.body.len() != 248 {
        return Err("the start point is not what I know".into());
    }
    let at = glam::Mat4::from_translation(map.start.into()) * glam::Mat4::from_rotation_z(map.turn.to_radians());
    for (i, v) in at.to_cols_array().iter().enumerate() {
        r.body[14 + 4 * i..18 + 4 * i].copy_from_slice(&v.to_le_bytes());
    }
    // Where Edward comes back after a death: left as it was, that was a point in the sea at (179, 60) (in game 2026-12-29).
    let r = w.find_mut(COZ_SPAWN).ok_or("no place to come back to")?;
    if r.class != ENTITY_CLASS || r.body.len() != 248 {
        return Err("the place to come back to is not what I know".into());
    }
    for (i, v) in at.to_cols_array().iter().enumerate() {
        r.body[14 + 4 * i..18 + 4 * i].copy_from_slice(&v.to_le_bytes());
    }
    let mut next = 0xF100;
    for (from, who, need) in animals {
        let n = crate::guests::animals(&mut w, from, *who, need, || {
            next += 1;
            own(next)
        })?;
        log.push(format!("{n} more kinds of characters or ships can be here"));
    }
    let mut fakes = no_fakes(open(forge, entry(b.fakes)?)?)?;
    let mut places = places;
    everywhere(&mut w, &mut places)?;
    // Nothing in the emptied file uses its materials any more, so the place that is always loaded holds them. Left
    // there, the ground came out blue and yellow.
    let root = places.iter_mut().max_by(|a, b| a.0.info.name.cmp(&b.0.info.name)).ok_or("this map has no places")?;
    let has: HashSet<u64> = root.1.records.iter().map(|r| r.id).collect();
    let (stay, shared) = std::mem::take(&mut fakes.records).into_iter().partition(|r| r.class == ENTITY_CLASS || r.id == b.fakes);
    fakes.records = stay;
    root.1.records.extend(Vec::into_iter(shared).filter(|r: &crate::datafile::Record| !has.contains(&r.id)));
    let listed: HashSet<u64> = companion_flags(&root.1.prefetch)?.into_iter().map(|c| c.0).collect();
    for (id, flag) in companion_flags(&fakes.prefetch)? {
        if !listed.contains(&id) {
            add_companion(&mut root.1.prefetch, id, flag)?;
        }
    }
    let biggest = |v: &mut dyn Iterator<Item = &Entry>| v.filter(|e| is_place(e)).max_by(|a, b| a.info.name.cmp(&b.info.name)).map(|e| e.file_id).ok_or("this map has no places");
    let top = biggest(&mut entries.iter())?;
    let big = places.iter().find(|p| p.0.file_id == top).ok_or("this map has no places")?.1.clone();
    own_looks(forge, entries, &big, &mut places, false)?;
    for (f, es) in lent.values() {
        let top = biggest(&mut es.iter())?;
        let mut big = open(f, es.iter().find(|e| e.file_id == top).unwrap())?;
        // The far-away stand-ins are always loaded too, and buildings use their materials.
        for e in es.iter().filter(|e| e.info.name.ends_with("_Fakes")) {
            let d = open(f, e)?;
            let listed: HashSet<u64> = companion_flags(&big.prefetch)?.into_iter().map(|c| c.0).collect();
            for (id, flag) in companion_flags(&d.prefetch)?.into_iter().filter(|c| !listed.contains(&c.0)) {
                add_companion(&mut big.prefetch, id, flag)?;
            }
            big.records.extend(d.records);
        }
        own_looks(f, es, &big, &mut places, true)?;
    }
    let mut files = vec![(entry(b.world)?, w), (entry(b.fakes)?, fakes)];
    files.extend(places);
    if map.sky.weather.is_some() || map.sky.fog.is_some() || map.sky.haze.is_some() {
        let mut d = open(forge, entry(SEASON)?)?;
        let mut changed = BTreeMap::new();
        crate::season::change(&mut d, &map.sky, tag, &mut changed, log)?;
        for (_, f) in &mut files {
            crate::season::change_copy(f, &map.sky, &changed)?;
        }
        ids.extend(changed);
        ids.insert(SEASON, own(0xF007));
        files.push((entry(SEASON)?, d));
    }
    let ids_f = crate::modmap::Low16::of(ids.keys());
    for (e, d) in &mut files {
        for r in &mut d.records {
            crate::modmap::remap_offsets(&mut r.body, &ids, &ids_f);
            if let Some(&new) = ids.get(&r.id) {
                r.id = new;
            }
        }
        for (id, flag) in companion_flags(&d.prefetch)? {
            if let Some(&new) = ids.get(&id) {
                remove_companion(&mut d.prefetch, id)?;
                add_companion(&mut d.prefetch, new, flag).map_err(|x| format!("{}: {x}", e.info.name))?;
            }
        }
    }
    let base = ids::base(ids::Space::Adds, tag);
    let mut out = carry(forge, entries, lent, &mut files, base, name, true, log)?;
    for (e, d) in files {
        let label = if e.file_id == b.world { slot.to_string() } else { e.info.name.clone() };
        out.push(OutEntry { file_id: ids[&e.file_id], type_hash: e.info.type_hash, name: label, stored: d.serialize() });
    }

    // The way in.
    let boot = Datafile::parse(&quest::read(&game.join("DataPC.forge"), 0x800)?.1)?;
    let mut go = boot.find(b.spawn.2).filter(|r| r.class == FAST_TRAVEL_ENTRY).ok_or("no fast travel entry")?.clone();
    for (o, n) in [(b.spawn.2, own(0xF003)), (b.world, world), (b.spawn.0, own(0xF001)), (b.spawn.1, own(0xF002))] {
        if replace_u64(&mut go.body, o, n) != 1 {
            return Err("the fast travel entry is not what I know".into());
        }
    }
    (go.id, go.name) = (own(0xF003), format!("FastTravel_{name}"));
    let (class, raw) = quest::read(&quest::dlc_forge(game)?, FAST_TRAVEL_ADDON)?;
    let mut d = Datafile::parse(&raw)?;
    let (id, at) = (own(0xF004), own(0xF005));
    let mut r = d.records[0].clone();
    if r.body.len() < 36 || r.body.len() != 26 + 10 * u32::from_le_bytes(r.body[22..26].try_into().unwrap()) as usize {
        return Err("the fast travel list is not what I know".into());
    }
    let mut n = r.body[..1].to_vec();
    n.extend(id.to_le_bytes());
    n.extend(&r.body[9..14]);
    n.extend(at.to_le_bytes());
    n.extend(1u32.to_le_bytes());
    n.extend([1, 0]);
    n.extend(go.id.to_le_bytes());
    (r.id, r.name, r.body) = (id, format!("{name} - Fast Travel"), n);
    let label = r.name.clone();
    d.records = vec![r, go];
    out.push(OutEntry { file_id: id, type_hash: class, name: label, stored: d.serialize() });
    log.push(format!("a map of its own: world {slot} {world:#x}, start point {:#x}", own(0xF001)));
    Ok((out, (FAST_TRAVEL_ADDON, at, id)))
}
