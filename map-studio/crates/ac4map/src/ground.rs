//! The shape of a map's hilly ground: heights on a 2 m grid, read from its collision and written back into everything
//! that shows it or stands on it.
//!
//! On Cozumel (`work/ter/quads.py`, `colcmp.py`): the solid ground is 18,029 whole squares of 2 m, each two triangles,
//! and the near tiles have the same corners at the same heights, all of them. The far tiles show the same with fewer.

use std::collections::{BTreeMap, BTreeSet};

use serde::{Deserialize, Serialize};

use crate::datafile::{Datafile, Record};
use crate::entity::ENTITY_CLASS;
use crate::modmap::BOUNDING_VOLUME;
use crate::mopp;
use crate::terrain::TERRAIN_CHUNK_MESH;

const NAV_MESH: u32 = 0x0B4C_E0E0;
pub const MESH_SHAPE: u32 = 0xB22B_3E61;
/// Metres between two points.
pub const STEP: f32 = 2.0;
/// Entity bodies: 13 bytes of header, a byte, then the matrix with the position in its last row.
const POSITION: usize = 14 + 48;
const VERTEX: usize = 20;
const VERTICES: usize = 0x8E;
/// A corner's fourth number, -128 or 128 in the game's own tiles. Its sign is the sign of the other three, and ours are
/// all written negative. (With 128 the tile hangs mirrored in the air.)
const MINUS: [u8; 2] = (-128i16).to_le_bytes();
/// Bytes after a tile's triangles, the lowest byte of its corner count among them (at 0x1C).
const TILE_END: usize = 122;

/// A point of the grid: metres are [`STEP`] times this.
pub type At = (i32, i32);

#[derive(Debug, Clone, Default, PartialEq, Serialize, Deserialize)]
pub struct GroundEdits {
    /// New heights, in metres above the sea.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub heights: Vec<(i32, i32, f32)>,
    /// Squares to take away, by their lowest corner.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub holes: Vec<At>,
    /// Squares to add. All four corners need a height.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub fills: Vec<At>,
    /// Touches of the paint brush, in order.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub paint: Vec<crate::paint::Dab>,
    /// A blank sea floor: every height of the map's ground set to this (metres, below the sea) before anything else,
    /// so new islands are made from nothing. The ground keeps its squares and tiles, so all of it can be shaped.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub flood: Option<f32>,
    /// Touches of the shaping brushes (the in-game editor's), in order; worked out before `heights`.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub sculpt: Vec<Stroke>,
    /// Squares a tunnel runs through: (square, floor, roof) in metres. Ground there that would cut through the tunnel
    /// (above its floor) is lifted over its roof, so a hill raised over a tunnel buries it and leaves it open inside.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub tunnels: Vec<(i32, i32, f32, f32)>,
    /// Squares in front of a tunnel's open end: (square, floor). Ground there is cut down to the floor so the mouth
    /// stays open even when a hill is raised over it.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub mouths: Vec<(i32, i32, f32)>,
}

/// One touch of a shaping brush. `op`: raise / lower (by `strength` metres in the middle), flatten (towards `level`,
/// `strength` 0..1 of the way), smooth (towards the mean of the four neighbours), land (new ground up to `level`:
/// squares that are missing are added where all four corners then have a height).
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize)]
pub struct Stroke {
    pub x: f32,
    pub y: f32,
    pub radius: f32,
    pub strength: f32,
    pub op: String,
    #[serde(default)]
    pub level: f32,
}

/// Rolling noise in 0..1 (two sizes of bumps, 24 m and 9 m), the same at a point every time: shaping brushes use it so a
/// hill comes out uneven like the island's own. The in-game editor (asi Noise2) works it out the same way.
pub fn noise(x: f32, y: f32) -> f32 {
    fn lattice(i: i32, j: i32) -> f32 {
        let h = ((i as u32).wrapping_mul(73_856_093) ^ (j as u32).wrapping_mul(19_349_663)).wrapping_mul(2_654_435_761);
        (h >> 8) as f32 / 16_777_216.0
    }
    fn value(x: f32, y: f32) -> f32 {
        let (fx, fy) = (x.floor(), y.floor());
        let (i, j, u, v) = (fx as i32, fy as i32, x - fx, y - fy);
        let (u, v) = (u * u * (3.0 - 2.0 * u), v * v * (3.0 - 2.0 * v));
        let a = lattice(i, j) + (lattice(i + 1, j) - lattice(i, j)) * u;
        let b = lattice(i, j + 1) + (lattice(i + 1, j + 1) - lattice(i, j + 1)) * u;
        a + (b - a) * v
    }
    0.65 * value(x / 24.0, y / 24.0) + 0.35 * value(x / 9.0 + 17.0, y / 9.0 - 5.0)
}

/// How much of a touch lands at `d` metres from its middle: all of it in the middle, none at the rim, smooth between.
pub fn falloff(d: f32, radius: f32) -> f32 {
    let t = (1.0 - d / radius.max(0.01)).clamp(0.0, 1.0);
    t * t * (3.0 - 2.0 * t)
}

impl GroundEdits {
    pub fn is_empty(&self) -> bool {
        *self == Self::default()
    }
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Square {
    /// Cut from the low corner to the high one, or the other way.
    pub rising: bool,
    pub material: u8,
}

#[derive(Debug, Clone, Default)]
pub struct Ground {
    pub z: BTreeMap<At, f32>,
    pub squares: BTreeMap<At, Square>,
    /// Shaped live by the in-game editor: the collision tree is built tall.
    pub live: bool,
}
/// Heights the in-game editor may shape live ground between (metres).
pub const LIVE_LOW: f32 = -60.0;
pub const LIVE_HIGH: f32 = 160.0;

struct Reader<'a>(&'a [u8], usize);
impl<'a> Reader<'a> {
    fn take(&mut self, n: usize) -> Result<&'a [u8], String> {
        let b = self.0.get(self.1..self.1.checked_add(n).ok_or("too long")?).ok_or("ground collision is cut short")?;
        self.1 += n;
        Ok(b)
    }
    fn n(&mut self) -> Result<usize, String> {
        Ok(u32::from_le_bytes(self.take(4)?.try_into().unwrap()) as usize)
    }
}

/// Where things stand in a `MeshShape` body: the search tree, what lies between it and the points, what comes after the
/// triangles' materials.
struct Shape<'a> {
    points: Vec<[f32; 3]>,
    triangles: Vec<[u16; 3]>,
    materials: &'a [u8],
    head: &'a [u8],
    flags: &'a [u8],
    tail: &'a [u8],
}

fn shape(b: &[u8]) -> Result<Shape<'_>, String> {
    let mut r = Reader(b, 0);
    let head = r.take(17)?;
    let n = r.n()?;
    r.take(n + 16)?;
    let flags = r.take(2)?;
    let n = r.n()?;
    let points = r.take(n * 12)?.chunks(12).map(|c| std::array::from_fn(|k| f32::from_le_bytes(c[4 * k..4 * k + 4].try_into().unwrap()))).collect();
    let n = r.n()?;
    let triangles = r.take(n * 2)?.chunks_exact(6).map(|c| std::array::from_fn(|k| u16::from_le_bytes([c[2 * k], c[2 * k + 1]]))).collect();
    let n = r.n()?;
    let materials = r.take(n)?;
    let tail = &b[r.1..];
    if tail.len() < 32 {
        return Err("ground collision is cut short".into());
    }
    Ok(Shape { points, triangles, materials, head, flags, tail })
}

/// Points and triangles of any `MeshShape`.
pub fn solid_mesh(b: &[u8]) -> Result<(Vec<[f32; 3]>, Vec<[u16; 3]>), String> {
    let s = shape(b)?;
    if s.triangles.iter().flatten().any(|&i| i as usize >= s.points.len()) {
        return Err("collision names a point it doesn't have".into());
    }
    Ok((s.points, s.triangles))
}

/// The collision materials a ground's solid names, in the order its triangles number them: each is a
/// `MeshShapeTriangleMaterialData` (0x8F8039AF) after the triangle list, two bytes and then the id of an `ACGA_*`
/// material (class 0x74F7311D; Cozumel: Sand 0x1917A2A8, Pebbles 0x1917A298, Mud 0x1917A296, Veg_Grass_Long
/// 0x1917A286, embedded in the same cell file as the solid). That material is what footsteps (and landing) sound like.
pub fn solid_materials(b: &[u8]) -> Vec<u64> {
    let Ok(s) = shape(b) else { return vec![] };
    let h = 0x8F80_39AFu32.to_le_bytes();
    (0..s.tail.len().saturating_sub(14)).filter(|&k| s.tail[k..k + 4] == h).map(|k| u64::from_le_bytes(s.tail[k + 6..k + 14].try_into().unwrap())).collect()
}

/// Which collision material each paint kind walks like (ids as in `solid_materials`; first one the solid has wins).
const STEP_SOUND: [(&str, &[u64]); 19] = [
    ("sand", &[0x1917_A2A8]),
    ("roughsand", &[0x1917_A2A8]),
    ("wetsand", &[0x1917_A2A8]),
    ("mud", &[0x1917_A296]),
    ("dirt", &[0x1917_A298]),
    ("rock", &[0x1917_A2AE, 0x1917_A2AA, 0x1917_A298]),
    ("moss", &[0x1917_A286, 0x1917_A288]),
    ("leaves", &[0x1917_A28A, 0x1917_A286]),
    // the kinds from other islands (paint.rs FOREIGN)
    ("eroded", &[0x1917_A27A, 0x1917_A2AE, 0x1917_A298]),
    ("pleaves", &[0x1917_A28A, 0x1917_A286]),
    ("psand", &[0x1917_A2A8]),
    ("pwetsand", &[0x1917_A2A8]),
    ("swampmoss", &[0x1917_A296, 0x1917_A286]),
    ("moss2", &[0x1917_A286, 0x1917_A288]),
    ("lawn", &[0x1917_A288, 0x1917_A286]),
    ("gravel", &[0x1917_A298, 0x1917_A27A]),
    ("jungleleaves", &[0x1917_A28A, 0x1917_A286]),
    ("cliff", &[0x1917_A2AA, 0x1917_A2AE, 0x1917_A298]),
    ("darkrock", &[0x1917_A2AA, 0x1917_A2AE, 0x1917_A298]),
];

/// Whether a record is the solid half of a map's ground.
pub fn is_solid(r: &Record) -> bool {
    r.class == MESH_SHAPE && r.name.contains("_Terrain_") && r.name.contains("_LargeMesh_")
}

impl Ground {
    pub fn read(body: &[u8]) -> Result<Self, String> {
        let s = shape(body)?;
        let mut g = Ground::default();
        let on = |p: &[f32; 3]| -> Result<At, String> {
            let (x, y) = ((p[0] / STEP).round(), (p[1] / STEP).round());
            if (x * STEP - p[0]).abs() > 0.001 || (y * STEP - p[1]).abs() > 0.001 {
                return Err("this ground is not on a 2 m grid".into());
            }
            Ok((x as i32, y as i32))
        };
        let mut half: BTreeMap<At, (At, u8)> = BTreeMap::new();
        for (t, &material) in s.triangles.iter().zip(s.materials) {
            let mut c = [(0, 0); 3];
            for (c, &i) in c.iter_mut().zip(t) {
                let p = s.points.get(i as usize).ok_or("ground collision: no such point")?;
                *c = on(p)?;
                g.z.insert(*c, p[2]);
            }
            let low = (c.iter().map(|c| c.0).min().unwrap(), c.iter().map(|c| c.1).min().unwrap());
            let without = [(0, 0), (1, 0), (0, 1), (1, 1)].into_iter().find(|d| !c.contains(&(low.0 + d.0, low.1 + d.1))).ok_or("ground collision: an odd triangle")?;
            match half.remove(&low) {
                None => { half.insert(low, (without, material)); }
                Some((other, m)) if other.0 != without.0 && other.1 != without.1 => {
                    g.squares.insert(low, Square { rising: without.0 != without.1, material: m });
                }
                _ => return Err("ground collision: two grounds above each other".into()),
            }
        }
        if !half.is_empty() || g.squares.is_empty() {
            return Err("this ground is not made of whole squares".into());
        }
        Ok(g)
    }

    /// The blank sea floor falls away from the land: flat at the floor for `SHELF` m out from any land, then down by
    /// `SLOPE` m a metre to `ABYSS`. A floor flat at the same depth everywhere showed through the water as one pale
    /// sheet with straight edges where the ground's box ended (in game 2026-12-17); falling away, the shallows ring the
    /// islands and the box edge lies deep. Only points still at (or below) the floor are lowered. Distances are
    /// chamfer distances over the grid (1 and 1.41 steps), good to a few percent.
    fn shelf(&mut self, f: f32) -> Vec<At> {
        const SHELF: f32 = 14.0;
        const SLOPE: f32 = 0.6;
        const ABYSS: f32 = -45.0;
        let (x0, x1) = (self.z.keys().map(|p| p.0).min().unwrap_or(0), self.z.keys().map(|p| p.0).max().unwrap_or(0));
        let (y0, y1) = (self.z.keys().map(|p| p.1).min().unwrap_or(0), self.z.keys().map(|p| p.1).max().unwrap_or(0));
        let (w, h) = ((x1 - x0 + 1) as usize, (y1 - y0 + 1) as usize);
        let mut d = vec![f32::INFINITY; w * h];
        for (&(x, y), &z) in &self.z {
            if z > f + 0.5 {
                d[(y - y0) as usize * w + (x - x0) as usize] = 0.0;
            }
        }
        const N: [(i32, i32, f32); 4] = [(-1, 0, 1.0), (0, -1, 1.0), (-1, -1, 1.414), (1, -1, 1.414)];
        for pass in 0..2 {
            let flip = |i: usize, n: usize| if pass == 0 { i } else { n - 1 - i };
            for j in 0..h {
                let y = flip(j, h) as i32;
                for i in 0..w {
                    let x = flip(i, w) as i32;
                    let mut best = d[y as usize * w + x as usize];
                    for &(dx, dy, c) in &N {
                        let (dx, dy) = if pass == 0 { (dx, dy) } else { (-dx, -dy) };
                        let (nx, ny) = (x + dx, y + dy);
                        if nx >= 0 && ny >= 0 && (nx as usize) < w && (ny as usize) < h {
                            best = best.min(d[ny as usize * w + nx as usize] + c);
                        }
                    }
                    d[y as usize * w + x as usize] = best;
                }
            }
        }
        let mut changed = vec![];
        for (&(x, y), z) in self.z.iter_mut() {
            let far = d[(y - y0) as usize * w + (x - x0) as usize] * STEP;
            let want = if far.is_finite() { (f - (far - SHELF).max(0.0) * SLOPE).max(ABYSS) } else { ABYSS };
            if *z <= f + 0.01 && want < *z {
                *z = want;
                changed.push((x, y));
            }
        }
        changed
    }

    /// The changed ground, with every point whose surroundings look different.
    pub fn apply(&mut self, e: &GroundEdits) -> Result<BTreeSet<At>, String> {
        let mut touched = BTreeSet::new();
        if let Some(f) = e.flood {
            if !f.is_finite() || f.abs() > 100.0 {
                return Err("the sea floor is out of reach".into());
            }
            // every point of the ground's whole box (also inside the holes the rocks left) at the floor, and every square
            // of it filled in, so the floor is whole and every later touch starts from the same smooth bottom
            let (x0, x1) = (self.z.keys().map(|p| p.0).min().unwrap_or(0), self.z.keys().map(|p| p.0).max().unwrap_or(0));
            let (y0, y1) = (self.z.keys().map(|p| p.1).min().unwrap_or(0), self.z.keys().map(|p| p.1).max().unwrap_or(0));
            let like = self.squares.values().next().map_or(0, |q| q.material);
            for x in x0..=x1 {
                for y in y0..=y1 {
                    self.z.insert((x, y), f);
                    touched.insert((x, y));
                    if x < x1 && y < y1 {
                        self.squares.entry((x, y)).or_insert(Square { rising: (x + y) & 1 == 0, material: like });
                    }
                }
            }
        }
        for k in &e.sculpt {
            if !(k.x.is_finite() && k.y.is_finite() && k.radius > 0.0 && k.radius <= 200.0 && k.strength.is_finite() && k.level.is_finite()) {
                return Err("a brush touch is out of reach".into());
            }
            let r = (k.radius / STEP).ceil() as i32;
            let (cx, cy) = ((k.x / STEP).round() as i32, (k.y / STEP).round() as i32);
            let pts: Vec<(At, f32)> = (cx - r..=cx + r)
                .flat_map(|x| (cy - r..=cy + r).map(move |y| (x, y)))
                // new land gets a ragged coast: its reach wanders with the noise (0.7 to 1.2 of the radius)
                .map(|p| {
                    let (px, py) = (p.0 as f32 * STEP, p.1 as f32 * STEP);
                    let r = if k.op == "land" { k.radius * (0.7 + 0.5 * noise(px * 1.7 + 31.0, py * 1.7 - 11.0)) } else { k.radius };
                    (p, falloff(((px - k.x).powi(2) + (py - k.y).powi(2)).sqrt(), r))
                })
                .filter(|&(_, f)| f > 0.0)
                .collect();
            let old = self.z.clone();
            // A height only counts where it is a corner of ground: where rocks stood (taken away on an own map) the old
            // corners stay behind at the rock's height, and new land joined to them would stand up as a wall.
            let real = |p: At| [(p.0 - 1, p.1 - 1), (p.0, p.1 - 1), (p.0 - 1, p.1), p].iter().any(|s| self.squares.contains_key(s));
            for &(p, f) in &pts {
                let z = old.get(&p).copied().filter(|_| real(p) || touched.contains(&p));
                let new = match (k.op.as_str(), z) {
                    ("raise", Some(z)) => z + k.strength * f * (0.3 + 1.4 * noise(p.0 as f32 * STEP, p.1 as f32 * STEP)),
                    ("lower", Some(z)) => z - k.strength * f * (0.3 + 1.4 * noise(p.0 as f32 * STEP, p.1 as f32 * STEP)),
                    ("rough", Some(z)) => z + k.strength * f * (noise(p.0 as f32 * STEP, p.1 as f32 * STEP) - 0.5) * 2.0,
                    ("flatten", Some(z)) => z + (k.level - z) * (f * k.strength).min(1.0),
                    // The editor's preview does the same (ac4mapcreator.cpp ApplyGround); `noise` there is Noise2 of metres.
                    ("hills", Some(z)) => z + k.strength * f * 2.0 * noise(p.0 as f32 * STEP, p.1 as f32 * STEP),
                    ("crags", Some(z)) => {
                        let n = 1.0 - (2.0 * noise(p.0 as f32 * STEP * 2.0 + 7.0, p.1 as f32 * STEP * 2.0 - 3.0) - 1.0).abs();
                        z + k.strength * f * 3.0 * n * n
                    }
                    ("erode", Some(z)) => {
                        let lo = [(-1, 0), (1, 0), (0, -1), (0, 1)].iter().filter_map(|d| old.get(&(p.0 + d.0, p.1 + d.1)).copied()).fold(z, f32::min);
                        z - (z - lo - 0.8).max(0.0) * 0.5 * (f * k.strength * 2.0).min(1.0)
                    }
                    ("smooth", Some(z)) => {
                        let n: Vec<f32> = [(-1, 0), (1, 0), (0, -1), (0, 1)].iter().filter_map(|d| old.get(&(p.0 + d.0, p.1 + d.1)).copied()).collect();
                        if n.is_empty() { continue; }
                        z + (n.iter().sum::<f32>() / n.len() as f32 - z) * (f * k.strength).min(1.0)
                    }
                    ("land", Some(z)) => z.max(z + (k.level - z) * f),
                    ("land", None) => k.level - (1.0 - f) * 4.0,
                    (_, None) => continue,
                    (op, _) => return Err(format!("unknown brush {op}")),
                };
                self.z.insert(p, new.clamp(-60.0, 300.0));
                touched.insert(p);
            }
            if k.op == "land" {
                for &(p, _) in &pts {
                    // a square whose corners differ by more than 6 m would stand up as a wall: it stays out
                    let zs: Vec<f32> = corners(p).iter().filter_map(|c| self.z.get(c).copied()).collect();
                    let steep = zs.iter().copied().fold(f32::MIN, f32::max) - zs.iter().copied().fold(f32::MAX, f32::min) > 6.0;
                    if !self.squares.contains_key(&p) && zs.len() == 4 && !steep {
                        let like = [(-1, 0), (1, 0), (0, -1), (0, 1)].iter().find_map(|d| self.squares.get(&(p.0 + d.0, p.1 + d.1))).map_or(0, |q| q.material);
                        self.squares.insert(p, Square { rising: (p.0 + p.1) & 1 == 0, material: like });
                        touched.extend(corners(p));
                    }
                }
            }
        }
        for &(x, y, floor, roof) in &e.tunnels {
            if !(floor.is_finite() && roof.is_finite()) || roof < floor || roof - floor > 60.0 {
                return Err("a tunnel square is out of reach".into());
            }
            for c in corners((x, y)) {
                if let Some(z) = self.z.get_mut(&c) {
                    if *z > floor + 0.3 && *z < roof + 0.8 {
                        *z = roof + 0.8;
                        touched.insert(c);
                    }
                }
            }
        }
        for &(x, y, floor) in &e.mouths {
            if !floor.is_finite() || floor.abs() > 400.0 {
                return Err("a tunnel mouth is out of reach".into());
            }
            for c in corners((x, y)) {
                if let Some(z) = self.z.get_mut(&c) {
                    if *z > floor - 0.2 {
                        *z = floor - 0.2;
                        touched.insert(c);
                    }
                }
            }
        }
        if let Some(f) = e.flood {
            touched.extend(self.shelf(f));
        }
        for &(x, y, z) in &e.heights {
            if !z.is_finite() || z.abs() > 400.0 || x.abs().max(y.abs()) > 2000 {
                return Err("a height is out of reach".into());
            }
            self.z.insert((x, y), z);
            touched.insert((x, y));
        }
        for &s in &e.holes {
            if self.squares.remove(&s).is_some() {
                touched.extend(corners(s));
            }
        }
        for &s in &e.fills {
            if corners(s).iter().any(|c| !self.z.contains_key(c)) {
                return Err("new ground without a height".into());
            }
            let like = [(-1, 0), (1, 0), (0, -1), (0, 1)].iter().find_map(|d| self.squares.get(&(s.0 + d.0, s.1 + d.1))).map_or(0, |q| q.material);
            self.squares.entry(s).or_insert(Square { rising: (s.0 + s.1) & 1 == 0, material: like });
            touched.extend(corners(s));
        }
        if self.squares.is_empty() {
            return Err("no ground left".into());
        }
        Ok(touched.iter().flat_map(|&(x, y)| (-1..=1).flat_map(move |a| (-1..=1).map(move |b| (x + a, y + b)))).collect())
    }

    fn triangles(&self, s: At) -> [[At; 3]; 2] {
        let [a, b, c, d] = corners(s);
        if self.squares[&s].rising { [[a, b, d], [a, d, c]] } else { [[a, b, c], [b, d, c]] }
    }

    fn point(&self, p: At) -> glam::Vec3 {
        glam::vec3(p.0 as f32 * STEP, p.1 as f32 * STEP, self.z[&p])
    }

    /// Which way the ground faces at a point.
    fn normal(&self, p: At) -> glam::Vec3 {
        let mut n = glam::Vec3::ZERO;
        for s in [(p.0 - 1, p.1 - 1), (p.0, p.1 - 1), (p.0 - 1, p.1), p] {
            if self.squares.contains_key(&s) {
                for t in self.triangles(s).iter().filter(|t| t.contains(&p)) {
                    let [a, b, c] = t.map(|p| self.point(p));
                    n += (b - a).cross(c - a);
                }
            }
        }
        n.try_normalize().unwrap_or(glam::Vec3::Z)
    }

    /// Painted ground walks like what it shows: every square whose middle a paint dab covers (well inside its rim, the
    /// last dab wins) takes the collision material of that kind, if the solid names one. Returns squares changed.
    pub fn step_sounds(&mut self, solid: &[u8], dabs: &[crate::paint::Dab]) -> usize {
        let mats = solid_materials(solid);
        let pick: Vec<Option<u8>> = dabs.iter().map(|d| STEP_SOUND.iter().find(|k| k.0 == d.kind).and_then(|k| k.1.iter().find_map(|id| mats.iter().position(|m| m == id))).map(|i| i as u8)).collect();
        let mut n = 0;
        for (at, q) in self.squares.iter_mut() {
            let (x, y) = ((at.0 as f32 + 0.5) * STEP, (at.1 as f32 + 0.5) * STEP);
            if let Some(m) = dabs.iter().zip(&pick).rev().find(|(d, p)| p.is_some() && (x - d.x).hypot(y - d.y) <= d.radius * 0.7).and_then(|(_, p)| *p) {
                if q.material != m { q.material = m; n += 1; }
            }
        }
        n
    }

    /// The `MeshShape` body for this ground; everything that is not shape comes from `old`.
    pub fn solid(&self, old: &[u8]) -> Result<Vec<u8>, String> {
        let s = shape(old)?;
        // The search tree numbers triangles with 16 bits (`51 u16`), so one solid shape holds at most 65,535 of them.
        // Sea floor deeper than a body reaches is left out of it (it still shows): nobody walks there, and so the
        // land can spread over every ground tile.
        // Only when it does not fit otherwise, so ground that fits comes back as it was.
        let deep = |q: At| corners(q).iter().all(|c| self.z.get(c).is_none_or(|&z| z <= DEEP));
        let mut solid: Vec<(&At, &Square)> = self.squares.iter().filter(|(&q, _)| self.squares.len() * 2 <= 0xFFFF || !deep(q)).collect();
        // Live ground: deep sea squares go in too, nearest the land first, as many as fit, so new land raised from the
        // sea floor while the game runs is solid at once.
        if self.live && solid.len() < self.squares.len() && !solid.is_empty() {
            let (n, sx, sy) = solid.iter().fold((0f32, 0f32, 0f32), |a, (q, _)| (a.0 + 1.0, a.1 + q.0 as f32, a.2 + q.1 as f32));
            let (cx, cy) = (sx / n, sy / n);
            let mut rest: Vec<(&At, &Square)> = self.squares.iter().filter(|(&q, _)| deep(q)).collect();
            rest.sort_by(|a, b| ((a.0 .0 as f32 - cx).hypot(a.0 .1 as f32 - cy)).total_cmp(&(b.0 .0 as f32 - cx).hypot(b.0 .1 as f32 - cy)));
            let room = 0xFFFF / 2 - solid.len();
            solid.extend(rest.into_iter().take(room));
            solid.sort_by_key(|(q, _)| **q);
        }
        let used: BTreeSet<At> = solid.iter().flat_map(|(&s, _)| corners(s)).collect();
        if used.len() > 0xFFFF {
            return Err("too much ground".into());
        }
        let number: BTreeMap<At, u16> = used.iter().enumerate().map(|(i, &p)| (p, i as u16)).collect();
        let points: Vec<[f32; 3]> = used.iter().map(|&p| self.point(p).to_array()).collect();
        let (mut tris, mut mats) = (vec![], vec![]);
        for &(&at, q) in &solid {
            for t in self.triangles(at) {
                tris.push(t.map(|p| number[&p]));
                mats.push(q.material);
            }
        }
        // Own maps (a blank sea floor) are shaped live in the game: their tree is built tall (see mopp::build_tall).
        let tree = mopp::build_tall(&points, &tris, self.live.then_some((LIVE_LOW, LIVE_HIGH)))?;
        let mut o = s.head.to_vec();
        let n = |o: &mut Vec<u8>, n: usize| o.extend((n as u32).to_le_bytes());
        n(&mut o, tree.code.len());
        o.extend(&tree.code);
        tree.place.iter().for_each(|v| o.extend(v.to_le_bytes()));
        o.extend(s.flags);
        n(&mut o, points.len());
        points.iter().flatten().for_each(|v| o.extend(v.to_le_bytes()));
        n(&mut o, tris.len() * 3);
        tris.iter().flatten().for_each(|v| o.extend(v.to_le_bytes()));
        n(&mut o, mats.len());
        o.extend(&mats);
        o.extend(&s.tail[..s.tail.len() - 32]);
        for (j, (pick, start)) in [(f32::min as fn(f32, f32) -> f32, f32::INFINITY), (f32::max, f32::NEG_INFINITY)].into_iter().enumerate() {
            for k in 0..3 {
                let v = points.iter().fold(start, |a, p| pick(a, p[k]));
                let v = if self.live && k == 2 { if j == 0 { v.min(LIVE_LOW) } else { v.max(LIVE_HIGH) } } else { v };
                o.extend(v.to_le_bytes());
            }
            o.extend(1f32.to_le_bytes());
        }
        Ok(o)
    }

    /// A ground tile's body: the squares between `at - size / 2` and `at + size / 2`, seen from `at`.
    /// Without any it keeps one triangle without a size.
    pub fn tile(&self, old: &[u8], at: [f32; 3], size: f32) -> Result<Vec<u8>, String> {
        let rd = |o: usize| old.get(o..o + 4).map(|b| u32::from_le_bytes(b.try_into().unwrap()) as usize).ok_or("ground tile is cut short");
        let (n0, bytes) = (rd(0x52)?, rd(0x8A)?);
        let end = old.len().checked_sub(TILE_END).ok_or("ground tile is cut short")?;
        if bytes != n0 * VERTEX || rd(0x7A)? != n0 || rd(0x82)? != rd(0x5A)? || VERTICES + bytes + 4 + rd(0x5A)? * 6 != end || old[end + 0x1C] != n0 as u8 {
            return Err("ground tile not understood".into());
        }
        // A byte of unknown meaning beside each normal stays with its point.
        let mut byte: BTreeMap<(i16, i16), u8> = BTreeMap::new();
        for v in old[VERTICES..VERTICES + bytes].chunks(VERTEX) {
            let sign = if v[7] & 0x80 == 0 { -1 } else { 1 };
            byte.insert((i16::from_le_bytes([v[0], v[1]]).saturating_mul(sign), i16::from_le_bytes([v[2], v[3]]).saturating_mul(sign)), v[11]);
        }
        let low = [(at[0] - size / 2.0) / STEP, (at[1] - size / 2.0) / STEP].map(|v| v.round() as i32);
        let wide = (size / STEP) as i32;
        let here: Vec<At> = self.squares.range((low[0], i32::MIN)..(low[0] + wide, i32::MIN)).map(|s| *s.0).filter(|s| (low[1]..low[1] + wide).contains(&s.1)).collect();
        let uv_tile = if size > 64.0 { 128.0 } else { 64.0 };
        let (mut number, mut verts, mut tris): (BTreeMap<At, u16>, Vec<u8>, Vec<u8>) = Default::default();
        for s in here {
            for p in self.triangles(s).into_iter().flatten() {
                let next = number.len() as u16;
                let i = *number.entry(p).or_insert_with(|| {
                    let q = self.point(p) - glam::Vec3::from(at);
                    let i: [i16; 3] = q.to_array().map(|v| (v * -256.0).round().clamp(-32767.0, 32767.0) as i16);
                    i.iter().for_each(|v| verts.extend(v.to_le_bytes()));
                    verts.extend(MINUS);
                    let n = self.normal(p);
                    let t = glam::vec3(n.z, 0.0, -n.x).normalize_or(glam::Vec3::X);
                    let b = |v: f32| (127.0 + 126.0 * v).round() as u8;
                    verts.extend([b(n.x), b(n.y), b(n.z), byte.get(&(i[0], i[1])).copied().unwrap_or(0), b(t.x), b(t.y), b(t.z), 0]);
                    let mine = [at[0], at[1]].map(|c| if size > 32.0 { c - size / 2.0 } else { (c / uv_tile).floor() * uv_tile });
                    for v in [p.0 as f32 * STEP - mine[0], p.1 as f32 * STEP - mine[1]] {
                        verts.extend(((v / uv_tile * 2047.0) as i16).to_le_bytes());
                    }
                    next
                });
                tris.extend(i.to_le_bytes());
            }
        }
        let mut n = number.len() as u32;
        if n == 0 {
            n = 3;
            for _ in 0..3 {
                verts.extend([0, 0, 0, 0, 0, 0, MINUS[0], MINUS[1], 127, 127, 253, 0, 253, 127, 127, 0, 0, 0, 0, 0]);
            }
            tris = vec![0, 0, 1, 0, 2, 0];
        }
        let t = (tris.len() / 6) as u32;
        let mut o = old[..VERTICES].to_vec();
        for (at, v) in [(0x52, n), (0x7A, n), (0x5A, t), (0x82, t), (0x8A, verts.len() as u32)] {
            o[at..at + 4].copy_from_slice(&v.to_le_bytes());
        }
        o.extend(&verts);
        o.extend((tris.len() as u32).to_le_bytes());
        o.extend(&tris);
        let end = o.len();
        o.extend(&old[old.len() - TILE_END..]);
        o[end + 0x1C] = n as u8;
        Ok(o)
    }

    /// Height of the ground at a place, in metres.
    pub fn height(&self, x: f32, y: f32) -> Option<f32> {
        let s = ((x / STEP).floor() as i32, (y / STEP).floor() as i32);
        let q = self.squares.get(&s)?;
        let (u, v) = (x / STEP - s.0 as f32, y / STEP - s.1 as f32);
        let [a, b, c, d] = corners(s).map(|p| self.z[&p]);
        Some(match q.rising {
            true if u >= v => a + (b - a) * u + (d - b) * v,
            true => a + (d - c) * u + (c - a) * v,
            false if u + v <= 1.0 => a + (b - a) * u + (c - a) * v,
            false => d + (c - d) * (1.0 - u) + (b - d) * (1.0 - v),
        })
    }

    /// Put the grass of a patch on this ground. It stores each tuft as `i16x3 / 1024` from the patch, after two bytes of
    /// colour each (`work/ter/clut6.py`: of 183,092 tufts on Cozumel half stand within 3 cm of the ground, the rest on rocks).
    fn plant(&self, b: &mut [u8]) -> Result<usize, String> {
        let p = position(b)?;
        let rd = |b: &[u8], o: usize| b.get(o..o + 4).map_or(0, |x| u32::from_le_bytes(x.try_into().unwrap()) as usize);
        let n = rd(b, GRASS);
        let at = GRASS + 8 + 2 * n;
        if n == 0 || n > 60000 || rd(b, at - 4) != 3 * n || b.len() < at + 6 * n || b[14..62] != unturned() {
            return Err("grass not understood".into());
        }
        for t in b[at..at + 6 * n].chunks_mut(6) {
            let i = |k: usize| i16::from_le_bytes([t[2 * k], t[2 * k + 1]]) as f32 / 1024.0;
            let z = self.height(p[0] + i(0), p[1] + i(1)).filter(|z| *z > 0.2).map_or(i16::MIN, |z| ((z - p[2]) * 1024.0).round().clamp(-32768.0, 32767.0) as i16);
            t[4..6].copy_from_slice(&z.to_le_bytes());
        }
        Ok(n)
    }

    /// Lowest and highest point of a square region.
    fn reach(&self, at: [f32; 3], size: f32) -> Option<(f32, f32)> {
        let inside = |v: i32, k: usize| (v as f32 * STEP - at[k]).abs() <= size / 2.0;
        self.squares.keys().flat_map(|&s| corners(s)).filter(|p| inside(p.0, 0) && inside(p.1, 1)).map(|p| self.z[&p]).fold(None, |a, z| Some(a.map_or((z, z), |(l, h): (f32, f32)| (l.min(z), h.max(z)))))
    }
}

/// Low, +x, +y, both.
pub fn corners(s: At) -> [At; 4] {
    [s, (s.0 + 1, s.1), (s.0, s.1 + 1), (s.0 + 1, s.1 + 1)]
}


/// Where a patch of grass says how many tufts it has.
const GRASS: usize = 788;

/// The first three rows of a matrix without a turn.
fn unturned() -> [u8; 48] {
    let mut b = [0; 48];
    [0, 20, 40].iter().for_each(|&o| b[o..o + 4].copy_from_slice(&1f32.to_le_bytes()));
    b
}

/// Metres a tile spans, from its name (`.._LOD2_Chunk_0017`).
pub fn tile_size(name: &str) -> Option<f32> {
    let lod = name.split_once("_LOD").filter(|n| n.1.contains("_Chunk_"))?.1.as_bytes().first()?.checked_sub(b'0')?;
    [32.0, 32.0, 64.0, 128.0].get(lod as usize).copied()
}

pub fn position(b: &[u8]) -> Result<[f32; 3], String> {
    let b = b.get(POSITION..POSITION + 12).ok_or("ground object is cut short")?;
    Ok(std::array::from_fn(|k| f32::from_le_bytes(b[4 * k..4 * k + 4].try_into().unwrap())))
}

/// The 32 m tiles a map's ground can have, by the middle of each.
pub fn tiles(files: &[Datafile]) -> Result<Vec<(i32, i32)>, String> {
    let mut v = files.iter().flat_map(|f| &f.records).filter(|r| r.class == ENTITY_CLASS && tile_size(&r.name) == Some(32.0)).map(|r| position(&r.body).map(|p| (p[0].round() as i32, p[1].round() as i32))).collect::<Result<Vec<_>, _>>()?;
    v.sort();
    v.dedup();
    Ok(v)
}

/// Write the changed ground into every file of a map. Returns how many pieces changed.
/// Where one can walk is written anew for the whole land; `own` is the base of the ids it may use.
pub fn reshape(files: &mut [Datafile], edits: &GroundEdits, own: u64) -> Result<usize, String> {
    let solid = files.iter().flat_map(|f| &f.records).find(|r| is_solid(r)).ok_or("this map has no ground to shape")?.body.clone();
    let mut g = Ground::read(&solid)?;
    g.live = edits.flood.is_some();
    let mut at: BTreeMap<String, [f32; 3]> = BTreeMap::new();
    for r in files.iter().flat_map(|f| &f.records).filter(|r| r.class == ENTITY_CLASS && tile_size(&r.name).is_some()) {
        at.insert(r.name.clone(), position(&r.body)?);
    }
    // A blank sea floor reaches as far as the ground tiles do (they are what shows), not only as far as the old land:
    // the far corners go in, and the flood fills the box between them.
    if let Some(f) = edits.flood {
        let (mut lo, mut hi) = ((i32::MAX, i32::MAX), (i32::MIN, i32::MIN));
        for (n, p) in at.iter() {
            let h = tile_size(n).unwrap() / 2.0;
            lo = (lo.0.min(((p[0] - h) / STEP).round() as i32), lo.1.min(((p[1] - h) / STEP).round() as i32));
            hi = (hi.0.max(((p[0] + h) / STEP).round() as i32), hi.1.max(((p[1] + h) / STEP).round() as i32));
        }
        if lo.0 < hi.0 && ((hi.0 - lo.0 + 1) * (hi.1 - lo.1 + 1)) as usize <= 0xFFFF {
            g.z.entry(lo).or_insert(f);
            g.z.entry(hi).or_insert(f);
        }
    }
    let touched = g.apply(edits)?;
    let hit = |p: [f32; 3], size: f32| touched.iter().any(|t| (t.0 as f32 * STEP - p[0]).abs() <= size / 2.0 && (t.1 as f32 * STEP - p[1]).abs() <= size / 2.0);
    let changed: BTreeSet<&String> = at.iter().filter(|(n, p)| hit(**p, tile_size(n).unwrap())).map(|a| a.0).collect();
    let steps = g.step_sounds(&solid, &edits.paint);
    let body = g.solid(&solid)?;
    let mut n = crate::paint::paint(files, &edits.paint)? + steps.min(1);
    for r in files.iter_mut().flat_map(|f| &mut f.records) {
        if is_solid(r) {
            r.body = body.clone();
        } else if r.class == ENTITY_CLASS && r.name.contains("_Terrain_") && r.name.contains("_Clutter_") {
            if g.plant(&mut r.body)? == 0 {
                continue;
            }
        } else if !changed.contains(&r.name) {
            continue;
        } else if r.class == TERRAIN_CHUNK_MESH {
            let size = tile_size(&r.name).unwrap();
            r.body = g.tile(&r.body, at[&r.name], size)?;
        } else if r.class == ENTITY_CLASS {
            let (p, size) = (at[&r.name], tile_size(&r.name).unwrap());
            let (lo, hi) = g.reach(p, size).unwrap_or((p[2] - 0.1, p[2] + 0.1));
            let h = BOUNDING_VOLUME.to_le_bytes();
            let o = r.body.windows(4).rposition(|w| w == h).ok_or("ground object without bounds")? + 4;
            for (k, v) in [-size / 2.0, -size / 2.0, lo - p[2], size / 2.0, size / 2.0, hi - p[2]].into_iter().enumerate() {
                r.body[o + 4 * k..o + 4 * k + 4].copy_from_slice(&v.to_le_bytes());
            }
        } else {
            continue;
        }
        n += 1;
    }
    Ok(n + walk(files, &g, own)?)
}

/// Sea floor below this (metres) is not solid; see `Ground::solid`.
const DEEP: f32 = -6.0;

/// Metres of the grid that things in the way are kept on.
const SPOT: f32 = 0.5;
/// What stands this far above the ground stops somebody, higher up they walk under it.
const BODY: std::ops::Range<f32> = 0.35..1.8;
/// Metres kept free around things.
const SHY: f32 = 0.35;

fn spot(x: f32, y: f32) -> At {
    ((x / SPOT).floor() as i32, (y / SPOT).floor() as i32)
}

/// Where the things that were put on this ground stop somebody who walks: their collision at the height of a body.
/// Also gives every collision triangle of those things, in metres, for the walkable tops of placed floors.
fn in_the_way(files: &[Datafile], g: &Ground) -> Result<(BTreeSet<At>, Vec<[glam::Vec3; 3]>), String> {
    let mut out = BTreeSet::new();
    let mut solids = Vec::new();
    let mut hit = |p: glam::Vec3| {
        if g.height(p.x, p.y).is_some_and(|z| BODY.contains(&(p.z - z))) {
            out.extend([(0.0, 0.0), (SHY, SHY), (-SHY, SHY), (SHY, -SHY), (-SHY, -SHY)].map(|d| spot(p.x + d.0, p.y + d.1)));
        }
    };
    let capsule = crate::hashes::crc32("CapsuleShape").to_le_bytes();
    let cfi = crate::hashes::crc32("CollisionFilterInfo").to_le_bytes();
    for f in files {
        let shapes: BTreeMap<u64, &Record> = f.records.iter().filter(|r| r.class == MESH_SHAPE && !is_solid(r)).map(|r| (r.id, r)).collect();
        for r in f.records.iter().filter(|r| r.class == ENTITY_CLASS && r.id >> 32 == crate::ids::Space::Adds as u64 && crate::modmap::is_scenery(&r.body)) {
            let m = glam::Mat4::from_cols_array(&std::array::from_fn(|i| f32::from_le_bytes(r.body[14 + 4 * i..18 + 4 * i].try_into().unwrap())));
            if r.body.windows(4).any(|w| w == capsule) {
                hit(m.transform_point3(glam::Vec3::ZERO) + glam::Vec3::Z);
            }
            let used: BTreeSet<u64> = r.body.windows(8).map(|w| u64::from_le_bytes(w.try_into().unwrap())).filter(|v| shapes.contains_key(v)).collect();
            // Only the usual solid layer (1) holds people up: the Water Temple's "TopFloor" is layer 0x0E, which the game's
            // own ray for characters passes through (pilot ray, layer 11 vs 0, 2026-12-18). Other layers: no floor.
            let solid = r.body.windows(4).position(|w| w == cfi).and_then(|i| r.body.get(i + 4)).is_some_and(|l| *l == 1);
            for s in used {
                let (p, t) = solid_mesh(&shapes[&s].body).map_err(|e| format!("{}: {e}", r.name))?;
                let p: Vec<glam::Vec3> = p.into_iter().map(|p| m.transform_point3(p.into())).collect();
                for [a, b, c] in t.into_iter().map(|t| t.map(|i| p[i as usize])) {
                    if solid {
                        solids.push([a, b, c]);
                    }
                    let n = ((b - a).length().max((c - a).length()).max((c - b).length()) / (SPOT / 2.0)).ceil().clamp(1.0, 400.0) as i32;
                    for i in 0..=n {
                        for j in 0..=n - i {
                            hit(a + (b - a) * (i as f32 / n as f32) + (c - a) * (j as f32 / n as f32));
                        }
                    }
                }
            }
        }
    }
    Ok((out, solids))
}

/// Give every place the walkable ground of its land, and none to a place without.
fn walk(files: &mut [Datafile], g: &Ground, own: u64) -> Result<usize, String> {
    let model = files.iter().flat_map(|f| &f.records).find(|r| r.class == NAV_MESH).ok_or("this map has no walkable ground")?.clone();
    let kept: BTreeMap<u16, u64> = files.iter().flat_map(|f| &f.records).filter(|r| r.class == NAV_MESH).map(|r| (r.body[13] as u16, r.id)).collect();
    let id = |c: u16| (kept.get(&c).copied().unwrap_or(own | 0xE000 | c as u64), own | 0xE100 | c as u64);
    let (things, solids) = in_the_way(files, g)?;
    let mut new = crate::walkland::bodies(g, &|x, y| things.contains(&spot(x, y)), &solids, &model.body, &id)?;
    let mut n = 0;
    for f in files.iter_mut() {
        let Some(c) = f.records[0].name.strip_prefix("Cell").and_then(|n| n.get(..5)?.parse::<u16>().ok()).filter(|c| *c < 256) else { continue };
        let old = f.records.iter().position(|r| r.class == NAV_MESH);
        match (new.remove(&c), old) {
            (Some(b), Some(i)) => f.records[i].body = b,
            (Some(b), None) => {
                let mut r = model.clone();
                (r.id, r.name, r.body) = (id(c).0, format!("NavMeshManager_{c:05}"), b);
                crate::modmap::insert_ref(&mut f.records[0], r.id)?;
                f.records.insert(1, r);
            }
            (None, Some(i)) => {
                let gone = f.records.remove(i).id;
                crate::modmap::drop_refs(&mut f.records[0], &[gone].into())?;
            }
            (None, None) => continue,
        }
        n += 1;
    }
    match new.keys().next() {
        Some(c) => Err(format!("there is land in place {c}, which this map doesn't have")),
        None => Ok(n),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::query;

    /// The game's far tiles hold corners of both signs; ours are all of one, whatever the old tile began with.
    #[test]
    fn far_tiles_have_one_sign() {
        let f = crate::paths::game_dir().join("DataPC_Cozumel.forge");
        let Ok(entries) = query::load_entries(&f) else { return };
        let files: Vec<Datafile> = entries.entries.iter().filter_map(|e| Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).ok()).collect();
        let records = || files.iter().flat_map(|d| &d.records);
        let g = Ground::read(&records().find(|r| is_solid(r)).unwrap().body).unwrap();
        let at: BTreeMap<String, [f32; 3]> = records().filter(|r| r.class == ENTITY_CLASS && tile_size(&r.name).is_some()).map(|r| (r.name.clone(), position(&r.body).unwrap())).collect();
        let (mut plus, mut right, mut unsigned, mut first) = (0, 0, 0, 0);
        for r in records().filter(|r| r.class == crate::terrain::TERRAIN_CHUNK_MESH) {
            let (Some(size), Some(&p)) = (tile_size(&r.name), at.get(&r.name)) else { continue };
            let corners = |b: &[u8]| -> Vec<[i16; 4]> {
                let n = u32::from_le_bytes(b[0x52..0x56].try_into().unwrap()) as usize;
                b[VERTICES..VERTICES + n * VERTEX].chunks(VERTEX).map(|v| [0, 2, 4, 6].map(|i| i16::from_le_bytes([v[i], v[i + 1]]))).collect()
            };
            let old = corners(&r.body);
            first += (old[0][3] == 128) as u32;
            for c in old.iter().filter(|c| c[3] == 128) {
                plus += 1;
                let near = |s: f32| g.height(p[0] + s * c[0] as f32 / 256.0, p[1] + s * c[1] as f32 / 256.0).is_some_and(|z| (z - p[2] - s * c[2] as f32 / 256.0).abs() < 1.0);
                right += near(1.0) as u32;
                unsigned += near(-1.0) as u32;
            }
            assert!(corners(&g.tile(&r.body, p, size).unwrap()).iter().all(|c| c[3] == -128), "{}", r.name);
        }
        println!("{plus} corners of the other sign, {right} on the ground with it, {unsigned} without; first corner in {first} tiles");
        assert!(plus > 0 && first > 0 && right > unsigned * 4);
    }

    /// Cozumel's own ground, written anew from its collision, is the ground the game has.
    #[test]
    fn cozumel_comes_back() {
        let f = crate::paths::game_dir().join("DataPC_Cozumel.forge");
        let Ok(entries) = query::load_entries(&f) else { return };
        let open = |name: &str| entries.entries.iter().filter(|e| e.info.name.contains(name)).map(|e| Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap()).collect::<Vec<_>>();
        let cells = open("_DataBlock");
        let solid = cells.iter().flat_map(|d| &d.records).find(|r| is_solid(r)).unwrap();
        let g = Ground::read(&solid.body).unwrap();
        assert_eq!((g.squares.len(), g.z.len()), (18029, 19009));
        let again = Ground::read(&g.solid(&solid.body).unwrap()).unwrap();
        assert!(again.z.iter().all(|(p, z)| g.z[p] == *z) && again.squares == g.squares);
        let at: BTreeMap<String, [f32; 3]> = cells.iter().flat_map(|d| &d.records).filter(|r| r.class == ENTITY_CLASS && tile_size(&r.name).is_some()).map(|r| (r.name.clone(), position(&r.body).unwrap())).collect();
        let (mut tiles, mut points, mut off, mut gone) = (0, 0, 0, 0);
        for d in open("COZ_Terrain_000_LOD0_Chunk") {
            let r = &d.records[0];
            let new = g.tile(&r.body, at[&r.name], 32.0).unwrap();
            let read = |b: &[u8]| -> BTreeMap<[u8; 4], Vec<u8>> {
                let n = u32::from_le_bytes(b[0x52..0x56].try_into().unwrap()) as usize;
                b[VERTICES..VERTICES + n * VERTEX].chunks(VERTEX).map(|v| (v[..4].try_into().unwrap(), v.to_vec())).collect()
            };
            let (a, b) = (read(&r.body), read(&new));
            assert_eq!(r.body[0x5A..0x5E], new[0x5A..0x5E], "{}", r.name);
            // One tile of the game's lacks one corner, (0, 1536) of LOD0 47.
            gone += b.keys().filter(|p| !a.contains_key(*p)).count() + a.keys().filter(|p| !b.contains_key(*p)).count();
            for (p, v) in &b {
                let Some(o) = a.get(p) else { continue };
                let i = |v: &[u8], k: usize| i16::from_le_bytes([v[k], v[k + 1]]) as i32;
                assert!((i(o, 4) - i(v, 4)).abs() <= 1 && (i(o, 16) - i(v, 16)).abs() <= 1 && (i(o, 18) - i(v, 18)).abs() <= 1, "{}: {o:?} {v:?}", r.name);
                points += 1;
                off += (8..15).any(|k| k != 11 && o[k].abs_diff(v[k]) > 16) as usize;
            }
            tiles += 1;
        }
        // Normals at tile borders next to rocks were made by hand; the rest agree.
        println!("{tiles} tiles, {points} points, {off} look another way");
        assert!(tiles == 75 && gone == 1 && off * 10 < points, "{off} of {points}");
    }
}

/// For the in-game editor's live ground: the solid's id ("solid ID NAME") and every ground tile ("tile MESHID ENTITYID x y
/// z size corners triangles NAME", the tile entity's place in metres) of a built map's forge.
pub fn live_tiles(forge: &std::path::Path) -> Result<String, String> {
    use std::fmt::Write;
    let mut ents: BTreeMap<String, (u64, [f32; 3])> = BTreeMap::new();
    let mut meshes: Vec<(u64, String, usize, usize)> = vec![];
    let mut out = String::new();
    let mut all: Vec<Datafile> = vec![];
    for e in &crate::query::load_entries(forge).map_err(|e| e.to_string())?.entries {
        let Ok(b) = crate::query::read_entry_bytes(forge, e.offset, e.size_on_disk as u32) else { continue };
        let Ok(d) = Datafile::parse(&b) else { continue };
        if d.records.iter().any(|r| r.class == TERRAIN_CHUNK_MESH || r.class == crate::paint::MATERIAL || r.class == crate::modmap::TEXTURE_MAP) { all.push(d.clone()); }
        for r in &d.records {
            if is_solid(r) {
                // built tall (live ground) when its box reaches LIVE_HIGH: the last 32 bytes are min xyz 1, max xyz 1
                let b = &r.body;
                let top = b.len().checked_sub(8).and_then(|o| b.get(o..o + 4)).map_or(0.0, |v| f32::from_le_bytes(v.try_into().unwrap()));
                let _ = writeln!(out, "solid {:X} {} {}", r.id, if top >= LIVE_HIGH { "tall" } else { "short" }, r.name);
                // live footsteps: which of this solid's collision materials each paint kind walks like ("stepmat KIND INDEX")
                let mats = solid_materials(&r.body);
                for (kind, ids) in STEP_SOUND.iter() {
                    if let Some(i) = ids.iter().find_map(|id| mats.iter().position(|m| m == id)) { let _ = writeln!(out, "stepmat {kind} {i}"); }
                }
                let _ = writeln!(out, "solidmats {}", mats.len());
            }
            if r.class == TERRAIN_CHUNK_MESH {
                let (p, t) = crate::terrain::tile(&r.body).map(|(p, t)| (p.len(), t.len() / 3)).unwrap_or((0, 0));
                meshes.push((r.id, r.name.clone(), p, t));
            } else if r.class == ENTITY_CLASS && tile_size(&r.name).is_some() {
                if let Ok(p) = position(&r.body) { ents.insert(r.name.clone(), (r.id, p)); }
            }
        }
    }
    for (id, n, p, t) in meshes {
        let Some((eid, at)) = ents.get(&n) else { continue };
        let _ = writeln!(out, "tile {id:X} {eid:X} {} {} {} {} {p} {t} {n}", at[0], at[1], at[2], tile_size(&n).unwrap());
    }
    out.push_str(&crate::paint::live_squares(&all));
    Ok(out)
}
