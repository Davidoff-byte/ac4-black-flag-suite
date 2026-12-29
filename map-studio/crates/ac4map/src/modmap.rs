//! Map mods: moves **and added copies** of placed objects, written as a Community Patches mod folder
//! (`Mods/<name>/DataPC_<name>.forge`) that holds only the changed datafiles. The retail forge is
//! never rewritten or copied.
//!
//! # Adding a copy
//!
//! A placed object is an `Entity` record plus one reference in its cell's `GridCellDataBlock`:
//!
//! ```text
//! GridCellDataBlock body: 13-byte object header, u32 n, n x {01 00 u64 id}, u32 (n - GI refs), u64 cell
//! ```
//!
//! The GI resources are the last references, so a new reference goes before them and both counts grow
//! by one. The copied entity needs new ids: its own and every embedded component's. Those are found
//! as `{u64 id, u32 class hash}` pairs whose id is neither a record of the datafile nor a forge entry.
//! Oracle: for two retail siblings (same prop placed twice) the set found this way must equal the ids
//! that differ between them - `sibling_check`.

use std::collections::{BTreeMap, BTreeSet, HashMap, HashSet};
use std::path::Path;

use serde::{Deserialize, Serialize};

use crate::{text, travel};
use crate::bf_assets::container::read_datafile;
use crate::datafile::{count_u64, replace_u64, Datafile, Record};
use crate::edit::{parse_hex_id, with_translation};
use crate::entity::{self, ENTITY_CLASS};
use crate::hashes::Dictionary;
use crate::{ids, newmap, query};
use crate::guests;
use crate::mission::{self, Mission};
use crate::quest::{self, Goal, QuestItem};

/// Class hash of `GridCellDataBlock`.
pub const GRID_CELL_DATA_BLOCK: u32 = 0xAC2B_BF68;
const HEADER: usize = 13;
const REF: usize = 10;

/// One copy of an existing placed object.
#[derive(Debug, Clone, Default, Serialize, Deserialize)]
pub struct Add {
    /// Cell datafile holding the source.
    pub datafile: String,
    /// The entity to copy, as hex.
    pub source_id: String,
    /// Cell datafile that receives the copy (default: the source's own cell).
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub into: Option<String>,
    #[serde(default)]
    pub x: f32,
    #[serde(default)]
    pub y: f32,
    #[serde(default)]
    pub z: f32,
    /// Full world matrix (row vectors, translation last); overrides x/y/z.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub matrix: Option<[f32; 16]>,
    /// References to exchange in the copy, as (old id, new id): for instance a chest's collectible.
    #[serde(default)]
    pub swap: Vec<(String, String)>,
    /// For a ship: which model to launch, a name from [`SHIP_MODELS`].
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub ship: Option<String>,
    /// For a pickup: the map's own item it gives.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub quest: Option<QuestItem>,
    /// For a rowboat: where it takes the player, a key from [`crate::travel`].
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub travel: Option<String>,
    /// For a rowboat: the name of that place in its menu.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub place: Option<String>,
    /// The game's map `datafile` belongs to, if another one than the map being changed.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub from: Option<String>,
    /// For the editor: the parts of one building share a number.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub group: Option<u32>,
    /// ...and which building it is.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub part: Option<String>,
    /// What a step of a quest watches: which quest, which step.
    #[serde(skip)]
    pub step: Option<(usize, usize)>,
    /// For a guard: the number quests know him by. For what a step watches: whom it is about.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub mark: Option<u16>,
    /// For a guard: the way he walks, instead of his own.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub route: Option<Route>,
    /// Detail of the copy: "full" (most detailed model as far as it is drawn), "low" (least detailed model up close too),
    /// "far2" / "far4" (every switch distance, so also how far it is drawn, twice / four times). Its own LODSelector.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub lod: Option<String>,
}

/// One copy's detail (`Add::lod`) in a LODSelector body: `u8 1, u64 id, u32 class, u32, u8`, then five levels of
/// `u64 id + u32 LODDescriptor class, reference (u8 tag, u8, u64), f32 switch distance, f32 transition zone, u32, u8`
/// (bf_assets mesh::decode_lod_selector). Which level the game draws at which distance: not read in the exe.
pub fn set_detail(body: &mut [u8], mode: &str) -> Result<(), String> {
    use crate::bf_assets::mesh::LOD_DESCRIPTOR;
    const AT: usize = 18;
    const LEVEL: usize = 35;
    if body.len() < AT + 5 * LEVEL {
        return Err("detail levels cut short".into());
    }
    for i in 0..5 {
        let o = AT + i * LEVEL + 8;
        if u32::from_le_bytes(body[o..o + 4].try_into().unwrap()) != LOD_DESCRIPTOR {
            return Err(format!("detail level {i} not understood"));
        }
    }
    let has = |b: &[u8], i: usize| { let r = AT + i * LEVEL + 12; b[r] == 1 && u64::from_le_bytes(b[r + 2..r + 10].try_into().unwrap()) != 0 };
    let sw = |i: usize| AT + i * LEVEL + 22;
    let last = (0..5).rev().find(|&i| has(body, i)).ok_or("no detail levels")?;
    match mode {
        "full" => {
            // Levels 0..=last all end where the last model ends: the distances stay in order (80/80/80/160/320), so the
            // most detailed model wins however the game walks the list (first end past the distance, or a count).
            let far = body[sw(last)..sw(last) + 4].to_vec();
            for i in 0..last {
                body[sw(i)..sw(i) + 4].copy_from_slice(&far);
            }
        }
        "low" => {
            let r = AT + last * LEVEL + 12;
            let low = body[r..r + 10].to_vec();
            for i in 0..last {
                let q = AT + i * LEVEL + 12;
                body[q..q + 10].copy_from_slice(&low);
            }
        }
        "far2" | "far4" => {
            let f = if mode == "far2" { 2.0f32 } else { 4.0 };
            for i in 0..5 {
                let v = f32::from_le_bytes(body[sw(i)..sw(i) + 4].try_into().unwrap()) * f;
                body[sw(i)..sw(i) + 4].copy_from_slice(&v.to_le_bytes());
            }
        }
        m => return Err(format!("unknown detail {m}")),
    }
    Ok(())
}

/// A walk from point to point.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Route {
    /// x, y, z, and how many seconds he stands there.
    pub points: Vec<[f32; 4]>,
    /// From the last point on to the first; otherwise back the way he came.
    #[serde(default)]
    pub round: bool,
}

/// The warships the Caribbean Sea keeps ready everywhere, and the `BuildTag` a placement asks for them with: the tags
/// that both retail placements of that name and the world record's own list hold (`examples/worldtags.rs`). A tag that
/// is not in that list launches nothing (in game 2026-12-16: two placements alike but for the tag).
pub const SHIP_MODELS: &[(&str, u32)] = &[
    ("NAV_GUN_BFleet_Rank01", 0xDC76_279E),
    ("NAV_SCH_BFleet_Rank01", 0xB25B_2DEE),
    ("NAV_BRG_BFleet_Rank01", 0x27A5_D3B8),
    ("NAV_FRG_BFleet_Rank01", 0xCFEA_2658),
    ("NAV_MOW_BFleet_Rank01", 0xBA66_4064),
    ("NAV_GUN_SFleet_Rank01", 0x5FC3_EDD5),
    ("NAV_SCH_SFleet_Rank01", 0x31EE_E7A5),
    ("NAV_BRG_SFleet_Rank01", 0xA410_19F3),
    ("NAV_FRG_SFleet_Rank01", 0x4C5F_EC13),
    ("NAV_MOW_SFleet_Rank01", 0x39D3_8A2F),
];

/// Every `BuildTag` value in a record, with where the value sits.
pub fn build_tags(body: &[u8]) -> Vec<(usize, u32)> {
    let h = crate::hashes::crc32("BuildTag").to_le_bytes();
    (0..body.len().saturating_sub(7)).filter(|&o| body[o..o + 4] == h).map(|o| (o + 4, u32::from_le_bytes(body[o + 4..o + 8].try_into().unwrap()))).collect()
}

fn launch(body: &mut [u8], model: &str, own: bool) -> Result<(), String> {
    let tag = SHIP_MODELS.iter().find(|m| m.0 == model).ok_or_else(|| format!("no ship {model}"))?.1;
    let at = |b: &[u8], n: &str| { let h = crate::hashes::crc32(n).to_le_bytes(); b.windows(4).position(|w| w == h) };
    // With a route a ship starts out as a mark on a chart that only becomes a ship near the player, and on a map of its own
    // that never happens (watched in the game, 2026-12-16). This byte asks for the real ship at once.
    if own {
        let o = at(body, "Formation").filter(|o| *o >= 9 && body[o - 9] <= 1).ok_or("this ship is not what I know")?;
        body[o - 9] = 1;
    }
    match build_tags(body)[..] {
        [(o, _)] => Ok(body[o..o + 4].copy_from_slice(&tag.to_le_bytes())),
        _ => Err("this placement launches a special ship".into()),
    }
}

/// Move (and turn) an existing object.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct MapMove {
    pub datafile: String,
    pub resource_id: String,
    #[serde(default)]
    pub name: String,
    #[serde(default)]
    pub x: f32,
    #[serde(default)]
    pub y: f32,
    #[serde(default)]
    pub z: f32,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub matrix: Option<[f32; 16]>,
}

/// Take an object out of sight. The record stays (other records may name it); it goes far below the map.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Hide {
    pub datafile: String,
    pub resource_id: String,
}

/// How far down a hidden object goes, in metres.
pub const HIDE_DEPTH: f32 = 500.0;

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
pub struct MapEdits {
    #[serde(default)]
    pub moves: Vec<MapMove>,
    #[serde(default)]
    pub adds: Vec<Add>,
    #[serde(default)]
    pub hides: Vec<Hide>,
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub goals: Vec<Goal>,
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub missions: Vec<Mission>,
    /// Make a map of its own out of the base map.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub own: Option<newmap::OwnMap>,
    /// Another shape for the ground.
    #[serde(default, skip_serializing_if = "crate::ground::GroundEdits::is_empty")]
    pub ground: crate::ground::GroundEdits,
}

/// Swap every u64 of `map`'s keys found at any byte offset of `body` for its value, offset by offset (a swap is seen
/// by the next offsets, as the plain loop did). `Low16` turns away the offsets whose low 22 bits no key has: the same
/// result, without a map lookup at nearly every byte (8 s of a 53 s save went to those lookups, 2026-12-18).
pub(crate) struct Low16(Vec<u64>);
impl Low16 {
    pub(crate) fn of<'a>(keys: impl Iterator<Item = &'a u64>) -> Self {
        let mut b = vec![0u64; 1 << 16];
        for k in keys {
            let l = (*k & 0x3F_FFFF) as usize;
            b[l >> 6] |= 1 << (l & 63);
        }
        Low16(b)
    }
    #[inline]
    pub(crate) fn may(&self, body: &[u8], o: usize) -> bool {
        let l = u32::from_le_bytes([body[o], body[o + 1], body[o + 2] & 0x3F, 0]) as usize;
        self.0[l >> 6] >> (l & 63) & 1 != 0
    }
}
pub(crate) fn remap_offsets(body: &mut [u8], map: &BTreeMap<u64, u64>, f: &Low16) {
    for o in 0..body.len().saturating_sub(7) {
        if !f.may(body, o) {
            continue;
        }
        if let Some(new) = map.get(&u64::from_le_bytes(body[o..o + 8].try_into().unwrap())) {
            body[o..o + 8].copy_from_slice(&new.to_le_bytes());
        }
    }
}

/// Embedded ids of one entity body (its own id excluded).
pub fn embedded_ids(body: &[u8], own: u64, external: &HashSet<u64>, dict: &Dictionary) -> BTreeSet<u64> {
    let mut out = BTreeSet::new();
    // Bytes of ids that lead elsewhere. Seen one byte off, 0xB6B27FF8F (a LODSelector) reads 0xB6B27FF, followed by
    // what happens to be a class: renumbering that broke the reference and the game crashed (0x867519).
    let mut taken = vec![false; body.len()];
    for o in 0..body.len().saturating_sub(7) {
        let id = u64::from_le_bytes(body[o..o + 8].try_into().unwrap());
        if id > 0xFF_FFFF && external.contains(&id) {
            taken[o..o + 8].fill(true);
        }
    }
    for o in HEADER..body.len().saturating_sub(11) {
        if taken[o..o + 8].contains(&true) {
            continue;
        }
        let id = u64::from_le_bytes(body[o..o + 8].try_into().unwrap());
        let class = u32::from_le_bytes(body[o + 8..o + 12].try_into().unwrap());
        // A typed value reads `class or 0, u32 1`: 0x1_0984415E is "an Entity", not an id. Renumbering one
        // zeroes a size and the game divides by it (0xA2F594, placed brig).
        let typed = id >> 32 == 1 && (id as u32 == 0 || dict.lookup(id as u32).is_some());
        // Retail object ids seen so far fit in 40 bits and are larger than any count or index.
        if !typed && id > 0xFF_FFFF && id < (1 << 40) && id != own && !external.contains(&id) && class != 0 && dict.lookup(class).is_some() {
            out.insert(id);
        }
    }
    out
}

/// Ids that differ at the same offset between two equally long sibling bodies, limited to `found_a`
/// offsets: returns (found but identical in both, differing u64s at found offsets).
pub fn sibling_check(a: &Record, b: &Record, external: &HashSet<u64>, dict: &Dictionary) -> Result<(usize, usize), String> {
    if a.body.len() != b.body.len() {
        return Err("siblings differ in size".into());
    }
    let ids = embedded_ids(&a.body, a.id, external, dict);
    // Replace every found id in `a` by what `b` has at its first occurrence; afterwards only the
    // matrix and the trailing bounds may differ.
    let mut x = a.body.clone();
    replace_u64(&mut x, a.id, b.id);
    let mut shared = 0;
    for &id in &ids {
        let at = a.body.windows(8).position(|w| w == id.to_le_bytes()).unwrap();
        let to = u64::from_le_bytes(b.body[at..at + 8].try_into().unwrap());
        if to == id {
            shared += 1;
        }
        replace_u64(&mut x, id, to);
    }
    let left = (0..x.len()).filter(|&i| x[i] != b.body[i]).filter(|&i| !(HEADER + 1..HEADER + 65).contains(&i) && i + 80 < x.len()).count();
    Ok((shared, left))
}

/// Take objects off a cell's reference list.
pub(crate) fn drop_refs(root: &mut Record, gone: &HashSet<u64>) -> Result<(), String> {
    let b = &mut root.body;
    let rd = |b: &[u8], o: usize| u32::from_le_bytes(b[o..o + 4].try_into().unwrap());
    let n = rd(b, HEADER) as usize;
    let end = HEADER + 4 + n * REF;
    if b.len() != end + 12 {
        return Err(format!("{}: cell body is {} bytes, {n} references need {}", root.name, b.len(), end + 12));
    }
    let fixed = rd(b, end) as usize;
    let keep: Vec<(usize, Vec<u8>)> = (0..n).map(|i| (i, b[HEADER + 4 + i * REF..HEADER + 4 + (i + 1) * REF].to_vec())).filter(|(_, r)| !gone.contains(&u64::from_le_bytes(r[2..].try_into().unwrap()))).collect();
    let mut new = b[..HEADER].to_vec();
    new.extend((keep.len() as u32).to_le_bytes());
    keep.iter().for_each(|(_, r)| new.extend(r));
    new.extend((keep.iter().filter(|(i, _)| *i < fixed).count() as u32).to_le_bytes());
    new.extend(&b[end + 4..]);
    *b = new;
    Ok(())
}

pub(crate) fn insert_ref(root: &mut Record, id: u64) -> Result<(), String> {
    let b = &mut root.body;
    let rd = |b: &[u8], o: usize| u32::from_le_bytes(b[o..o + 4].try_into().unwrap());
    let n = rd(b, HEADER) as usize;
    let end = HEADER + 4 + n * REF;
    if b.len() != end + 12 {
        return Err(format!("{}: cell body is {} bytes, {n} references need {}", root.name, b.len(), end + 12));
    }
    let fixed = rd(b, end) as usize;
    if fixed > n || (0..n).any(|i| b[HEADER + 4 + i * REF..][..2] != [1, 0]) {
        return Err(format!("{}: unexpected reference list", root.name));
    }
    b[end..end + 4].copy_from_slice(&(fixed as u32 + 1).to_le_bytes());
    b[HEADER..HEADER + 4].copy_from_slice(&(n as u32 + 1).to_le_bytes());
    let mut r = vec![1u8, 0];
    r.extend_from_slice(&id.to_le_bytes());
    let at = HEADER + 4 + fixed * REF;
    b.splice(at..at, r);
    Ok(())
}

fn moved(r: &Record, to: [f32; 3]) -> Result<Vec<u8>, String> {
    let data = &r.body[HEADER..];
    let t = entity::parse_transform(data).map_err(|e| e.to_string())?.ok_or_else(|| format!("{}: no transform", r.name))?;
    let mut body = r.body[..HEADER].to_vec();
    body.extend(with_translation(data, &t, to).map_err(|e| e.to_string())?);
    Ok(body)
}

pub(crate) const TEXTURE_MAP: u32 = 0xA2B7_E917;
const MATRIX_AT: usize = HEADER + 1;
pub(crate) const BOUNDING_VOLUME: u32 = 0x4AEC_3476;

/// `r` placed with a full matrix. `BoundingVolume` is world-aligned and relative to the position, so a
/// turn replaces it by the box around its turned corners (never smaller than the true bounds).
fn placed(r: &Record, m: &[f32; 16]) -> Result<Vec<u8>, String> {
    let t = entity::parse_transform(&r.body[HEADER..]).map_err(|e| e.to_string())?.ok_or_else(|| format!("{}: no transform", r.name))?;
    if t.offset_in_data != MATRIX_AT - HEADER {
        return Err(format!("{}: matrix is not at the usual place", r.name));
    }
    let affine = m[3] == 0.0 && m[7] == 0.0 && m[11] == 0.0 && (m[15] - 1.0).abs() < 1e-6;
    let new = glam::Mat4::from_cols_array(m);
    let det = new.determinant();
    if m.iter().any(|v| !v.is_finite()) || !affine || !(1e-3..1e3).contains(&det) {
        return Err(format!("{}: not a usable placement", r.name));
    }
    let old = glam::Mat4::from_cols_array_2d(&t.matrix);
    let mut body = r.body.clone();
    for (i, v) in m.iter().enumerate() {
        body[MATRIX_AT + 4 * i..MATRIX_AT + 4 * i + 4].copy_from_slice(&v.to_le_bytes());
    }
    let turn = glam::Mat3::from_mat4(new) * glam::Mat3::from_mat4(old).inverse();
    if !turn.abs_diff_eq(glam::Mat3::IDENTITY, 1e-5) {
        let h = BOUNDING_VOLUME.to_le_bytes();
        for o in (8..body.len().saturating_sub(28)).filter(|&o| r.body[o..o + 4] == h) {
            let f = |k: usize| f32::from_le_bytes(r.body[o + 4 + 4 * k..o + 8 + 4 * k].try_into().unwrap());
            let (lo, hi) = (glam::vec3(f(0), f(1), f(2)), glam::vec3(f(3), f(4), f(5)));
            if hi == glam::Vec3::X {
                continue; // a world point, see `spots_moved`
            }
            if !lo.is_finite() || !hi.is_finite() || lo.cmpgt(hi).any() {
                return Err(format!("{}: bounds not understood", r.name));
            }
            let (mut a, mut b) = (glam::Vec3::INFINITY, glam::Vec3::NEG_INFINITY);
            for c in 0..8 {
                let p = turn * glam::vec3(if c & 1 == 0 { lo.x } else { hi.x }, if c & 2 == 0 { lo.y } else { hi.y }, if c & 4 == 0 { lo.z } else { hi.z });
                a = a.min(p);
                b = b.max(p);
            }
            for (k, v) in a.to_array().into_iter().chain(b.to_array()).enumerate() {
                body[o + 4 + 4 * k..o + 8 + 4 * k].copy_from_slice(&v.to_le_bytes());
            }
        }
    }
    Ok(body)
}

fn place(r: &Record, m: &Option<[f32; 16]>, xyz: [f32; 3]) -> Result<Vec<u8>, String> {
    let mut b = place_body(r, m, xyz)?;
    spots_moved(&r.body, &mut b)?;
    Ok(b)
}

/// Where some townspeople stand (market customers, orators, a man at a door) is a `BoundingVolume` of the form
/// `f32x3 world point, 1, 0, 0`, a few metres from the object. It moves along with the object.
fn spots_moved(old: &[u8], new: &mut [u8]) -> Result<(), String> {
    let (a, b) = (glam::Mat4::from_cols_array(&mat_at(old, MATRIX_AT)), glam::Mat4::from_cols_array(&mat_at(new, MATRIX_AT)));
    let h = BOUNDING_VOLUME.to_le_bytes();
    for o in (8..old.len().saturating_sub(28)).filter(|&o| old[o..o + 4] == h) {
        let f = |k: usize| f32::from_le_bytes(old[o + 4 + 4 * k..o + 8 + 4 * k].try_into().unwrap());
        if (f(3), f(4), f(5)) != (1.0, 0.0, 0.0) {
            continue;
        }
        let p = glam::vec3(f(0), f(1), f(2));
        if !p.is_finite() || p.distance(a.w_axis.truncate()) > 40.0 {
            return Err("stands at a place of its own".into());
        }
        let q = (b * a.inverse()).transform_point3(p);
        for (k, v) in q.to_array().into_iter().enumerate() {
            new[o + 4 + 4 * k..o + 8 + 4 * k].copy_from_slice(&v.to_le_bytes());
        }
    }
    Ok(())
}

/// Whether an object can be put down somewhere else and turned: the editor offers nothing that `build` would refuse.
pub fn can_place(r: &Record) -> bool {
    let turned = glam::Mat4::from_rotation_z(1.0).to_cols_array();
    place(r, &Some(turned), [0.0; 3]).is_ok()
}

fn place_body(r: &Record, m: &Option<[f32; 16]>, xyz: [f32; 3]) -> Result<Vec<u8>, String> {
    let mut body = match m {
        Some(m) => placed(r, m),
        None => moved(r, xyz),
    }?;
    restore_stored(&r.body, &mut body)?;
    Ok(body)
}

fn mat_at(b: &[u8], o: usize) -> [f32; 16] {
    std::array::from_fn(|i| f32::from_le_bytes(b[o + 4 * i..o + 4 * i + 4].try_into().unwrap()))
}

fn put_mat(b: &mut [u8], o: usize, m: &[f32; 16]) {
    for (i, v) in m.iter().enumerate() {
        b[o + 4 * i..o + 4 * i + 4].copy_from_slice(&v.to_le_bytes());
    }
}

/// Objects with a saved state (guards, chests, hiding spots) keep their world matrix a second time, in
/// their `GlobalMatrix` start value, row by row. Returns the offsets of every such copy.
pub fn stored_matrices(body: &[u8]) -> Vec<usize> {
    if body.len() < MATRIX_AT + 128 {
        return Vec::new();
    }
    let t = glam::Mat4::from_cols_array(&mat_at(body, MATRIX_AT)).transpose().to_cols_array();
    if t[3] == 0.0 && t[7] == 0.0 {
        return Vec::new(); // at the origin: nothing to tell it apart from any other identity
    }
    // The position is stored exactly, the turn with its own rounding.
    let same = |m: [f32; 16]| (0..16).all(|i| if i % 4 == 3 || i > 11 { m[i] == t[i] } else { (m[i] - t[i]).abs() < 1e-4 });
    (MATRIX_AT + 64..=body.len() - 64).filter(|&o| same(mat_at(body, o))).collect()
}

fn restore_stored(old: &[u8], new: &mut [u8]) -> Result<(), String> {
    if old.len() != new.len() {
        return Err("a placement changed the size of a record".into());
    }
    let t = glam::Mat4::from_cols_array(&mat_at(new, MATRIX_AT)).transpose().to_cols_array();
    for o in stored_matrices(old) {
        put_mat(new, o, &t);
    }
    Ok(())
}

/// A guard's walking route: its own record, points relative to the world matrix in its last 64 bytes.
pub const PATROL_PATH: u32 = 0x0929_FB05;

/// The route moved along with its guard (`old` and `new` are the guard's bodies).
fn path_moved(path: &Record, old: &[u8], new: &[u8]) -> Result<Vec<u8>, String> {
    let at = path.body.len().checked_sub(64).filter(|&a| a > HEADER).ok_or("route too short")?;
    let m = mat_at(&path.body, at);
    if m[3] != 0.0 || m[7] != 0.0 || m[11] != 0.0 || m[15] != 1.0 || m.iter().any(|v| !v.is_finite()) {
        return Err(format!("{}: route position not understood", path.name));
    }
    let g = |b: &[u8]| glam::Mat4::from_cols_array(&mat_at(b, MATRIX_AT));
    let mut to = (g(new) * g(old).inverse() * glam::Mat4::from_cols_array(&m)).to_cols_array();
    (to[3], to[7], to[11], to[15]) = (0.0, 0.0, 0.0, 1.0);
    let mut body = path.body.clone();
    put_mat(&mut body, at, &to);
    Ok(body)
}

/// A route record for these points. All 391 routes of Havana read this way: `u8 1, u64 id, u32 class, u32 n`, then for
/// each point `u8 0, u64 id, u32 class, position, u32 k, k x {u64 id, u32 class, direction, seconds}, u8 on the spot,
/// u8 random speed, u8 speed, u32 2, u32 8, u8 3`, then `3` or `2, u64 id` of the point to go on to, then the world matrix.
fn route_body(id: u64, route: &Route, mut own: impl FnMut() -> Result<u64, String>) -> Result<Vec<u8>, String> {
    let p = &route.points;
    if p.len() < 2 || p.len() > 64 || p.iter().flatten().any(|v| !v.is_finite()) {
        return Err("a walking route needs 2 to 64 points".into());
    }
    let mut b = vec![1];
    b.extend(id.to_le_bytes());
    b.extend(PATROL_PATH.to_le_bytes());
    b.extend((p.len() as u32).to_le_bytes());
    let mut first = 0;
    for (i, q) in p.iter().enumerate() {
        let me = own()?;
        if i == 0 {
            first = me;
        }
        b.push(0);
        b.extend(me.to_le_bytes());
        b.extend(crate::hashes::crc32("PatrolPoint").to_le_bytes());
        for k in 0..3 {
            b.extend((q[k] - p[0][k]).to_le_bytes());
        }
        if q[3] > 0.0 {
            // He looks the way he came.
            let was = p[if i == 0 { 1 } else { i - 1 }];
            let d = if i == 0 { glam::vec2(was[0] - q[0], was[1] - q[1]) } else { glam::vec2(q[0] - was[0], q[1] - was[1]) }.normalize_or(glam::Vec2::X);
            b.extend(1u32.to_le_bytes());
            b.extend(own()?.to_le_bytes());
            b.extend(crate::hashes::crc32("PointOrientation").to_le_bytes());
            for v in [d.x, d.y, q[3]] {
                b.extend(v.to_le_bytes());
            }
        } else {
            b.extend(0u32.to_le_bytes());
        }
        b.extend([0, 0, 0, 2, 0, 0, 0, 8, 0, 0, 0, 3]);
    }
    if route.round {
        b.push(2);
        b.extend(first.to_le_bytes());
    } else {
        b.push(3);
    }
    for v in glam::Mat4::from_translation([p[0][0], p[0][1], p[0][2]].into()).to_cols_array() {
        b.extend(v.to_le_bytes());
    }
    Ok(b)
}

/// Ids of `known` named anywhere in a record (its own id excluded).
pub(crate) fn named(r: &Record, known: &HashSet<u64>) -> Vec<u64> {
    let mut v: Vec<u64> = r
        .prefix
        .windows(8)
        .chain(r.body.windows(8))
        .map(|w| u64::from_le_bytes(w.try_into().unwrap()))
        .filter(|x| *x != r.id && *x > 0xFF_FFFF && known.contains(x))
        .collect();
    v.sort_unstable();
    v.dedup();
    v
}

/// Where the filter table of a prefetch block ends: `u16 nf, nf x {u16 k, k x {u8, u64 layer id}}`.
fn filters_end(prefetch: &[u8]) -> Result<usize, String> {
    let w = |o: usize| prefetch.get(o..o + 2).map(|s| u16::from_le_bytes([s[0], s[1]]) as usize).ok_or("truncated prefetch".to_string());
    let mut o = 2;
    for _ in 0..w(0)? {
        o += 2 + w(o)? * 9;
    }
    Ok(o)
}

/// Append a companion (no filter: always wanted) to a prefetch block.
pub(crate) fn add_companion(prefetch: &mut Vec<u8>, id: u64, flag: u8) -> Result<(), String> {
    if prefetch.is_empty() {
        prefetch.extend_from_slice(&[0; 4]);
    }
    let at = filters_end(prefetch)?;
    let n = u16::from_le_bytes([prefetch[at], prefetch[at + 1]]).checked_add(1).ok_or("too many companions")?;
    prefetch[at..at + 2].copy_from_slice(&n.to_le_bytes());
    // Ascending by id, as in every retail list (`examples/sorted.rs`: 3,878 lists on three maps, no exception).
    let mut o = at + 2;
    while o < prefetch.len() {
        let e = prefetch.get(o..o + 11).ok_or("truncated prefetch")?;
        if u64::from_le_bytes(e[..8].try_into().unwrap()) > id {
            break;
        }
        o += 11 + 2 * u16::from_le_bytes([e[9], e[10]]) as usize;
    }
    let mut entry = id.to_le_bytes().to_vec();
    entry.extend_from_slice(&[flag, 0, 0]);
    prefetch.splice(o..o, entry);
    Ok(())
}

/// Take a companion out of a prefetch block.
pub(crate) fn remove_companion(prefetch: &mut Vec<u8>, id: u64) -> Result<(), String> {
    let at = filters_end(prefetch)?;
    let n = u16::from_le_bytes([prefetch[at], prefetch[at + 1]]);
    let mut o = at + 2;
    while o < prefetch.len() {
        let e = prefetch.get(o..o + 11).ok_or("truncated prefetch")?;
        let len = 11 + 2 * u16::from_le_bytes([e[9], e[10]]) as usize;
        if u64::from_le_bytes(e[..8].try_into().unwrap()) == id {
            prefetch.drain(o..o + len);
            prefetch[at..at + 2].copy_from_slice(&(n - 1).to_le_bytes());
            return Ok(());
        }
        o += len;
    }
    Err(format!("companion {id:#x} is not listed"))
}

/// Companion ids of a datafile's prefetch block:
/// `u16 nf, nf x {u16 k, k x {u8, u64}}, u16 n, n x {u64 id, u8, u16 k, u16[k] filter indices}`.
pub fn companions(prefetch: &[u8]) -> Result<Vec<u64>, String> {
    Ok(companion_flags(prefetch)?.into_iter().map(|c| c.0).collect())
}

/// Companion ids with the byte that follows them (1 or 2 in retail; 2 seen on big textures).
pub fn companion_flags(prefetch: &[u8]) -> Result<Vec<(u64, u8)>, String> {
    let w = |o: usize| prefetch.get(o..o + 2).map(|s| u16::from_le_bytes([s[0], s[1]]) as usize).ok_or("truncated prefetch".to_string());
    if prefetch.is_empty() {
        return Ok(Vec::new());
    }
    let mut o = filters_end(prefetch)?;
    let n = w(o)?;
    o += 2;
    let mut out = Vec::with_capacity(n);
    for _ in 0..n {
        let e = prefetch.get(o..o + 9).ok_or("truncated prefetch")?;
        out.push((u64::from_le_bytes(e[..8].try_into().unwrap()), e[8]));
        o += 11 + 2 * w(o + 9)?;
    }
    if o != prefetch.len() {
        return Err(format!("prefetch parsed to {o} of {} bytes", prefetch.len()));
    }
    Ok(out)
}

/// `ClutterMeshData` (ground grass and dirt, some tree leaves). A few files are shared by most cells (Havana: 5 files,
/// 176 cells). The game reads them without a ready check when the cell appears (null read at 0x906395), so an edited
/// cell, which comes from the mod's forge, must not depend on one that a neighbour is still loading from the game's
/// forge. Edited cells therefore name private copies.
const CLUTTER_MESH_DATA: u32 = 0xEEED_0831;
const MATERIAL_TEMPLATE: u32 = 0xBCFB_3C7A;

/// `GameplaySurfaceNavType`: ten bytes after its class hash comes the form of an optional file reference (3: none,
/// 5: an 8-byte id follows), then the byte that says whether the body's collision is part of the cell's merged static
/// shape (`MultiMeshShape`, baked) or its own. On Cozumel, Havana and Kingston all 20452 listed members have 1 there
/// and no other object has (`work/merged.py`). Bodies with other forms are never members.
pub const GAMEPLAY_SURFACE_NAV_TYPE: u32 = 0x1C4B_22AA;

fn surfaces(body: &[u8]) -> Vec<usize> {
    let h = GAMEPLAY_SURFACE_NAV_TYPE.to_le_bytes();
    (8..body.len().saturating_sub(19)).filter(|&o| body[o..o + 4] == h).collect()
}

/// Whether an object has a solid or drawn body of its own, so is scenery and not logic.
pub fn is_scenery(body: &[u8]) -> bool {
    !surfaces(body).is_empty()
}

/// Offsets of every merged-collision flag in an entity body.
pub fn merged_flags(body: &[u8]) -> Vec<usize> {
    surfaces(body).into_iter().filter_map(|o| [(3, 11), (5, 19)].iter().find(|f| f.0 == body[o + 10]).map(|f| o + f.1)).collect()
}

/// The merged shape is baked for the retail placement, so a copied or moved prop must collide by itself. A copy that
/// keeps the flag isn't solid, and the game crashes when its cell goes away (null read at 0x7A0896, in game 2026-12-16).
fn own_collision(body: &mut [u8]) {
    for o in merged_flags(body) {
        if body[o] == 1 {
            body[o] = 0;
        }
    }
}

/// `BlobStrategyParams` (after the class hash: u32, u32, u32 -> runtime +8, +0x10, +0x14). With +0x14 = 0 (every retail
/// animal and crowd station) the request is queued in class 3 or 4 and passed over while the town has its quota of
/// animals or people (0x19967C0, 0x199D1F0); retail guards have 1 and are not. A thing somebody placed must appear.
fn always_spawn(body: &mut [u8]) {
    let h = crate::hashes::crc32("BlobStrategyParams").to_le_bytes();
    let at: Vec<usize> = (0..body.len().saturating_sub(15)).filter(|&o| body[o..o + 4] == h).collect();
    for o in at {
        if body[o + 12..o + 16] == [0; 4] {
            body[o + 12] = 1;
        }
    }
}

/// A treasure chest names its entry in the game's collectibles list, and a copy naming the same
/// entry counts as looted as soon as the original is (seen in game: no prompt, lid ajar). Naming none
/// makes the copy a chest of its own that can be opened and pays out.
fn own_collectible(body: &mut [u8]) {
    let h = crate::hashes::crc32("GcLCollectable").to_le_bytes();
    if let Some(o) = body.windows(4).position(|w| w == h) {
        if let Some(b) = body.get_mut(o + 5..o + 13) {
            b.fill(0);
        }
    }
}

/// The i32 16 bytes before the entity's `BoundingVolume` hash (runtime Entity+0x6C) is -1 or an index
/// that only fits the retail spot. In game 2026-12-15: 4 of 4 copies with an index were solid but not
/// drawn, 6 of 6 with -1 were drawn. That it is a baked visibility group is unverified.
fn own_visibility(body: &mut [u8]) {
    let h = BOUNDING_VOLUME.to_le_bytes();
    let at: Vec<usize> = (HEADER + 16..body.len().saturating_sub(4)).filter(|&o| body[o..o + 4] == h).collect();
    if let [o] = at[..] {
        body[o - 16..o - 12].fill(0xFF);
    }
}

/// Why an entity cannot be copied: `None` when it can, at least inside its own cell when
/// `own_cell_only`. Invisible logic (spawners, triggers) is not offered yet.
pub fn copy_problem(from: &Datafile, src: &Record) -> (Option<&'static str>, bool) {
    if !is_scenery(&src.body) {
        return (Some("not a plain prop"), false);
    }
    decor_problem(from, src)
}

/// Like `copy_problem`, for the drawn half of a plant or tree (`halves`).
pub fn decor_problem(from: &Datafile, src: &Record) -> (Option<&'static str>, bool) {
    let people: HashSet<u64> = from.records[1..].iter().filter(|r| r.class == ENTITY_CLASS && r.id != src.id).map(|r| r.id).collect();
    if !named(src, &people).is_empty() {
        return (Some("works together with another object"), false);
    }
    (None, !src.table_extra.is_empty())
}

/// What an invisible "spawner" object puts into the world, for the kinds that can be copied:
/// soldiers with their route, animals, birds, townspeople, powder kegs. The classes are read from the record.
pub fn life_kind(r: &Record) -> Option<&'static str> {
    let has = |name: &str| {
        let h = crate::hashes::crc32(name).to_le_bytes();
        r.body.windows(4).any(|w| w == h)
    };
    if r.class != ENTITY_CLASS || is_scenery(&r.body) {
        return None;
    }
    if has("SpawnObjectParams") && r.name.contains("PowderKeg") {
        Some("thing")
    } else if has("SpawnShipParams") && has("GameplayCoordinatorComponent") {
        Some("ship")
    } else if has("CrowdLifeCustomActionStation") {
        Some("people")
    } else if has("GameplayCoordinatorComponent") && has("SpawnNPCParams") && r.name.contains("-Spawn") {
        Some("guard")
    } else if has("SpawnerComponent") && has("SpawnNPCParams") && r.name.contains("SimpleSpawner") {
        Some("animal")
    } else if has("BulkSpawnPosition") {
        Some("birds")
    } else if has("GcLCollectableSpawned") && has("SphereStrategyParams") {
        Some("pickup")
    } else {
        None
    }
}

/// The points a guard walks between, in world space; empty for everyone without a route.
pub fn route_points(from: &Datafile, src: &Record) -> Vec<[f32; 3]> {
    let routes: HashSet<u64> = from.records[1..].iter().filter(|r| r.class == PATROL_PATH && r.body.len() > 64 + HEADER).map(|r| r.id).collect();
    let h = crate::hashes::crc32("PatrolPoint").to_le_bytes();
    let mut out = Vec::new();
    for p in named(src, &routes).into_iter().filter_map(|id| from.find(id)) {
        let m = glam::Mat4::from_cols_array(&mat_at(&p.body, p.body.len() - 64));
        for o in (HEADER..p.body.len() - 64 - 16).filter(|&o| p.body[o..o + 4] == h) {
            let f = |k: usize| f32::from_le_bytes(p.body[o + 4 + 4 * k..o + 8 + 4 * k].try_into().unwrap());
            out.push(m.transform_point3(glam::vec3(f(0), f(1), f(2))).to_array());
        }
    }
    out
}

/// Where each person of a group stands, relative to the object: its blob spawn positions (after the class hash: 6 bytes,
/// f32x3). In game 2026-12-16 all six people of three groups
/// stood within 0.1 m of these.
pub fn stand_points(r: &Record) -> Vec<[f32; 3]> {
    let h = crate::hashes::crc32("SpawnPositionBlobParams").to_le_bytes();
    let f = |o: usize| f32::from_le_bytes(r.body[o..o + 4].try_into().unwrap());
    (0..r.body.len().saturating_sub(21)).filter(|&o| r.body[o..o + 4] == h).map(|o| [f(o + 10), f(o + 14), f(o + 18)]).filter(|p| p.iter().all(|v| v.abs() < 50.0)).collect()
}

/// Like `copy_problem`, for `life_kind` objects.
pub fn life_problem(from: &Datafile, src: &Record) -> (Option<&'static str>, bool) {
    let others: HashSet<u64> = from.records[1..].iter().filter(|r| r.class == ENTITY_CLASS && r.id != src.id).map(|r| r.id).collect();
    if !named(src, &others).is_empty() {
        return (Some("works together with another object"), false);
    }
    (None, !src.table_extra.is_empty())
}

/// The files of its own map an object asks for, directly or through the records it shares with its cell.
pub fn files_of(from: &Datafile, src: &Record) -> Result<Vec<u64>, String> {
    let flags: BTreeMap<u64, u8> = companion_flags(&from.prefetch)?.into_iter().collect();
    let mut known: HashSet<u64> = from.records[1..].iter().filter(|r| r.class != ENTITY_CLASS && r.class != GRID_CELL_DATA_BLOCK && r.class != PATROL_PATH).map(|r| r.id).collect();
    known.extend(flags.keys());
    let (mut seen, mut todo) = (BTreeSet::new(), named(src, &known));
    while let Some(x) = todo.pop() {
        if seen.insert(x) {
            todo.extend(from.find(x).map(|r| named(r, &known)).unwrap_or_default());
        }
    }
    Ok(seen.into_iter().filter(|x| flags.contains_key(x)).collect())
}

/// What to do with the files a cell prefetches (its LOD meshes, textures, crowd animations). The
/// engine asks for them from the forge the cell came from and skips any that forge lacks, so a mod
/// forge with only the cell shows nothing (in game 2026-12-15: solid but invisible).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Companions {
    /// Only the cell itself (control: solid but invisible in game).
    Keep,
    /// Put copies of them in the mod forge. (Emptying the list instead crashed the loading thread.)
    Embed,
}

/// Other maps that things are taken from: forge, and its files.
pub(crate) type Lent = BTreeMap<String, (std::path::PathBuf, Vec<crate::layout::EntryRecord>)>;

/// Carried files of which another forge of the game holds a different version.
fn other_versions(forge: &Path, carried: &BTreeMap<u64, (&crate::layout::EntryRecord, Vec<u8>, Option<Datafile>)>) -> Result<BTreeSet<u64>, String> {
    let mut out = BTreeSet::new();
    let dir = forge.parent().ok_or("no game folder")?;
    for f in std::fs::read_dir(dir).map_err(|e| e.to_string())?.flatten().map(|f| f.path()) {
        if f.extension().is_none_or(|e| e != "forge") || f.file_name() == forge.file_name() {
            continue;
        }
        for e in query::load_entries(&f).map_err(|e| e.to_string())?.entries {
            let Some((_, mine, _)) = carried.get(&e.file_id) else { continue };
            if out.contains(&e.file_id) {
                continue;
            }
            if e.size_on_disk as usize != mine.len() || query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())? != *mine {
                out.insert(e.file_id);
            }
        }
    }
    Ok(out)
}

/// Point a datafile at the files' new ids: its file list and every mention in its records.
fn rename_files_f(d: &mut Datafile, own: &BTreeMap<u64, u64>, whole: bool, f: &Low16) -> Result<(), String> {
    let mut swaps = Vec::new();
    for (id, flag) in companion_flags(&d.prefetch)? {
        let Some(&new) = own.get(&id) else { continue };
        remove_companion(&mut d.prefetch, id)?;
        add_companion(&mut d.prefetch, new, flag)?;
        swaps.push((id, new));
    }
    // One replace_u64 pass per listed file, in list order, as before - but only over the records that hold it: a
    // record's ids are read once, instead of every record being searched once per listed file.
    if !swaps.is_empty() {
        let listed: BTreeMap<u64, u64> = swaps.iter().copied().collect();
        let lf = Low16::of(listed.keys());
        for r in &mut d.records {
            let mut has = BTreeSet::new();
            for o in 0..r.body.len().saturating_sub(7) {
                if lf.may(&r.body, o) {
                    let v = u64::from_le_bytes(r.body[o..o + 8].try_into().unwrap());
                    if listed.contains_key(&v) {
                        has.insert(v);
                    }
                }
            }
            for &(id, new) in swaps.iter().filter(|s| has.contains(&s.0)) {
                replace_u64(&mut r.body, id, new);
            }
        }
    }
    if whole {
        for r in d.records.iter_mut().filter(|r| r.class == TEXTURE_MAP) {
            if let Some(&new) = own.get(&r.id) {
                r.id = new;
                r.body[1..9].copy_from_slice(&new.to_le_bytes());
            }
        }
        for r in d.records.iter_mut().filter(|r| r.class != TEXTURE_MAP) {
            // The world holds copies of some files (the night sky's stars): the name on the copy goes with the body.
            r.id = own.get(&r.id).copied().unwrap_or(r.id);
            remap_offsets(&mut r.body, own, f);
        }
    }
    Ok(())
}

/// The files of `known` a datafile needs: its file list, and with `whole` every mention in its records too.
fn needs(d: &Datafile, whole: bool, known: &BTreeMap<u64, &crate::layout::EntryRecord>, kf: &Low16) -> Result<Vec<u64>, String> {
    let mut out = companions(&d.prefetch)?;
    if whole {
        for r in d.records.iter().filter(|r| r.class != TEXTURE_MAP) {
            out.extend((0..r.body.len().saturating_sub(7)).filter(|&o| kf.may(&r.body, o)).map(|o| u64::from_le_bytes(r.body[o..o + 8].try_into().unwrap())).filter(|id| *id > u32::MAX as u64 && known.get(id).is_some_and(|e| e.info.type_hash != crate::newmap::WORLD && (e.info.type_hash != GRID_CELL_DATA_BLOCK || !e.info.name.starts_with("Cell")))));
        }
        out.sort();
        out.dedup();
    }
    Ok(out)
}

/// The files the cells ask for, and the files those ask for in turn, for a mod forge. `whole`: also the files that are
/// only mentioned, for a world that runs without this forge (the game opens a map's forge for that map alone).
/// `lent`: the forges of other maps that things were taken from; a file the map's own forge has comes from there.
pub(crate) fn carry(forge: &Path, entries: &[crate::layout::EntryRecord], lent: &Lent, cells: &mut [(&crate::layout::EntryRecord, Datafile)], base: u64, name: &str, whole: bool, log: &mut Vec<String>) -> Result<Vec<crate::forgeout::OutEntry>, String> {
    let mut out = Vec::new();
    let mut carried: BTreeMap<u64, (&crate::layout::EntryRecord, Vec<u8>, Option<Datafile>)> = BTreeMap::new();
    let mut wanted: Vec<u64> = Vec::new();
    let mut by_id: BTreeMap<u64, &crate::layout::EntryRecord> = entries.iter().map(|e| (e.file_id, e)).collect();
    let mut lies: BTreeMap<u64, &Path> = BTreeMap::new();
    for (f, es) in lent.values() {
        for e in es {
            by_id.entry(e.file_id).or_insert_with(|| {
                lies.insert(e.file_id, f);
                e
            });
        }
    }
    let by_f = Low16::of(by_id.keys());
    for (_, d) in cells.iter() {
        wanted.extend(needs(d, whole, &by_id, &by_f)?);
    }
    while let Some(id) = wanted.pop() {
        if carried.contains_key(&id) || cells.iter().any(|c| c.0.file_id == id) {
            continue;
        }
        let Some(&e) = by_id.get(&id) else {
            log.push(format!("companion {id:#x} is not in this forge"));
            continue;
        };
        let stored = query::read_entry_bytes(lies.get(&id).copied().unwrap_or(forge), e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?;
        let d = Datafile::parse(&stored).ok();
        if let Some(d) = &d {
            wanted.extend(needs(d, whole, &by_id, &by_f)?);
        }
        carried.insert(id, (e, stored, d));
    }
    // A file in a mod forge replaces the file of that id in every world, and breaks some there even with the same
    // bytes: Havana's plants went grey with the island's copies in, Tulum's cliff with a Havana map's (in game
    // 2026-12-16; why is not known). So every carried file of one object gets an id of its
    // own. Not the crowd's actions and what people carry: with those too, leaving Havana crashed after any change to
    // the harbour's Cell00435 (a call into an object already gone, 0x78DF32), also with new ids for the objects inside.
    let mut own: BTreeSet<u64> = other_versions(forge, &carried)?;
    own.extend(carried.iter().filter(|(&id, c)| [CLUTTER_MESH_DATA, MATERIAL_TEMPLATE].contains(&c.0.info.type_hash) || c.2.as_ref().is_some_and(|d| d.records.first().is_some_and(|r| r.id == id) && (whole || d.records.len() == 1))).map(|(&id, _)| id));
    loop {
        let more: Vec<u64> = carried
            .iter()
            .filter(|(id, c)| !own.contains(id) && c.2.as_ref().is_some_and(|d| needs(d, whole, &by_id, &by_f).is_ok_and(|l| l.iter().any(|x| own.contains(x)))))
            .map(|(&id, _)| id)
            .collect();
        if more.is_empty() {
            break;
        }
        own.extend(more);
    }
    if own.len() > 0xFFFF {
        return Err("too many files of its own".into());
    }
    let files = ids::base(ids::Space::Files, (base >> 16) as u16);
    let own: BTreeMap<u64, u64> = own.into_iter().enumerate().map(|(n, id)| (id, files | n as u64)).collect();
    // The others that name one of those get new ids with them, inside and out, as the game's own copy may be loaded too.
    // A world of its own has no second copy.
    let mut inner: BTreeMap<u64, u64> = BTreeMap::new();
    if !whole {
        let in_cells: BTreeSet<u64> = cells.iter().flat_map(|(_, d)| d.records.iter().map(|r| r.id)).collect();
        for (_, _, d) in carried.iter().filter(|c| own.contains_key(c.0)).map(|c| c.1) {
            for r in d.iter().flat_map(|d| d.records.iter().skip(1)).filter(|r| r.id != 0 && !own.contains_key(&r.id) && !in_cells.contains(&r.id)) {
                let n = (own.len() + inner.len()) as u64;
                inner.entry(r.id).or_insert(files | n);
            }
        }
        if own.len() + inner.len() > 0xFFFF {
            return Err("too many files of its own".into());
        }
    }
    let inner_f = Low16::of(inner.keys());
    let own_f = Low16::of(own.keys());
    let rename_inner = |d: &mut Datafile| {
        for r in d.records.iter_mut() {
            r.id = inner.get(&r.id).copied().unwrap_or(r.id);
            if r.class != TEXTURE_MAP && !inner.is_empty() {
                remap_offsets(&mut r.body, &inner, &inner_f);
            }
        }
    };
    for (_, d) in cells.iter_mut() {
        rename_files_f(d, &own, whole, &own_f)?;
        rename_inner(d);
    }
    let (mut copied, mut bytes) = (0, 0);
    for (id, (e, stored, d)) in carried {
        let (file_id, entry_name, stored) = match own.get(&id) {
            None => (id, e.info.name.clone(), stored),
            Some(&new) => {
                let mut d = d.ok_or_else(|| format!("{}: not understood", e.info.name))?;
                if d.records[0].id != id {
                    return Err(format!("{}: unexpected layout", e.info.name));
                }
                d.records[0].id = new;
                rename_files_f(&mut d, &own, whole, &own_f)?;
                for r in &mut d.records {
                    replace_u64(&mut r.body, id, new);
                }
                rename_inner(&mut d);
                (new, format!("{}_{name}", e.info.name), d.serialize())
            }
        };
        copied += 1;
        bytes += stored.len();
        out.push(crate::forgeout::OutEntry { file_id, type_hash: e.info.type_hash, name: entry_name, stored });
    }
    log.push(format!("{copied} companion files copied ({} under their own id), {bytes} bytes", own.len()));
    Ok(out)
}

/// Build the mod. Returns report lines.
pub fn build(forge: &Path, edits: &MapEdits, name: &str, out_root: &Path, dict: &Dictionary, mode: Companions) -> Result<Vec<String>, String> {
    if name.is_empty() || !name.chars().all(|c| c.is_ascii_alphanumeric()) {
        return Err("mod name must be letters and digits only (an underscore would be read as a language)".into());
    }
    // Forge v26 (`multi/`) is read-only here: build-mod writes a v27 mod forge.
    {
        let mut r = crate::layout::FileReader::open(forge).map_err(|e| e.to_string())?;
        let h = crate::layout::forge_header(&mut r).map_err(|e| e.to_string())?;
        if h.version != crate::layout::FORGE_VERSION {
            return Err(format!(
                "v{} read-only: writing not supported (forge version {}; this editor writes v27 forges only)",
                h.version, h.version
            ));
        }
    }
    // Into the game folder only under MapCreator\ (the in-game editor's build) or Mods\<name>\; never over the game's own files.
    if crate::paths::is_game_path(out_root) {
        let game = std::fs::canonicalize(crate::paths::game_dir()).unwrap_or_else(|_| crate::paths::game_dir());
        let out = std::fs::canonicalize(out_root).unwrap_or_else(|_| out_root.to_path_buf());
        let ok = out.strip_prefix(&game).ok().and_then(|r| r.components().next()).is_some_and(|c| {
            let c = c.as_os_str().to_string_lossy().to_ascii_lowercase();
            c == "mapcreator" || c == "mods"
        });
        if !ok {
            return Err("refusing to write into the game install (only its MapCreator and Mods folders)".into());
        }
    }
    // How long each part takes (the last log line): the yardstick for making saves faster.
    let t0 = std::time::Instant::now();
    let mut times: Vec<String> = Vec::new();
    macro_rules! lap { ($w:expr) => { times.push(format!("{} {:.1}", $w, t0.elapsed().as_secs_f32())) }; }
    let entries = query::load_entries(forge).map_err(|e| e.to_string())?.entries;
    let entry_ids: HashSet<u64> = entries.iter().map(|e| e.file_id).collect();
    let halves = crate::halves::Halves::read(forge, &entries)?;
    lap!("halves");
    let mut edits = edits.clone();
    if let Some(sky) = edits.own.as_ref().map(|o| o.sky.by_mission()).filter(|s| !s.is_empty()) {
        edits.missions.push(mission::arrival(&sky));
    }
    if !edits.missions.is_empty() {
        if edits.own.is_none() {
            return Err("quests only work on a map of your own yet".into());
        }
        // The place that covers the whole map is always there; the others come and go with the player.
        let big = entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK && e.info.name.starts_with("Cell")).map(|e| e.info.name.clone()).max();
        let used: HashSet<u16> = edits.missions.iter().flat_map(|q| &q.steps).filter_map(|s| if let mission::What::Kill { marks, .. } = &s.what { Some(marks) } else { None }).flatten().copied().collect();
        let mut places = BTreeMap::new();
        for a in edits.adds.iter_mut() {
            let Some(m) = a.mark.filter(|m| used.contains(m)) else { a.mark = None; continue };
            if places.insert(m, a.matrix.map_or([a.x, a.y, a.z], |m| [m[12], m[13], m[14]])).is_some() {
                return Err("two guards have the same number".into());
            }
            a.into = big.clone();
        }
        edits.adds.extend(mission::pieces(&edits.missions, &|m| places.get(&m).copied())?.into_iter().map(|p| Add {
            datafile: p.file.into(), source_id: format!("{:#x}", p.like), into: big.clone(), x: p.at[0], y: p.at[1], z: p.at[2], matrix: None, swap: vec![], ship: None,
            quest: None, travel: None, place: None, from: Some(mission::FROM.into()), group: None, part: None, step: Some((p.mission, p.step)), mark: p.mark, route: None, lod: None,
        }));
    }
    // Ships are seen from afar, so they belong to that place too.
    if edits.own.is_some() {
        let big = entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK && e.info.name.starts_with("Cell")).map(|e| e.info.name.clone()).max();
        for a in edits.adds.iter_mut().filter(|a| a.ship.is_some()) {
            a.into = big.clone();
        }
    }
    let edits = &edits;
    let mut watched: BTreeMap<(usize, usize), Vec<mission::Goal>> = BTreeMap::new();
    let mut marked: BTreeMap<u16, mission::Parts> = BTreeMap::new();
    // Other maps things are taken from, and the files each of them has.
    let mut others: Lent = BTreeMap::new();
    let mut their_halves = BTreeMap::new();
    for m in edits.adds.iter().filter_map(|a| a.from.as_ref()) {
        if !m.chars().all(|c| c.is_ascii_alphanumeric()) {
            return Err(format!("unknown map {m}"));
        }
        if !others.contains_key(m) {
            let f = forge.with_file_name(format!("DataPC_{m}.forge"));
            let e = query::load_entries(&f).map_err(|e| e.to_string())?.entries;
            their_halves.insert(m.clone(), crate::halves::Halves::read(&f, &e)?);
            others.insert(m.clone(), (f, e));
        }
    }
    lap!("other maps");
    let edits = &halves.complete(edits, &their_halves);
    // New ids: <space>_<mod hash 16>_<counter 16>.
    let tag = name.bytes().fold(0x811c_9dc5u32, |h, b| (h ^ b as u32).wrapping_mul(0x0100_0193));
    let base = ids::base(ids::Space::Adds, tag as u16);
    let tag16 = tag as u16;
    let quests: Vec<&QuestItem> = edits.adds.iter().filter_map(|a| a.quest.as_ref()).collect();
    let mut next = 1u64;
    let mut log = Vec::new();
    let mut texts: BTreeMap<u32, String> = BTreeMap::new();

    #[derive(Default)]
    struct Work<'a> {
        moves: Vec<&'a MapMove>,
        adds: Vec<&'a Add>,
        hides: Vec<&'a Hide>,
    }
    let mut files: BTreeMap<&str, Work> = BTreeMap::new();
    // An object near a border is stored in several cells, alike in each: change it in all of them.
    let changed: HashSet<u64> = edits.moves.iter().map(|m| &m.resource_id).chain(edits.hides.iter().map(|h| &h.resource_id)).filter_map(|s| parse_hex_id(s)).collect();
    let mut holders: BTreeMap<u64, Vec<&str>> = BTreeMap::new();
    if !changed.is_empty() {
        for e in entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK) {
            let d = Datafile::parse(&query::read_entry_bytes(forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)?;
            for r in d.records.iter().filter(|r| changed.contains(&r.id)) {
                holders.entry(r.id).or_default().push(&e.info.name);
            }
        }
    }
    let held = |id: &str, df: &str| -> Result<Vec<&str>, String> {
        let v = parse_hex_id(id).and_then(|i| holders.get(&i)).cloned().unwrap_or_default();
        if v.contains(&df) { Ok(v) } else { Err(format!("{df}: no {id}")) }
    };
    for m in &edits.moves {
        for df in held(&m.resource_id, &m.datafile)? {
            files.entry(df).or_default().moves.push(m);
        }
    }
    for a in &edits.adds {
        files.entry(a.into.as_ref().unwrap_or(&a.datafile)).or_default().adds.push(a);
    }
    for h in &edits.hides {
        for df in held(&h.resource_id, &h.datafile)? {
            files.entry(df).or_default().hides.push(h);
        }
    }
    let mut blank = match &edits.own {
        Some(o) => newmap::places(forge, &entries, o.land)?,
        None => BTreeMap::new(),
    };
    if files.is_empty() && edits.own.is_none() {
        return Err("nothing changed yet".into());
    }
    let load = |df: &str| -> Result<(&crate::layout::EntryRecord, Datafile), String> {
        let e = entries.iter().find(|e| e.info.name == df).ok_or_else(|| format!("no datafile {df}"))?;
        let raw = query::read_entry_bytes(forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?;
        Ok((e, Datafile::parse(&raw)?))
    };
    let mut sources: BTreeMap<(Option<String>, String), Datafile> = BTreeMap::new();
    // Maps whose animals are used, and every tag an animal can have.
    let mut zoo: Vec<(String, guests::Guests)> = Vec::new();
    let mut zoo_tags: HashMap<String, HashSet<u32>> = HashMap::new();   // the tags the placed spawners of each map ask for
    let mut animal_tags: HashSet<u32> = HashSet::new();
    let mut out: Vec<crate::forgeout::OutEntry> = Vec::new();
    let mut cells: Vec<(&crate::layout::EntryRecord, Datafile)> = Vec::new();
    for (df, w) in files {
        let (e, retail) = match blank.remove(df) {
            Some(b) => b,
            None if edits.own.is_some() => return Err(format!("{df} is not a place of this map")),
            None => load(df)?,
        };
        if retail.records[0].class != GRID_CELL_DATA_BLOCK {
            return Err(format!("{df} is not a grid cell"));
        }
        let mut d = retail.clone();
        for m in &w.moves {
            let id = parse_hex_id(&m.resource_id).ok_or("bad id")?;
            let r = d.find_mut(id).ok_or_else(|| format!("{df}: no {id:#x}"))?;
            let was = r.clone();
            r.body = place(r, &m.matrix, [m.x, m.y, m.z])?;
            own_collision(&mut r.body);
            own_visibility(&mut r.body);
            let now = r.body.clone();
            let routes: HashSet<u64> = d.records[1..].iter().filter(|r| r.class == PATROL_PATH).map(|r| r.id).collect();
            for route in named(&was, &routes) {
                if d.records[1..].iter().any(|r| r.id != id && r.class == ENTITY_CLASS && named(r, &routes).contains(&route)) {
                    return Err(format!("{} shares its walking route with someone else and can't be moved yet", was.name));
                }
                let p = d.find_mut(route).unwrap();
                p.body = path_moved(p, &was.body, &now)?;
            }
        }
        for h in &w.hides {
            let id = parse_hex_id(&h.resource_id).ok_or("bad id")?;
            let r = d.find_mut(id).ok_or_else(|| format!("{df}: no {id:#x}"))?;
            let t = entity::parse_transform(&r.body[HEADER..]).map_err(|e| e.to_string())?.ok_or_else(|| format!("{}: no transform", r.name))?;
            let p = t.translation();
            r.body = moved(r, [p[0], p[1], p[2] - HIDE_DEPTH])?;
            own_collision(&mut r.body);
        }
        // Copies of plant halves in this cell: (original, where, copy).
        let mut made: Vec<(u64, &Add, u64)> = Vec::new();
        for (k, a) in w.adds.iter().enumerate() {
            let key = (a.from.clone(), a.datafile.clone());
            if !sources.contains_key(&key) {
                let d = match &a.from {
                    None => load(&a.datafile)?.1,
                    Some(m) => {
                        let (f, es) = &others[m];
                        let e = es.iter().find(|e| e.info.name == a.datafile).ok_or_else(|| format!("{m}: no datafile {}", a.datafile))?;
                        Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)?
                    }
                };
                sources.insert(key.clone(), d);
            }
            let from = &sources[&key];
            let halves = a.from.as_ref().map_or(&halves, |m| &their_halves[m]);
            let mut external = entry_ids.clone();
            if let Some(m) = &a.from {
                external.extend(others[m].1.iter().map(|e| e.file_id));
            }
            external.extend(from.records.iter().map(|r| r.id));
            let id = parse_hex_id(&a.source_id).ok_or("bad id")?;
            let src = from.find(id).filter(|r| r.class == ENTITY_CLASS).ok_or_else(|| format!("{}: no entity {id:#x}", a.datafile))?;
            let boat;
            let src = match &a.travel {
                Some(to) => {
                    if !travel::is_boat(&src.name) {
                        return Err(format!("{} can't take anyone anywhere", src.name));
                    }
                    let game = crate::paths::game_dir();
                    let to = travel::find(&game, to)?;
                    let mut say = |t: String| {
                        let n = text::number(tag16, texts.len() as u16 + 1);
                        texts.insert(n, t);
                        n
                    };
                    let menu = [say("take the boat".into()), say(format!("travel to {}?", a.place.as_deref().map(str::trim).filter(|p| !p.is_empty()).unwrap_or(&to.name)))];
                    let (b, script) = travel::boat(&game, src, &to, menu, || {
                        next += 1;
                        if next > 0xFFFF { Err("too many new ids for one mod".to_string()) } else { Ok(base | (next - 1)) }
                    })?;
                    d.records.push(script);
                    boat = b;
                    &boat
                }
                None => src,
            };
            let mut c = src.clone();
            c.name = format!("{}_{name}_{:03}", src.name, k + 1);
            c.body = place(src, &a.matrix, [a.x, a.y, a.z])?;
            // Layer filters index the source cell's own table; they mean nothing in another cell.
            let foreign = a.datafile != df || edits.own.is_some() || a.from.is_some();
            if let Some(m) = &a.from {
                let tags = guests::tags(&src.body);
                if life_kind(src) == Some("ship") {
                    if edits.own.is_none() {
                        return Err(format!("{}: ships only sail on the Caribbean Sea or a map of your own", src.name));
                    }
                    let z = (m.clone(), guests::Guests::Ships);
                    if !zoo.contains(&z) {
                        zoo.push(z);
                    }
                } else if !tags.is_empty() {
                    if animal_tags.is_empty() {
                        let boot = Datafile::parse(&quest::read(&forge.with_file_name("DataPC.forge"), 0x800)?.1)?;
                        animal_tags = guests::tags(&boot.find(guests::ANIMAL_RULES).ok_or("no animal rules")?.body);
                    }
                    if life_kind(src) == Some("people") || tags.iter().any(|t| animal_tags.contains(t)) {
                        zoo_tags.entry(m.clone()).or_default().extend(tags.iter().copied());
                    }
                    if (life_kind(src) == Some("people") || tags.iter().any(|t| animal_tags.contains(t))) && !zoo.iter().any(|z| z.0 == *m && z.1 == guests::Guests::Life) {
                        if edits.own.is_none() {
                            return Err(format!("{}: animals and townspeople of another map only work on a map of your own", src.name));
                        }
                        zoo.push((m.clone(), guests::Guests::Life));
                    }
                }
            }
            // The Caribbean Sea's townspeople ask for kinds of person ("poor man", BuildTag 0xF24A3932) that the game's
            // "Retagger-SpawnRules-Civilian-ALL" turns into one character tag per city; neither the sea map nor a map of its
            // own (Cozumel's world) loads those. Measured for the 79 people of life.txt (examples/peopletags.rs, retag.rs,
            // loadertags.rs, 2026-12-18): 76 end in Havana's "Loader_Havana_Characters", the two "Caribean_Sailors" groups
            // (tag 0x8C6B7530) only in Nassau's, one asks for nothing loaded. That city's people come along.
            // Live 2026-12-18: three Havana townsfolk stood at their spots once the spots were walkable (in water: nobody).
            if matches!(a.from.as_deref(), None | Some("CaribbeanSea")) && edits.own.is_some() && life_kind(src) == Some("people") {
                let city = if guests::tags(&src.body).contains(&0x8C6B_7530) { "Nassau" } else { "Havana" };
                if !zoo.iter().any(|z| z.0 == city && z.1 == guests::Guests::Life) {
                    zoo.push((city.to_string(), guests::Guests::Life));
                }
            }
            // People and animals of a layer are there by day only, or by night only; on a map of its own, always.
            if a.step.is_some() || edits.own.is_some() && life_kind(src).is_some() {
                c.table_extra.clear();
            }
            if foreign && !c.table_extra.is_empty() {
                return Err(format!("{} belongs to a game layer of its own place and can only be copied there", src.name));
            }
            let inner = embedded_ids(&src.body, src.id, &external, dict);
            for old in std::iter::once(src.id).chain(inner.iter().copied()) {
                let new = base | next;
                next += 1;
                if next > 0xFFFF {
                    return Err("too many new ids for one mod".into());
                }
                replace_u64(&mut c.body, old, new);
                replace_u64(&mut c.prefix, old, new);
                if count_u64(&c.body, old) != 0 {
                    return Err("id remap failed".into());
                }
                if old == src.id {
                    c.id = new;
                }
            }
            if halves.of(id).is_some() {
                made.push((id, a, c.id));
            }
            // A pickup without an item of its own has nothing to give.
            if a.swap.is_empty() && a.quest.is_none() {
                own_collectible(&mut c.body);
            }
            always_spawn(&mut c.body);
            if let Some(model) = &a.ship {
                launch(&mut c.body, model, edits.own.is_some())?;
            }
            let mut swap = a.swap.iter().map(|(o, n)| Some((parse_hex_id(o)?, parse_hex_id(n)?))).collect::<Option<Vec<_>>>().ok_or("bad id")?;
            if let Some(q) = &a.quest {
                let mates: Vec<&QuestItem> = quests.iter().copied().filter(|o| o.goal == q.goal && o.uid != q.uid).collect();
                if q.finish && mates.iter().any(|o| o.finish) {
                    return Err("a goal can only have one delivery spot".into());
                }
                if q.finish && mates.is_empty() {
                    return Err(format!("\"{}\" is a delivery spot, but its goal has nothing to bring", q.name));
                }
                let after: Vec<u64> = if q.finish { mates.iter().map(|o| quest::item_id(tag16, o.uid)).collect() } else { vec![] };
                quest::fit_pickup(&mut c.body, quest::item_id(tag16, q.uid), &after, quest::spot_ids(tag16, q.goal))?;
                if let Some(look) = &q.look {
                    let look = parse_hex_id(look).ok_or("bad id")?;
                    if look != quest::LIGHT {
                        let e = entries.iter().find(|e| e.file_id == look).ok_or_else(|| format!("{}: this map doesn't have that object", q.name))?;
                        let raw = query::read_entry_bytes(forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?;
                        swap.extend(quest::looks(look, &Datafile::parse(&raw)?)?);
                    }
                }
            }
            for &(old, new) in &swap {
                if count_u64(&c.body, old) == 0 {
                    return Err(format!("{}: nothing refers to {old:#x}", src.name));
                }
                replace_u64(&mut c.body, old, new);
            }
            // Its own detail: a copy of each LODSelector it uses, under a new id, changed by set_detail.
            if let Some(mode) = &a.lod {
                let sels: Vec<u64> = from.records[1..].iter().filter(|r| r.class == crate::bf_assets::mesh::LOD_SELECTOR && count_u64(&c.body, r.id) > 0).map(|r| r.id).collect();
                // Nothing to change (spawners, or a model without levels): the copy keeps the source's.
                for old in sels {
                    let mut s = from.find(old).unwrap().clone();
                    let new = base | next;
                    next += 1;
                    if next > 0xFFFF {
                        return Err("too many new ids for one mod".into());
                    }
                    replace_u64(&mut s.body, old, new);
                    replace_u64(&mut s.prefix, old, new);
                    s.id = new;
                    s.name = format!("{}_{name}_lod{:03}", s.name, k + 1);
                    if foreign {
                        s.table_extra.clear();
                    }
                    set_detail(&mut s.body, mode).map_err(|e| format!("{}: {e}", src.name))?;
                    replace_u64(&mut c.body, old, new);
                    replace_u64(&mut c.prefix, old, new);
                    d.records.push(s);
                }
            }
            own_collision(&mut c.body);
            own_visibility(&mut c.body);
            // A guard walks its own copy of the route, moved along with it.
            let routes: HashSet<u64> = from.records[1..].iter().filter(|r| r.class == PATROL_PATH).map(|r| r.id).collect();
            let walks = named(src, &routes);
            if a.route.is_some() && walks.len() != 1 {
                return Err(format!("{} doesn't walk a route", src.name));
            }
            for old in walks {
                let path = from.find(old).unwrap();
                let mut p = path.clone();
                p.name = format!("{}_{name}_{:03}", path.name, k + 1);
                p.body = path_moved(path, &src.body, &c.body)?;
                for x in std::iter::once(old).chain(embedded_ids(&path.body, old, &external, dict)) {
                    let new = base | next;
                    next += 1;
                    if next > 0xFFFF {
                        return Err("too many new ids for one mod".into());
                    }
                    replace_u64(&mut p.body, x, new);
                    replace_u64(&mut p.prefix, x, new);
                    if x == old {
                        p.id = new;
                        replace_u64(&mut c.body, old, new);
                        replace_u64(&mut c.prefix, old, new);
                    }
                }
                if let Some(r) = &a.route {
                    p.body = route_body(p.id, r, || {
                        next += 1;
                        if next > 0xFFFF { Err("too many new ids for one mod".to_string()) } else { Ok(base | (next - 1)) }
                    })?;
                }
                d.records.push(p);
            }
            if foreign {
                // Everything the prop names that its own cell carries: shared records, and companion files.
                let inside: HashSet<u64> = from.records[1..].iter().filter(|r| r.class != ENTITY_CLASS && r.class != GRID_CELL_DATA_BLOCK && r.class != PATROL_PATH).map(|r| r.id).collect();
                let flags: BTreeMap<u64, u8> = companion_flags(&from.prefetch)?.into_iter().collect();
                let mut known = inside.clone();
                known.extend(flags.keys());
                let people: HashSet<u64> = from.records[1..].iter().filter(|r| r.class == ENTITY_CLASS && r.id != src.id && halves.of(id).is_none_or(|h| h.1 != r.id)).map(|r| r.id).collect();
                if let (Some(x), None) = (named(src, &people).first(), a.step) {
                    return Err(format!("{} works together with {} and can't be copied on its own yet", src.name, from.find(*x).map_or("another object", |r| r.name.as_str())));
                }
                let have: HashSet<u64> = companions(&d.prefetch)?.into_iter().collect();
                let mut seen = HashSet::new();
                let gone: HashSet<u64> = swap.iter().map(|s| s.0).collect();
                let mut todo = named(src, &known);
                todo.retain(|x| !gone.contains(x));
                while let Some(x) = todo.pop() {
                    if !seen.insert(x) {
                        continue;
                    }
                    if let Some(r) = from.find(x) {
                        todo.extend(named(r, &known));
                        if d.find(x).is_none() {
                            // Its layers are numbers in the other file's table, which is not here (null read at 0xA29403).
                            let mut r = r.clone();
                            r.table_extra.clear();
                            d.records.push(r);
                        }
                    }
                    if a.from.is_some() && edits.own.is_none() && flags.contains_key(&x) && !entry_ids.contains(&x) {
                        return Err(format!("{} needs files of its own map and can't be used on another one yet", src.name));
                    }
                    if let (Some(&f), false) = (flags.get(&x), have.contains(&x)) {
                        add_companion(&mut d.prefetch, x, f)?;
                    }
                }
            }
            // What was swapped in can be a file of its own (the object a pickup shows): ask for it the way the old one was.
            for &(old, new) in &swap {
                if entry_ids.contains(&new) && !companions(&d.prefetch)?.contains(&new) {
                    let f = companion_flags(&from.prefetch)?.into_iter().find(|x| x.0 == old).ok_or_else(|| format!("{}: {old:#x} is not a file it loads", src.name))?;
                    add_companion(&mut d.prefetch, new, f.1)?;
                }
            }
            if let Some((m, s)) = a.step {
                let step = &edits.missions[m].steps[s];
                let victim = match a.mark {
                    Some(k) => Some(*marked.get(&k).ok_or("a guard of a quest is missing")?),
                    None => None,
                };
                let who = match &step.what {
                    mission::What::Kill { who, .. } if !who.trim().is_empty() => {
                        let n = text::number(tag16, texts.len() as u16 + 1);
                        texts.insert(n, who.trim().to_string());
                        n
                    }
                    _ => u32::MAX,
                };
                watched.entry((m, s)).or_default().push((mission::fit(&mut c.body, c.id, step, victim, who)?, victim));
            } else if let Some(k) = a.mark {
                marked.insert(k, mission::name(&mut c.body, c.id).map_err(|_| format!("{} can't be the target of a quest", src.name))?);
            }
            insert_ref(&mut d.records[0], c.id)?;
            // Entities sit together in the file: next to the source, or before the first shared record.
            let at = match d.records.iter().position(|r| r.id == id) {
                Some(i) if !foreign => i + 1,
                _ => d.records.iter().position(|r| r.class == ENTITY_CLASS).unwrap_or(1),
            };
            d.records.insert(at, c);
        }
        // A copied solid half holds on to the copy of its drawn half, not to the game's own.
        for &(id, a, copy) in &made {
            let old = a.from.as_ref().map_or(&halves, |m| &their_halves[m]).of(id).map_or(0, |h| h.1);
            let r = d.find_mut(copy).unwrap();
            if count_u64(&r.body, old) == 0 {
                continue;
            }
            let mate = made.iter().find(|m| m.0 == old && m.1.matrix == a.matrix && (m.1.x, m.1.y, m.1.z) == (a.x, a.y, a.z));
            replace_u64(&mut r.body, old, mate.ok_or_else(|| format!("{}: its other half is missing", r.name))?.2);
        }
        log.push(format!("{df}: {} moved, {} added, {} removed, records {} -> {}", w.moves.len(), w.adds.len(), w.hides.len(), retail.records.len(), d.records.len()));
        cells.push((e, d));
    }
    lap!("objects");
    let mut parts = Vec::new();
    if let Some(o) = &edits.own {
        cells.extend(blank.into_values());
        let mut animals = Vec::new();
        for (m, _) in &zoo {
            if !others.contains_key(m) {   // the city whose people the Caribbean Sea's townsfolk ask for
                let f = forge.with_file_name(format!("DataPC_{m}.forge"));
                let e = query::load_entries(&f).map_err(|e| e.to_string())?.entries;
                others.insert(m.clone(), (f, e));
            }
        }
        for (m, who) in &zoo {
            let (f, es) = &others[m];
            let e = es.iter().find(|e| e.info.type_hash == newmap::WORLD).ok_or_else(|| format!("{m}: no world file"))?;
            animals.push((Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)?, *who, zoo_tags.get(m).cloned().unwrap_or_default()));
        }
        lap!("own: animals");
        let (files, part) = newmap::finish(forge, &entries, &others, std::mem::take(&mut cells), o, &animals, tag16, name, &mut log)?;
        lap!("own: finish");
        out.extend(files);
        parts.push(part);
        // Without the old island its shallow water has no place in the sea either.
        if (edits.ground.flood.is_some() || o.land == newmap::Land::Sea) && newmap::clear_sea(&mut out)? {
            log.push("the old island's shallow water and foam are out of the sea".into());
        }
        // The rocks are gone, so even on unchanged ground the grass that stood on them has to come down.
        if o.land != newmap::Land::Island && !edits.ground.is_empty() {
            log.push("ground brushes left out: a sea map has no ground of its own to shape (use an island map)".into());
        }
        if o.land == newmap::Land::Island {
            // A blank sea floor reaches every spot of the map's box: near tiles go where there are none.
            if edits.ground.flood.is_some() {
                let (mut lo, mut hi) = ([f32::MAX; 2], [f32::MIN; 2]);
                for e in out.iter().filter(|e| e.type_hash == GRID_CELL_DATA_BLOCK && e.name.starts_with("Cell")) {
                    for r in Datafile::parse(&e.stored)?.records.iter().filter(|r| r.class == ENTITY_CLASS) {
                        let (Some(s), Ok(p)) = (crate::ground::tile_size(&r.name), crate::ground::position(&r.body)) else { continue };
                        for k in 0..2 {
                            lo[k] = lo[k].min(p[k] - s / 2.0);
                            hi[k] = hi[k].max(p[k] + s / 2.0);
                        }
                    }
                }
                let n = crate::tiles::grow(&mut out, lo, hi, crate::ids::base(crate::ids::Space::World, tag16) | 0xC000)?;
                log.push(format!("{n} new ground tiles (x {}..{}, y {}..{})", lo[0], hi[0], lo[1], hi[1]));
            }
            lap!("own: tiles");
            crate::paint::CARRY.lock().map_err(|_| "paint: lock")?.clear();
            crate::paint::PROXIES.lock().map_err(|_| "paint: lock")?.clear();
            crate::paint::SETS.lock().map_err(|_| "paint: lock")?.clear();
            let mine: Vec<usize> = (0..out.len()).filter(|&i| [GRID_CELL_DATA_BLOCK, crate::terrain::TERRAIN_CHUNK_MESH].contains(&out[i].type_hash) || out[i].type_hash == TEXTURE_MAP && !edits.ground.paint.is_empty() && crate::paint::needs(&out[i].name)).collect();
            let mut files = mine.iter().map(|&i| Datafile::parse(&out[i].stored)).collect::<Result<Vec<_>, _>>()?;
            log.push(format!("{} pieces of ground in another shape", crate::ground::reshape(&mut files, &edits.ground, crate::ids::base(crate::ids::Space::World, tag16))?));
            for (i, d) in mine.into_iter().zip(files) {
                out[i].stored = d.serialize();
            }
            let far: Vec<_> = std::mem::take(&mut *crate::paint::CARRY.lock().map_err(|_| "paint: lock")?);
            let have: BTreeSet<u64> = out.iter().map(|e| e.file_id).collect();
            let far: Vec<_> = far.into_iter().filter(|e| !have.contains(&e.file_id)).collect();
            if !far.is_empty() {
                // Under ids of their own, as carry() does for the same reason: a file in a mod forge replaces the file
                // of that id in every world (Principe's own ground would take these copies).
                let room = crate::ids::base(crate::ids::Space::Files, tag16) | 0xFF00;
                let map: BTreeMap<u64, u64> = far.iter().enumerate().map(|(n, e)| (e.file_id, room | n as u64)).collect();
                if map.values().any(|v| have.contains(v)) {
                    return Err("ground textures: no free ids".into());
                }
                let mf = Low16::of(map.keys());
                for e in out.iter_mut().filter(|e| e.type_hash == crate::terrain::TERRAIN_CHUNK_MESH || e.type_hash == GRID_CELL_DATA_BLOCK) {
                    let mut d = Datafile::parse(&e.stored)?;
                    if companion_flags(&d.prefetch)?.iter().any(|c| map.contains_key(&c.0)) {
                        rename_files_f(&mut d, &map, false, &mf)?;
                        e.stored = d.serialize();
                    }
                }
                let px: Vec<_> = std::mem::take(&mut *crate::paint::PROXIES.lock().map_err(|_| "paint: lock")?);
                let mut sets: Vec<crate::datafile::Record> = std::mem::take(&mut *crate::paint::SETS.lock().map_err(|_| "paint: lock")?);
                sets.sort_by_key(|r| r.id);
                sets.dedup_by_key(|r| r.id);
                let set_map: BTreeMap<u64, u64> = sets.iter().enumerate().map(|(n, r)| (r.id, room | 0x80 | n as u64)).collect();
                if set_map.values().any(|v| have.contains(v)) {
                    return Err("ground texture sets: no free ids".into());
                }
                let mut added = 0;
                for e in out.iter_mut().filter(|e| e.type_hash == GRID_CELL_DATA_BLOCK && e.name.starts_with("Cell")) {
                    let mut d = Datafile::parse(&e.stored)?;
                    let Some(r) = d.records.iter_mut().find(|r| r.class == crate::tiles::PROXY_TEXTURES) else { continue };
                    for (t, entry) in px.iter().filter(|p| far.iter().any(|f| f.file_id == p.0)) {
                        crate::tiles::proxy_add(&mut r.body, entry, map[t])?;
                        added += 1;
                    }
                    e.stored = d.serialize();
                    break;
                }
                // and the materials point at them
                if !set_map.is_empty() {
                    for e in out.iter_mut().filter(|e| e.type_hash == crate::terrain::TERRAIN_CHUNK_MESH || e.type_hash == GRID_CELL_DATA_BLOCK) {
                        let mut d = Datafile::parse(&e.stored)?;
                        if !companion_flags(&d.prefetch)?.iter().any(|c| map.values().any(|v| *v == c.0)) {
                            continue;
                        }
                        let mut used = BTreeSet::new();
                        for r in d.records.iter_mut().filter(|r| r.class == crate::paint::MATERIAL) {
                            for (&o, &nw) in &set_map {
                                if r.body.windows(8).any(|w| w == o.to_le_bytes()) {
                                    replace_u64(&mut r.body, o, nw);
                                    used.insert(o);
                                }
                            }
                        }
                        // the layers' texture sets, under ids of their own, in the file of the materials that use them
                        // (as Principe keeps them: in each ground piece's own file)
                        for sr in sets.iter().filter(|r| used.contains(&r.id)) {
                            let new = set_map[&sr.id];
                            if d.records.iter().any(|x| x.id == new) {
                                continue;
                            }
                            let mut sr = sr.clone();
                            sr.id = new;
                            sr.body[1..9].copy_from_slice(&new.to_le_bytes());
                            for (&o, &nw) in &map {
                                replace_u64(&mut sr.body, o, nw);
                            }
                            d.records.push(sr);
                        }
                        e.stored = d.serialize();
                    }
                }
                let n = far.len();
                log.push(format!("{added} far-away pictures and {} texture sets for them", set_map.len()));
                for mut e in far {
                    let new = map[&e.file_id];
                    let mut d = Datafile::parse(&e.stored)?;
                    let r = d.records.first_mut().filter(|r| r.class == TEXTURE_MAP && r.id == e.file_id).ok_or_else(|| format!("{}: unexpected layout", e.name))?;
                    r.id = new;
                    r.body[1..9].copy_from_slice(&new.to_le_bytes());
                    e.stored = d.serialize();
                    e.file_id = new;
                    e.name = format!("{}_{name}", e.name);
                    out.push(e);
                }
                log.push(format!("{n} ground textures of another map came along"));
            }
            lap!("own: reshape");
        }
        let solid = out.iter().filter(|e| e.type_hash == GRID_CELL_DATA_BLOCK).filter_map(|e| Datafile::parse(&e.stored).ok()).find_map(|d| d.records.iter().find(|r| crate::ground::is_solid(r)).map(|r| r.body.clone()));
        let ground = solid.filter(|_| o.land == newmap::Land::Island).map(|b| crate::ground::Ground::read(&b)).transpose()?;
        lap!("own: solid");
        newmap::sail(&mut out, &|x, y| ground.as_ref().and_then(|g| g.height(x, y)).or_else(|| o.shores.iter().any(|c| (x - c[0]).hypot(y - c[1]) < c[2]).then_some(10.0)), o.start, tag16)?;
        lap!("own: sail");
        // The map screen: without a table for this world it stayed on its loading picture (crate::mapscreen). Its
        // pictures are drawn from the ground: sea see-through, beach, then greens darkening with height.
        let place = forge.file_stem().and_then(|s| s.to_str()).and_then(|s| s.strip_prefix("DataPC_")).ok_or("the base forge's name")?;
        let height = |x: f32, y: f32| ground.as_ref().and_then(|g| g.height(x, y)).or_else(|| o.shores.iter().any(|c| (x - c[0]).hypot(y - c[1]) < c[2]).then_some(10.0));
        // the pictures' box: an island map's 512 m; a sea map's reaches its farthest shore, in steps of 64 m
        let half = if o.land == newmap::Land::Island { 256.0 } else { o.shores.iter().map(|c| c[0].abs().max(c[1].abs()) + c[2]).fold(256.0f32, f32::max).div_euclid(64.0) * 64.0 + 64.0 };
        let paint = |_lv: u32, tx: u32, ty: u32, side: u32| crate::mapscreen::picture(tx, ty, side, half, &height);
        let title = o.title.clone().filter(|t| !t.trim().is_empty()).unwrap_or_else(|| name.chars().enumerate().fold(String::new(), |mut a, (i, c)| { if i > 0 && c.is_uppercase() { a.push(' ') } a.push(c); a }));
        let title_n = text::number(tag16, texts.len() as u16 + 1);
        texts.insert(title_n, title.trim().to_string());
        if let Some(f) = crate::mapscreen::settings_file(&crate::paths::game_dir(), tag16, name, place, newmap::FREE_WORLDS[0].1, title_n, half, &paint, &mut log)? {
            out.extend(f);
        }
        lap!("own: map screen");
    } else if !edits.ground.is_empty() {
        return Err("the ground can only be shaped on a map of your own".into());
    } else if mode == Companions::Embed {
        out.extend(carry(forge, &entries, &Lent::new(), &mut cells, base, name, false, &mut log)?);
    }
    for (e, d) in cells {
        let df = &e.info.name;
        if companions(&d.prefetch)?.windows(2).any(|w| w[0] >= w[1]) {
            return Err(format!("{df}: file list out of order"));
        }
        let stored = d.serialize();
        let back = read_datafile(&stored)?;
        if back.len() != d.records.len() || back.iter().zip(&d.records).any(|(a, b)| a.id != b.id || a.body != b.body) {
            return Err(format!("{df}: round trip failed"));
        }
        out.push(crate::forgeout::OutEntry { file_id: e.file_id, type_hash: e.info.type_hash, name: df.to_string(), stored });
    }
    lap!("own map");
    let path = out_root.join("Mods").join(name).join(format!("DataPC_{name}.forge"));
    let mut meta = None;
    // The game reads quests, their items and the time of day (a quest too) once, when it starts. The editor compares this
    // number to know whether another map can come in without a restart (asi/swap_game.inl).
    let mut at_start = String::new();
    if !quests.is_empty() {
        let (files, p) = quest::pack(&crate::paths::game_dir(), tag16, name, &quests, &edits.goals)?;
        log.push(format!("{} quest items, {} goals", quests.len(), edits.goals.len()));
        at_start += &files.iter().map(|f| format!("{:x} {} ", f.file_id, crate::hashes::crc32_of(&f.stored))).collect::<String>();
        out.extend(files);
        parts.extend(p);
    }
    if !edits.missions.is_empty() {
        let mut say = |t: &str| {
            let n = text::number(tag16, texts.len() as u16 + 1);
            texts.insert(n, t.to_string());
            n
        };
        let item = |uid: u16| quest::item_id(tag16, uid);
        out.push(mission::file(&crate::paths::game_dir(), tag16, &edits.missions, &|m, s| watched.get(&(m, s)).cloned().unwrap_or_default(), &item, edits.own.as_ref().is_some_and(|o| o.sky.haze.is_some()), &mut say)?);
        at_start += &format!("{} {}", serde_json::to_string(&edits.missions).map_err(|e| e.to_string())?, crate::hashes::crc32_of(&out.last().unwrap().stored));
        log.push(format!("{} quests", edits.missions.len()));
    }
    if !texts.is_empty() {
        let (files, p) = text::pack(&crate::paths::game_dir(), tag16, name, &texts)?;
        log.push(format!("{} texts", texts.len()));
        out.extend(files);
        parts.push(p);
    }
    if !parts.is_empty() {
        let (pack, m) = quest::content_pack(&crate::paths::game_dir(), tag16, name, &parts)?;
        out.push(pack);
        meta = Some(m);
    }
    log.push(format!("at start: {}", if at_start.is_empty() { "none".into() } else { format!("{:08x}", crate::hashes::crc32(&at_start)) }));
    if edits.own.is_some() {
        log.push(format!("{} looks that are files of their own left the place that is always loaded, which lists them now", newmap::looks_once(&mut out)?));
    }
    let n = crate::forgeout::write_forge_meta(&path, &crate::paths::game_dir(), &out, meta.as_deref())?;
    log.push(format!("{}: {n} bytes", path.display()));
    lap!("written");
    log.push(format!("time (s, running total): {}", times.join(", ")));
    Ok(log)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_route_is_as_long_as_the_games() {
        let r = |round, wait| Route { points: vec![[1.0, 2.0, 3.0, wait], [5.0, 2.0, 3.0, 0.0]], round };
        // Retail: 212 bytes for two points that both have one direction.
        assert_eq!(route_body(7, &r(false, 0.0), || Ok(9)).unwrap().len(), 212 - 48);
        assert_eq!(route_body(7, &r(true, 5.0), || Ok(9)).unwrap().len(), 212 - 24 + 8);
    }

    #[test]
    fn a_ship_placement_takes_another_model() {
        let mut b = vec![7u8; 20];
        b.extend(crate::hashes::crc32("BuildTag").to_le_bytes());
        b.extend([1, 2, 3, 4, 9, 9]);
        launch(&mut b, "NAV_MOW_SFleet_Rank01", false).unwrap();
        assert_eq!(build_tags(&b), [(24, 0x39D3_8A2F)]);
        assert_eq!((&b[..20], &b[28..]), (&[7u8; 20][..], &[9u8, 9][..]));
        assert!(launch(&mut b, "NAV_MOW_SFleet_Rank09", false).is_err());
    }

    #[test]
    fn typed_values_are_not_ids() {
        let Ok(dict) = Dictionary::load(&crate::paths::hashes_hl()) else { return };
        let (entity, class) = (crate::hashes::crc32("Entity") as u64, crate::hashes::crc32("BuildTag"));
        let mut b = vec![0xFFu8; HEADER + 1];
        for id in [0x1_0000_0000u64, 0x1_0000_0000 | entity, 0xB_E767_8164] {
            b.extend(id.to_le_bytes());
            b.extend(class.to_le_bytes());
        }
        b.extend([0xFF; 4]);
        assert_eq!(embedded_ids(&b, 1, &HashSet::new(), &dict), BTreeSet::from([0xB_E767_8164]));
    }

    #[test]
    fn ids_that_lead_elsewhere_are_not_read_one_byte_off() {
        let Ok(dict) = Dictionary::load(&crate::paths::hashes_hl()) else { return };
        let mut b = vec![0u8; HEADER + 1];
        b.extend(0xB_6B27_FF8Fu64.to_le_bytes());
        b.push(0);
        b.extend(crate::hashes::crc32("BuildTag").to_le_bytes());
        b.extend([0xFF; 4]);
        assert_eq!(embedded_ids(&b, 1, &HashSet::new(), &dict).len(), 1);
        assert_eq!(embedded_ids(&b, 1, &HashSet::from([0xB_6B27_FF8F]), &dict), BTreeSet::new());
    }
}

#[cfg(test)]
mod detail_tests {
    use super::set_detail;
    fn selector(levels: &[(u64, f32)]) -> Vec<u8> {
        let mut b = vec![1u8];
        b.extend(0x1234u64.to_le_bytes()); b.extend(crate::bf_assets::mesh::LOD_SELECTOR.to_le_bytes()); b.extend(0u32.to_le_bytes()); b.push(0);
        for i in 0..5 {
            let (m, d) = levels.get(i).copied().unwrap_or((0, 160.0 * (i as f32 - 2.0)));
            b.extend((0x9000 + i as u64).to_le_bytes()); b.extend(crate::bf_assets::mesh::LOD_DESCRIPTOR.to_le_bytes());
            b.push(if m == 0 { 3 } else { 1 }); b.push(0); b.extend(m.to_le_bytes());
            b.extend(d.to_le_bytes()); b.extend(0f32.to_le_bytes()); b.extend(0u32.to_le_bytes()); b.push(0);
        }
        b
    }
    fn read(b: &[u8]) -> Vec<(u64, f32)> {
        (0..5).map(|i| { let o = 18 + 35 * i; (u64::from_le_bytes(b[o + 14..o + 22].try_into().unwrap()), f32::from_le_bytes(b[o + 22..o + 26].try_into().unwrap())) }).collect()
    }
    #[test]
    fn detail_modes() {
        let base = selector(&[(0xA, 20.0), (0xB, 40.0), (0xC, 80.0)]);
        let mut f = base.clone(); set_detail(&mut f, "full").unwrap();
        assert_eq!(read(&f)[..3], [(0xA, 80.0), (0xB, 80.0), (0xC, 80.0)]);
        let mut l = base.clone(); set_detail(&mut l, "low").unwrap();
        assert_eq!(read(&l)[..3], [(0xC, 20.0), (0xC, 40.0), (0xC, 80.0)]);
        let mut x = base.clone(); set_detail(&mut x, "far2").unwrap();
        assert_eq!(read(&x)[..3], [(0xA, 40.0), (0xB, 80.0), (0xC, 160.0)]);
        assert!(set_detail(&mut base.clone(), "huge").is_err());
    }
}
