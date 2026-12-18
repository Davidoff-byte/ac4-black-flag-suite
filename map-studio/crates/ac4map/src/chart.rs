//! The chart that ships steer by (`NavalMeshStruct`, a record beside the world): triangles of water deep enough for a ship.
//!
//! Ships look at nothing else. With the base map's chart, a square that knows no land, three ships sailed straight
//! through an island of a map of its own (in game 2026-12-16). Layout, read from both charts of the game (the
//! Caribbean's 12,814 triangles, Cozumel's two): `u8 1, u64 id, u32 class, u32 deep triangles, u32 n, n x {u64, u32 class,
//! 3 u16 points, 3 u16 neighbours}, u32 n, n x {u64, u32 class, u16 x, u16 y}, f32 origin x y, u16 cell size x y, cells
//! x y, world size x y, u32 n, n x {u64, u32 class, u32 k, k x u16 triangle}`. Triangles run counterclockwise, neighbour
//! `i` is behind the side from point `i` to the next, cells go along x first.

use crate::hashes::crc32;

/// Metres from the middle of the map to the sides of the chart, the same as where ships may appear at all.
pub const REACH: i32 = 3072;
/// Side of a square of the chart in metres, two triangles each.
const TILE: i32 = 48;
const N: i32 = 2 * REACH / TILE;
/// A ship keeps this far from water shallower than `DEEP`. The app uses the same numbers (`web/quests.js`).
const OFF: i32 = 30;
const DEEP: f32 = -5.0;

/// The record's body. `height` gives the ground where the map has some.
pub fn chart(record: u64, height: &dyn Fn(f32, f32) -> Option<f32>, own: u64) -> Vec<u8> {
    let low = |i: i32| i * TILE - REACH;
    let deep: Vec<bool> = (0..N * N)
        .map(|c| {
            let (x, y) = (low(c % N), low(c / N));
            (x - OFF..=x + TILE + OFF).step_by(2).all(|x| (y - OFF..=y + TILE + OFF).step_by(2).all(|y| height(x as f32, y as f32).is_none_or(|z| z <= DEEP)))
        })
        .collect();
    let mut nth = vec![None; deep.len()];
    let mut n = 0u16;
    for (c, _) in deep.iter().enumerate().filter(|d| *d.1) {
        nth[c] = Some(n);
        n += 2;
    }
    let at = |x: i32, y: i32| if (0..N).contains(&x) && (0..N).contains(&y) { nth[(y * N + x) as usize] } else { None };
    let point = |x: i32, y: i32| (y * (N + 1) + x) as u16;
    let mut ids = own..;
    let mut part = |b: &mut Vec<u8>, class: &str| {
        b.extend(ids.next().unwrap().to_le_bytes());
        b.extend(crc32(class).to_le_bytes());
    };
    let mut b = vec![1];
    b.extend(record.to_le_bytes());
    b.extend(crc32("NavalMeshStruct").to_le_bytes());
    b.extend((n as u32).to_le_bytes());
    b.extend((n as u32).to_le_bytes());
    for y in 0..N {
        for x in 0..N {
            let Some(t) = at(x, y) else { continue };
            let side = |n: Option<u16>, k: u16| n.map_or(u16::MAX, |n| n + k);
            // Below the diagonal from the low corner to the high one, then above it.
            let below = [point(x, y), point(x + 1, y), point(x + 1, y + 1), side(at(x, y - 1), 1), side(at(x + 1, y), 1), t + 1];
            let above = [point(x, y), point(x + 1, y + 1), point(x, y + 1), t, side(at(x, y + 1), 0), side(at(x - 1, y), 0)];
            for v in [below, above] {
                part(&mut b, "NavalMeshTriangle");
                v.iter().for_each(|v| b.extend(v.to_le_bytes()));
            }
        }
    }
    b.extend((((N + 1) * (N + 1)) as u32).to_le_bytes());
    for y in 0..=N {
        for x in 0..=N {
            part(&mut b, "NavalMeshPoint");
            b.extend(((x * TILE) as u16).to_le_bytes());
            b.extend(((y * TILE) as u16).to_le_bytes());
        }
    }
    for _ in 0..2 {
        b.extend((-REACH as f32).to_le_bytes());
    }
    for v in [TILE, TILE, N, N, 2 * REACH, 2 * REACH] {
        b.extend((v as u16).to_le_bytes());
    }
    b.extend(((N * N) as u32).to_le_bytes());
    for t in nth {
        part(&mut b, "NavalMeshQuadTreeCell");
        match t {
            Some(t) => {
                b.extend(2u32.to_le_bytes());
                b.extend(t.to_le_bytes());
                b.extend((t + 1).to_le_bytes());
            }
            None => b.extend(0u32.to_le_bytes()),
        }
    }
    b
}

/// The nearest place to `near` where the Jackdaw can lie: deep water `ROOM` metres around.
pub fn mooring(height: &dyn Fn(f32, f32) -> Option<f32>, near: [f32; 2]) -> Option<[f32; 2]> {
    const ROOM: i32 = 45;
    let far = REACH as f32 - 100.0;
    let deep = |x: f32, y: f32| (-ROOM..=ROOM).step_by(5).all(|i| (-ROOM..=ROOM).step_by(5).all(|j| height(x + i as f32, y + j as f32).is_none_or(|z| z <= DEEP)));
    let rings = (0..256).map(|i| i as f32 * 8.0);
    rings.flat_map(|r| (0..72).map(move |a| (r, (a as f32 * 5.0).to_radians()))).map(|(r, a)| [near[0] + r * a.cos(), near[1] + r * a.sin()]).find(|p| p[0].abs() < far && p[1].abs() < far && deep(p[0], p[1]))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_jackdaw_lies_off_the_coast() {
        let p = mooring(&|x, y| (x.abs() < 150.0 && y.abs() < 150.0).then_some(3.0), [100.0, 0.0]).unwrap();
        assert!(p[0] >= 195.0 && p[0] < 210.0 && p[1].abs() < 60.0, "{p:?}");
        assert_eq!(mooring(&|_, _| Some(1.0), [0.0, 0.0]), None);
    }

    #[test]
    fn neighbours_share_a_side_and_land_stays_out() {
        let b = chart(1, &|x, y| (x.hypot(y) < 200.0).then_some(3.0), 0);
        let u = |o: usize| u16::from_le_bytes([b[o], b[o + 1]]);
        let n = u32::from_le_bytes(b[17..21].try_into().unwrap()) as usize;
        let t: Vec<[u16; 6]> = (0..n).map(|i| std::array::from_fn(|k| u(21 + 24 * i + 12 + 2 * k))).collect();
        let place = |p: u16| ((p as i32 % (N + 1)) * TILE - REACH, (p as i32 / (N + 1)) * TILE - REACH);
        for (i, a) in t.iter().enumerate() {
            let [p, q, r] = [a[0], a[1], a[2]].map(place);
            assert!((q.0 - p.0) * (r.1 - p.1) - (q.1 - p.1) * (r.0 - p.0) > 0, "not counterclockwise");
            assert!([p, q, r].iter().all(|p| (p.0 as f32).hypot(p.1 as f32) >= 200.0));
            for k in 0..3 {
                if a[3 + k] != u16::MAX {
                    let o = t[a[3 + k] as usize];
                    let back = (0..3).find(|j| o[3 + j] == i as u16).expect("one-way neighbour");
                    assert_eq!((o[back], o[(back + 1) % 3]), (a[(k + 1) % 3], a[k]));
                }
            }
        }
        assert!(n > 2 * (N * N - 120) as usize && n < 2 * (N * N) as usize, "{n}");
    }
}
