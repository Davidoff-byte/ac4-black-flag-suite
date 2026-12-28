//! Whole buildings: a city is built from parts (walls, roofs, doors, stairs), each an object of its own. This finds the
//! parts that belong together, so a house can be put down in one go.

use std::collections::{BTreeMap, BTreeSet};
use std::path::Path;

use serde::Serialize;

use crate::datafile::Datafile;
use crate::entity::{self, ENTITY_CLASS};
use crate::halves::Halves;
use crate::layout::EntryRecord;
use crate::modmap::{copy_problem, is_scenery, BOUNDING_VOLUME, GRID_CELL_DATA_BLOCK};
use crate::query;

#[derive(Debug, Clone, Serialize)]
pub struct Piece {
    pub cell: String,
    pub id: String,
    pub name: String,
    /// Relative to the building's origin, on the ground in its middle.
    pub m: [f32; 16],
}

#[derive(Debug, Clone, Serialize)]
pub struct Stamp {
    pub name: String,
    pub pieces: Vec<Piece>,
    /// Metres across, deep and up.
    pub size: [f32; 3],
}

#[derive(Clone)]
struct Part {
    cell: String,
    id: u64,
    name: String,
    fam: String,
    m: glam::Mat4,
    lo: glam::Vec3,
    hi: glam::Vec3,
}

/// Every part with its box in the world, for tools/mkbuildings.py: (cell, id, name, matrix, low corner, high corner).
#[allow(clippy::type_complexity)]
pub fn all_parts(forge: &Path, entries: &[EntryRecord], halves: &Halves) -> Result<Vec<(String, String, String, [f32; 16], [f32; 3], [f32; 3])>, String> {
    Ok(parts(forge, entries, halves)?.into_iter().map(|p| (p.cell, format!("{:X}", p.id), p.name, p.m.to_cols_array(), p.lo.to_array(), p.hi.to_array())).collect())
}

/// Names of what a house is built around.
const HOUSES: &[&str] = &["House", "Shack", "Hut_", "_Hut", "Shed", "Cabin", "Church", "Bungalow", "Warehouse", "Barrack", "Tavern_0", "Windmill", "LightHouse"];
/// Second word of the parts of one big building.
const LANDMARKS: &[&str] = &["CAT", "BAS", "CHU", "CAS", "RAM", "Mansion", "Tavern", "Fort", "FORT", "GOV", "Cathedral", "Castle", "LM"];
/// Never part of a building.
const NOT: &[&str] = &["Bush", "Tree", "Palm", "Grass", "Shrub", "_Ground", "Chunk", "Plant_", "Ivy", "Liana", "OutofBound", "Rock", "Cliff", "Collectible", "Blocker", "LOD0", "Interior_", "Terrain"];

/// The big building a part belongs to: "HAV_CAT", or "KIN_Church_01A" for one that comes as walls, roof and tower.
fn landmark(fam: &str) -> Option<String> {
    let w: Vec<&str> = fam.split('_').collect();
    (w.len() > 1 && LANDMARKS.contains(&w[1])).then(|| w[..2].join("_")).or_else(|| (w.len() > 3 && w[1] == "Church").then(|| w[..3].join("_")))
}

fn family(n: &str) -> &str {
    n.trim_end_matches(|c: char| c.is_ascii_digit()).trim_end_matches('_')
}

fn parts(forge: &Path, entries: &[EntryRecord], halves: &Halves) -> Result<Vec<Part>, String> {
    let vis = crate::hashes::crc32("Visual").to_le_bytes();
    let h = BOUNDING_VOLUME.to_le_bytes();
    let mut out = BTreeMap::new();
    for e in entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK && e.info.name.starts_with("Cell") && !e.info.name.contains("LongRange")) {
        let d = Datafile::parse(&query::read_entry_bytes(forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)?;
        for r in d.records.iter().filter(|r| r.class == ENTITY_CLASS && is_scenery(&r.body) && !NOT.iter().any(|n| r.name.contains(n))) {
            if out.contains_key(&r.id) || halves.of(r.id).is_some() || !r.body.windows(4).any(|w| w == vis) || copy_problem(&d, r) != (None, false) {
                continue;
            }
            let Some(b) = r.body.windows(4).rposition(|w| w == h).and_then(|o| r.body.get(o + 4..o + 28)) else { continue };
            let Ok(Some(t)) = entity::parse_transform(&r.body[13..]) else { continue };
            let m = glam::Mat4::from_cols_array_2d(&t.matrix);
            let v: Vec<f32> = b.chunks(4).map(|c| f32::from_le_bytes(c.try_into().unwrap())).collect();
            let at = m.w_axis.truncate();
            let (lo, hi) = (at + glam::vec3(v[0], v[1], v[2]), at + glam::vec3(v[3], v[4], v[5]));
            if (hi - lo).max_element() < 80.0 {
                out.insert(r.id, Part { cell: e.info.name.clone(), id: r.id, name: r.name.clone(), fam: family(&r.name).into(), m, lo, hi });
            }
        }
    }
    Ok(out.into_values().collect())
}

fn stamp(name: String, v: &[&Part], ground: f32) -> Stamp {
    let lo = v.iter().fold(glam::Vec3::MAX, |a, p| a.min(p.lo));
    let hi = v.iter().fold(glam::Vec3::MIN, |a, p| a.max(p.hi));
    let at = glam::vec3((lo.x + hi.x) / 2.0, (lo.y + hi.y) / 2.0, ground);
    let pieces = v.iter().map(|p| Piece { cell: p.cell.clone(), id: crate::edit::hex_id(p.id), name: p.name.clone(), m: (glam::Mat4::from_translation(-at) * p.m).to_cols_array() }).collect();
    Stamp { name, pieces, size: [hi.x - lo.x, hi.y - lo.y, hi.z - ground] }
}

/// The most common height of the parts' own origins: builders put them on the floor.
fn floor(v: &[&Part]) -> f32 {
    let mut n: BTreeMap<i32, usize> = BTreeMap::new();
    v.iter().for_each(|p| *n.entry((p.m.w_axis.z * 2.0).round() as i32).or_default() += 1);
    let most = n.values().max().copied().unwrap_or(0);
    n.iter().find(|x| *x.1 * 2 >= most).map_or(0.0, |x| *x.0 as f32 / 2.0)
}

/// All buildings of a map, houses first, each kind at most `each` times with different parts.
pub fn find(forge: &Path, entries: &[EntryRecord], halves: &Halves, each: usize) -> Result<Vec<Stamp>, String> {
    let all = parts(forge, entries, halves)?;
    let mut out = Vec::new();
    let mut kinds: BTreeMap<&str, Vec<(BTreeSet<&str>, Vec<&Part>, f32)>> = BTreeMap::new();
    for a in all.iter().filter(|p| landmark(&p.fam).is_none() && HOUSES.iter().any(|h| p.fam.contains(h)) && (p.hi - p.lo).min_element() > 2.0) {
        let v: Vec<&Part> = all.iter().filter(|p| {
            let mid = (p.lo + p.hi) / 2.0;
            p.id == a.id || mid.cmpgt(a.lo - 0.8).all() && mid.x < a.hi.x + 0.8 && mid.y < a.hi.y + 0.8 && mid.z < a.hi.z + 3.0 && (p.hi - p.lo).truncate().max_element() < (a.hi - a.lo).truncate().max_element() * 1.5 && !HOUSES.iter().any(|h| p.fam.contains(h))
        }).collect();
        let k = kinds.entry(&a.fam).or_default();
        let set: BTreeSet<&str> = v.iter().map(|p| p.fam.as_str()).collect();
        if !k.iter().any(|x| x.0 == set) {
            k.push((set, v, a.m.w_axis.z));
        }
    }
    for (fam, mut k) in kinds {
        k.sort_by_key(|x| std::cmp::Reverse(x.1.len()));
        out.extend(k.iter().take(each).enumerate().map(|(i, x)| stamp(format!("{fam}_{}", i + 1), &x.1, x.2)));
    }
    let mut big: BTreeMap<String, Vec<&Part>> = BTreeMap::new();
    for p in &all {
        if let Some(k) = landmark(&p.fam) {
            big.entry(k).or_default().push(p);
        }
    }
    for (name, mut left) in big {
        let mut n = 0;
        while let Some(p) = left.pop() {
            let (mut v, mut i) = (vec![p], 0);
            while i < v.len() {
                let c = v[i];
                let (near, rest) = left.into_iter().partition(|p: &&Part| (p.lo - 0.5).cmplt(c.hi).all() && (p.hi + 0.5).cmpgt(c.lo).all());
                left = rest;
                v.extend(near as Vec<&Part>);
                i += 1;
            }
            let s = stamp(format!("{name}_whole_{}", n + 1), &v, floor(&v));
            // Not fences and steps on their own, and not a wall around a whole town.
            if v.len() > 2 && s.size[2] > 6.0 && s.size[0].max(s.size[1]) < 130.0 {
                n += 1;
                out.push(s);
            }
        }
    }
    Ok(out)
}
