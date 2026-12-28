//! Walkable ground written from scratch: the `NavMeshManager` record of each 32 m place, made from the land itself.
//!
//! Layout and rules were read from all 101 records of Cozumel (198 meshes, 120,059 triangles; `work/ter/navsem.py`),
//! and every one keeps them: triangles turn left seen from above and stand in connected groups, a list names the last
//! triangle of each group, an edge is `FFE3` when the neighbour stands in the next place, `FFE2` where the ground
//! drops away (or the land ends), `FFE4` where something stands in the way. Edges to the next place are listed per
//! side of the triangle, and the pairs of groups they join once more.

use std::collections::{BTreeMap, BTreeSet, HashMap};

use crate::ground::{At, Ground, STEP};
use crate::hashes::crc32;
use crate::mopp;

/// Metres of a place, and how many stand side by side.
const PLACE: i32 = 32;
const ACROSS: i32 = 16;
const DROP: u16 = 0xFFE2;
const NEXT: u16 = 0xFFE3;
const WALL: u16 = 0xFFE4;
/// People walk into the sea up to here.
const DEEPEST: f32 = -1.3;
/// Steepest ground, as the upward part of its normal (55 degrees; of the retail triangles under people 95% are below 59).
const STEEP: f32 = 0.574;
/// Characters may be put down on this kind.
const STAND: u8 = 0x10;
/// Parts of a square side around something in the way.
const FINE: i32 = 4;

/// The place a square of the ground belongs to.
pub fn place_of(s: At) -> u16 {
    let k = |v: i32| v.div_euclid(PLACE / STEP as i32) + ACROSS / 2;
    (k(s.1) * ACROSS + k(s.0)) as u16
}

/// One place's walkable triangles.
#[derive(Default)]
struct Mesh {
    points: Vec<[f32; 3]>,
    corners: Vec<[u16; 3]>,
    /// Neighbour behind each side, or what is there instead.
    next: Vec<[u16; 3]>,
    /// Last triangle of each connected group.
    groups: Vec<u16>,
    /// Per side of the triangle: triangle, direction, triangle there.
    out: [Vec<(u16, u8, u16)>; 3],
    joins: BTreeSet<(u16, u16, u8, u8)>,
}

/// Grid of quarter squares: `STEP / FINE` metres each.
type Fine = (i32, i32);

/// The bodies of the walkable records, by place. `blocked` says whether something stands at a place, in metres.
/// `head` is the first 24 bytes of any record of this map; ids are the game's old ones or come from `id`.
pub fn bodies(g: &Ground, blocked: &dyn Fn(f32, f32) -> bool, solids: &[[glam::Vec3; 3]], head: &[u8], id: &dyn Fn(u16) -> (u64, u64)) -> Result<BTreeMap<u16, Vec<u8>>, String> {
    let meshes = meshes(g, blocked, &floors(g, solids))?;
    let mut all = BTreeMap::new();
    for (&c, m) in &meshes {
        let (own, links) = id(c);
        let mut b = head.get(..24).ok_or("walkable record cut short")?.to_vec();
        b[1..9].copy_from_slice(&own.to_le_bytes());
        b[13] = c as u8;
        let body = [write(m, 0, 0)?, write(m, 2, 1)?];
        b.extend(2u32.to_le_bytes());
        body.iter().for_each(|x| b.extend(x));
        b.extend([0; 12]);
        b.extend(links.to_le_bytes());
        b.extend(crate::modmap::BOUNDING_VOLUME.to_le_bytes());
        let (lo, hi) = reach(&m.points);
        lo.iter().chain(&hi).for_each(|v| b.extend(v.to_le_bytes()));
        b.extend([0; 4]);
        all.insert(c, b);
    }
    Ok(all)
}

fn reach(p: &[[f32; 3]]) -> ([f32; 3], [f32; 3]) {
    p.iter().fold(([f32::INFINITY; 3], [f32::NEG_INFINITY; 3]), |a, p| (std::array::from_fn(|k| a.0[k].min(p[k])), std::array::from_fn(|k| a.1[k].max(p[k]))))
}

/// Floor points stand in their own run of the grid, this far along x, so they never meet the land's.
const UPPER: i32 = 1 << 26;
/// Lowest top of a placed thing above the land that is a floor of its own (lower, people walk the land through it).
const FLOOR_ABOVE: f32 = 0.35;
/// Smallest floor kept, in quarter squares (a barrel's lid is no floor).
const FLOOR_LEAST: usize = 16;

/// The walkable tops of placed things: the highest upward face over each grid point (in quarter squares), and the
/// quarter squares of it that are free (nothing at the height of a body above them). Only over the map's own squares.
#[derive(Default)]
struct Floors {
    z: HashMap<Fine, f32>,
    cells: BTreeSet<Fine>,
}

fn floors(g: &Ground, solids: &[[glam::Vec3; 3]]) -> Floors {
    let unit = STEP / FINE as f32;
    let mut f = Floors::default();
    for &[a, b, c] in solids {
        let n = (b - a).cross(c - a).normalize_or_zero();
        if n.z.abs() < STEEP {
            continue;
        }
        let (lo, hi) = (a.min(b).min(c), a.max(b).max(c));
        let d = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if d.abs() < 1e-6 {
            continue;
        }
        for i in (lo.x / unit).ceil() as i32..=(hi.x / unit).floor() as i32 {
            for j in (lo.y / unit).ceil() as i32..=(hi.y / unit).floor() as i32 {
                let (x, y) = (i as f32 * unit, j as f32 * unit);
                let u = ((x - a.x) * (c.y - a.y) - (y - a.y) * (c.x - a.x)) / d;
                let v = ((b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x)) / d;
                if u < -1e-4 || v < -1e-4 || u + v > 1.0 + 1e-4 {
                    continue;
                }
                let z = a.z + (b.z - a.z) * u + (c.z - a.z) * v;
                if g.height(x, y).is_some_and(|l| z > l + FLOOR_ABOVE) {
                    let e = f.z.entry((i, j)).or_insert(z);
                    *e = e.max(z);
                }
            }
        }
    }
    // Quarter squares with a floor at all four corners, nothing standing on them at a body's height.
    let mut cells: BTreeSet<Fine> = f.z.keys().filter(|&&(i, j)| [(i + 1, j), (i, j + 1), (i + 1, j + 1)].iter().all(|p| f.z.contains_key(p))).copied().collect();
    let low = |c: Fine| [(0, 0), (1, 0), (0, 1), (1, 1)].map(|d| f.z[&(c.0 + d.0, c.1 + d.1)]).into_iter().fold(f32::INFINITY, f32::min);
    let mut busy = BTreeSet::new();
    for &[a, b, c] in solids {
        let n = ((b - a).length().max((c - a).length()).max((c - b).length()) / (unit / 2.0)).ceil().clamp(1.0, 400.0) as i32;
        for i in 0..=n {
            for j in 0..=n - i {
                let p = a + (b - a) * (i as f32 / n as f32) + (c - a) * (j as f32 / n as f32);
                let (ci, cj) = ((p.x / unit).floor() as i32, (p.y / unit).floor() as i32);
                for dc in [(0, 0), (-1, 0), (1, 0), (0, -1), (0, 1)] {
                    let k = (ci + dc.0, cj + dc.1);
                    if cells.contains(&k) && (0.35..1.8).contains(&(p.z - low(k))) {
                        busy.insert(k);
                    }
                }
            }
        }
    }
    cells.retain(|c| !busy.contains(c) && g.squares.contains_key(&(c.0.div_euclid(FINE), c.1.div_euclid(FINE))));
    // Keep floors big enough to stand on.
    let mut seen = BTreeSet::new();
    for &c in &cells {
        if seen.contains(&c) {
            continue;
        }
        let (mut part, mut todo) = (vec![], vec![c]);
        seen.insert(c);
        while let Some(x) = todo.pop() {
            part.push(x);
            for d in [(1, 0), (-1, 0), (0, 1), (0, -1)] {
                let y = (x.0 + d.0, x.1 + d.1);
                if cells.contains(&y) && seen.insert(y) {
                    todo.push(y);
                }
            }
        }
        if part.len() >= FLOOR_LEAST {
            f.cells.extend(part);
        }
    }
    f
}

fn meshes(g: &Ground, blocked: &dyn Fn(f32, f32) -> bool, fl: &Floors) -> Result<BTreeMap<u16, Mesh>, String> {
    let unit = STEP / FINE as f32;
    // What is free: whole squares, or quarters of one that something stands on.
    let free = |x: i32, y: i32| {
        let (x, y) = ((x as f32 + 0.5) * unit, (y as f32 + 0.5) * unit);
        !blocked(x, y)
    };
    let mut open: BTreeMap<At, Option<Vec<bool>>> = BTreeMap::new();
    for &s in g.squares.keys() {
        let v: Vec<bool> = (0..FINE * FINE).map(|i| free(s.0 * FINE + i % FINE, s.1 * FINE + i / FINE)).collect();
        open.insert(s, if v.iter().all(|f| *f) { None } else { Some(v) });
    }
    let split = |s: At| open.get(&s).is_some_and(|o| o.is_some());
    let mut found: BTreeMap<u16, Vec<[Fine; 3]>> = BTreeMap::new();
    let height = |p: Fine| -> f32 {
        if p.0 >= UPPER / 2 {
            return fl.z[&(p.0 - UPPER, p.1)];
        }
        // On a square's side both squares agree, so any square that has the point will do.
        let (x, y) = (p.0.div_euclid(FINE), p.1.div_euclid(FINE));
        let s = [(x, y), (x - 1, y), (x, y - 1), (x - 1, y - 1)].into_iter().filter(|s| p.0 - s.0 * FINE <= FINE && p.1 - s.1 * FINE <= FINE).find(|s| g.squares.contains_key(s)).expect("a point of a square");
        let (u, v) = ((p.0 - s.0 * FINE) as f32 / FINE as f32, (p.1 - s.1 * FINE) as f32 / FINE as f32);
        let [a, b, c, d] = crate::ground::corners(s).map(|p| g.z[&p]);
        match g.squares[&s].rising {
            true if u >= v => a + (b - a) * u + (d - b) * v,
            true => a + (d - c) * u + (c - a) * v,
            false if u + v <= 1.0 => a + (b - a) * u + (c - a) * v,
            false => d + (c - d) * (1.0 - u) + (b - d) * (1.0 - v),
        }
    };
    let at = |p: Fine| glam::vec3((if p.0 >= UPPER / 2 { p.0 - UPPER } else { p.0 }) as f32 * unit, p.1 as f32 * unit, height(p));
    for (&s, o) in &open {
        let list = found.entry(place_of(s)).or_default();
        let mut add = |t: [Fine; 3]| {
            let [a, b, c] = t.map(at);
            let n = (b - a).cross(c - a).normalize_or_zero();
            if n.z >= STEEP && a.z.min(b.z).min(c.z) >= DEEPEST {
                list.push(t);
            }
        };
        let rising = g.squares[&s].rising;
        let half = |x: i32, y: i32, n: i32| -> [[Fine; 3]; 2] {
            let [a, b, c, d] = [(x, y), (x + n, y), (x, y + n), (x + n, y + n)];
            if rising { [[a, b, d], [a, d, c]] } else { [[a, b, c], [b, d, c]] }
        };
        let (x, y) = (s.0 * FINE, s.1 * FINE);
        match o {
            Some(v) => (0..FINE * FINE).filter(|i| v[*i as usize]).for_each(|i| half(x + i % FINE, y + i / FINE, 1).into_iter().for_each(&mut add)),
            None => {
                for t in half(x, y, FINE) {
                    // Sides shared with a split square get its points too.
                    let mut ring: Vec<Fine> = vec![];
                    for k in 0..3 {
                        let (a, b) = (t[k], t[(k + 1) % 3]);
                        ring.push(a);
                        let beside = match (b.0 - a.0, b.1 - a.1) {
                            (0, d) => (if d > 0 { s.0 + 1 } else { s.0 - 1 }, s.1),
                            (d, 0) => (s.0, if d > 0 { s.1 - 1 } else { s.1 + 1 }),
                            _ => s,
                        };
                        if split(beside) {
                            let by = ((b.0 - a.0).signum(), (b.1 - a.1).signum());
                            ring.extend((1..FINE).map(|i| (a.0 + by.0 * i, a.1 + by.1 * i)));
                        }
                    }
                    ears(ring).into_iter().for_each(&mut add);
                }
            }
        }
    }
    // Floors on placed things: their own triangles, joined to each other but not (yet) to the land.
    for &(i, j) in &fl.cells {
        let [a, b, c, d] = [(i, j), (i + 1, j), (i, j + 1), (i + 1, j + 1)].map(|p| (p.0 + UPPER, p.1));
        let list = found.entry(place_of((i.div_euclid(FINE), j.div_euclid(FINE)))).or_default();
        for t in [[a, b, d], [a, d, c]] {
            let [p, q, r] = t.map(at);
            if (q - p).cross(r - p).normalize_or_zero().z >= STEEP {
                list.push(t);
            }
        }
    }
    found.retain(|_, l| !l.is_empty());

    // Each place's triangles by connected group, biggest number last as in the game's own.
    let mut done: BTreeMap<u16, (Mesh, Vec<[Fine; 3]>, Vec<u16>)> = BTreeMap::new();
    for (c, list) in found {
        let sides: HashMap<(Fine, Fine), usize> = list.iter().enumerate().flat_map(|(i, t)| (0..3).map(move |k| ((t[k], t[(k + 1) % 3]), i))).collect();
        let (mut order, mut m, mut group) = (Vec::with_capacity(list.len()), Mesh::default(), Vec::new());
        let mut seen = vec![false; list.len()];
        for i in 0..list.len() {
            if seen[i] {
                continue;
            }
            let n = m.groups.len() as u16;
            let mut todo = std::collections::VecDeque::from([i]);
            seen[i] = true;
            while let Some(t) = todo.pop_front() {
                order.push(list[t]);
                group.push(n);
                for k in 0..3 {
                    if let Some(&o) = sides.get(&(list[t][(k + 1) % 3], list[t][k])) {
                        if !std::mem::replace(&mut seen[o], true) {
                            todo.push_back(o);
                        }
                    }
                }
            }
            m.groups.push((order.len() - 1) as u16);
        }
        if order.len() >= DROP as usize / 2 {
            return Err(format!("place {c}: {} walkable triangles are too many", order.len()));
        }
        let mut points: HashMap<Fine, u16> = HashMap::new();
        for t in &order {
            m.corners.push(t.map(|p| *points.entry(p).or_insert_with(|| {
                m.points.push(at(p).into());
                (m.points.len() - 1) as u16
            })));
        }
        done.insert(c, (m, order, group));
    }
    let sides: HashMap<(Fine, Fine), (u16, u16, u16)> = done.iter().flat_map(|(&c, (_, l, g))| l.iter().zip(g).enumerate().flat_map(move |(i, (t, g))| (0..3).map(move |k| ((t[k], t[(k + 1) % 3]), (c, i as u16, *g))))).collect();
    for (&c, (m, list, group)) in &mut done {
        for (i, t) in list.iter().enumerate() {
            let mut n = [0; 3];
            for k in 0..3 {
                let (a, b) = (t[k], t[(k + 1) % 3]);
                n[k] = match sides.get(&(b, a)) {
                    Some(&(o, j, _)) if o == c => j,
                    Some(&(o, j, g)) => {
                        let d = match o as i32 - c as i32 {
                            1 => 5,
                            -1 => 3,
                            ACROSS => 7,
                            _ => 1,
                        };
                        m.out[k].push((i as u16, d, j));
                        m.joins.insert((group[i], g, 0, d));
                        NEXT
                    }
                    None => {
                        let (p, q) = (at(a), at(b));
                        let mid = (p + q) / 2.0;
                        let out = glam::vec2(q.y - p.y, p.x - q.x).normalize_or_zero() * 0.7;
                        match g.height(mid.x + out.x, mid.y + out.y) {
                            Some(z) if z > mid.z - 0.5 => WALL,
                            _ => DROP,
                        }
                    }
                };
            }
            m.next.push(n);
        }
    }
    Ok(done.into_iter().map(|(c, x)| (c, x.0)).collect())
}

/// Cut a left-turning outline without dents into triangles; points may stand on its sides.
fn ears(mut r: Vec<Fine>) -> Vec<[Fine; 3]> {
    let turn = |a: Fine, b: Fine, c: Fine| (b.0 - a.0) * (c.1 - a.1) - (b.1 - a.1) * (c.0 - a.0);
    let mut out = vec![];
    while r.len() > 3 {
        let n = r.len();
        // Not an ear whose loss leaves only a line.
        let i = (0..n).find(|&i| {
            let rest: Vec<Fine> = (0..n).filter(|j| *j != i).map(|j| r[j]).collect();
            turn(r[(i + n - 1) % n], r[i], r[(i + 1) % n]) > 0 && (1..rest.len() - 1).any(|k| turn(rest[0], rest[k], rest[k + 1]) > 0)
        });
        let Some(i) = i else { break };
        out.push([r[(i + n - 1) % n], r[i], r[(i + 1) % n]]);
        r.remove(i);
    }
    out.push([r[0], r[1], r[2]]);
    out
}

/// One mesh: `kind` 0 for people, 2 for animals; `at` is its number in the record, the same in every place.
fn write(m: &Mesh, kind: u32, at: u8) -> Result<Vec<u8>, String> {
    let mut b = vec![0u8; 8];
    let n32 = |b: &mut Vec<u8>, n: usize| b.extend((n as u32).to_le_bytes());
    let hash = |b: &mut Vec<u8>, s: &str| b.extend(crc32(s).to_le_bytes());
    let list = |b: &mut Vec<u8>, v: &mut dyn ExactSizeIterator<Item = u16>| {
        b.extend((v.len() as u32).to_le_bytes());
        v.for_each(|x| b.extend(x.to_le_bytes()));
    };
    hash(&mut b, "NavMesh");
    b.extend([0; 8]);
    hash(&mut b, "NavLinkManager");
    b.extend([0; 20]);
    b.extend(kind.to_le_bytes());
    n32(&mut b, m.points.len());
    m.points.iter().flatten().for_each(|v| b.extend(v.to_le_bytes()));
    let n = m.corners.len();
    n32(&mut b, n);
    for _ in 0..n {
        b.extend([0; 8]);
        hash(&mut b, "NavMeshTriangle");
    }
    list(&mut b, &mut m.corners.iter().flatten().copied().collect::<Vec<_>>().into_iter());
    list(&mut b, &mut m.next.iter().flatten().copied().collect::<Vec<_>>().into_iter());
    n32(&mut b, n);
    b.extend(vec![STAND; n]);
    n32(&mut b, n.div_ceil(8));
    b.extend(vec![0; n.div_ceil(8)]);
    list(&mut b, &mut m.groups.iter().copied());
    n32(&mut b, m.joins.len());
    for &(a, c, _, d) in &m.joins {
        b.extend([0; 8]);
        hash(&mut b, "NavMeshExternalATGRef");
        b.extend(a.to_le_bytes());
        b.extend(c.to_le_bytes());
        b.extend([at, d]);
    }
    for side in &m.out {
        list(&mut b, &mut side.iter().map(|x| x.0));
        n32(&mut b, side.len());
        for &(_, d, j) in side {
            b.extend([0; 8]);
            hash(&mut b, "NavLinkRelativeTriangleRef");
            b.extend([d, at]);
            b.extend(j.to_le_bytes());
        }
    }
    b.extend([0; 4]);
    let mut t = mopp::build(&m.points, &m.corners)?;
    t.code.resize(t.code.len().next_multiple_of(16), 0xCD);
    let (lo, hi) = reach(&m.points);
    lo.iter().map(|v| v - 0.1).chain([0.0]).chain(hi.iter().map(|v| v + 0.1)).chain([0.0]).chain(t.place).for_each(|v| b.extend(v.to_le_bytes()));
    n32(&mut b, t.code.len());
    b.extend(t.code);
    Ok(b)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::ground::Square;

    /// A 4 m slab 3 m up gets its own walkable top, the land under it stays, and a crate on the slab leaves a hole.
    #[test]
    fn a_floor_on_stilts() {
        let mut g = Ground::default();
        for x in -10..=10 { for y in -10..=10 { g.z.insert((x, y), 1.0); } }
        for x in -10..10 { for y in -10..10 { g.squares.insert((x, y), Square { rising: true, material: 0 }); } }
        let v = |x: f32, y: f32, z: f32| glam::vec3(x, y, z);
        let quad = |x0: f32, y0: f32, x1: f32, y1: f32, z: f32| [[v(x0, y0, z), v(x1, y0, z), v(x1, y1, z)], [v(x0, y0, z), v(x1, y1, z), v(x0, y1, z)]];
        let mut solids: Vec<[glam::Vec3; 3]> = quad(0.0, 0.0, 4.0, 4.0, 4.0).into();
        let f = floors(&g, &solids);
        assert_eq!(f.cells.len(), 64);
        solids.extend(quad(1.0, 1.0, 2.0, 2.0, 5.0));   // a 1 m crate top, 1 m above the slab
        let f = floors(&g, &solids);
        assert!(f.cells.len() < 64 && f.cells.len() >= 40, "{}", f.cells.len());
        let m = meshes(&g, &|_, _| false, &f).unwrap();
        let top = m.values().flat_map(|m| m.points.iter()).filter(|p| (p[2] - 4.0).abs() < 1e-3).count();
        assert!(top > 0);
        let land: f32 = m.values().flat_map(|m| m.corners.iter().filter(|t| t.iter().all(|i| (m.points[*i as usize][2] - 1.0).abs() < 1e-3)).map(|t| { let [a, b, c] = t.map(|i| m.points[i as usize]); ((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])) / 2.0 })).sum();
        assert!((land - 1600.0).abs() < 0.01, "{land}");
    }

    #[test]
    fn a_crate_leaves_a_hole() {
        let mut g = Ground::default();
        for x in -20..=20 { for y in -20..=20 { g.z.insert((x, y), 1.0 + x as f32 * 0.1); } }
        for x in -20..20 { for y in -20..20 { g.squares.insert((x, y), Square { rising: (x + y) & 1 == 0, material: 0 }); } }
        let m = meshes(&g, &|x, y| (x - 5.0).abs() < 1.0 && (y - 5.0).abs() < 1.0, &Floors::default()).unwrap();
        let area: f32 = m.values().flat_map(|m| m.corners.iter().map(|t| { let [a, b, c] = t.map(|i| m.points[i as usize]); ((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])) / 2.0 })).sum();
        assert!((area - (6400.0 - 4.0)).abs() < 0.01, "{area}");
        // The rim is the outline and the crate, nothing inside.
        let rim: usize = m.values().flat_map(|m| m.next.iter().flatten()).filter(|n| [DROP, WALL].contains(n)).count();
        assert_eq!(rim, 160 + 16);
        assert_eq!(m.values().map(|m| m.groups.len()).sum::<usize>(), 16);
    }
}
