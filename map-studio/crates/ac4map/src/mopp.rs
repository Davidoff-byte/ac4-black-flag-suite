//! The search tree over the triangles of a `MeshShape` (`MoppCode`), written from scratch.
//!
//! Read from Cozumel's ground (36,058 triangles; `work/ter/ms.py` walks all of it, finds every triangle once, and every
//! number below holds for every node): positions are `(p - offset) * scale / 65536`, so a byte is one step. Opcodes used here:
//! `01..04 x y z`: move the origin by x,y,z steps, then make a step 2^op times smaller. `10..12 hi lo n` (x, y, z): the
//! first half follows and reaches at most `hi`, the second starts `n` bytes later and nothing of it is below `lo`.
//! `23..25 hi lo u16 u16`: the same with two long jumps. `26..28 lo hi`: everything below lies in between. `70 u32`:
//! jump. `51 u16`: this triangle.

const STEP: f32 = 65536.0;

pub struct Mopp {
    pub code: Vec<u8>,
    /// Offset and scale.
    pub place: [f32; 4],
}

type Span = ([f64; 3], [f64; 3]);

pub fn build(points: &[[f32; 3]], triangles: &[[u16; 3]]) -> Result<Mopp, String> {
    build_tall(points, triangles, None)
}

/// As `build`, but with `tall` = (low, high) every triangle's box reaches from `low` to `high` metres up, whatever its
/// own height: the in-game editor then moves the ground's points up and down while the game runs (ground being
/// shaped live) and the tree still finds every triangle in its column.
pub fn build_tall(points: &[[f32; 3]], triangles: &[[u16; 3]], tall: Option<(f32, f32)>) -> Result<Mopp, String> {
    if triangles.is_empty() || triangles.len() > 0xFFFF {
        return Err(format!("{} triangles", triangles.len()));
    }
    let stretch = |mut b: Span, off: f64, by: f64| { if let Some((lo, hi)) = tall { b.0[2] = (lo as f64 - off) * by; b.1[2] = (hi as f64 - off) * by; } b };
    let all = span(&triangles.iter().map(|t| stretch(bounds(points, t, [0.0; 3], 1.0), 0.0, 1.0)).collect::<Vec<_>>());
    let wide = (0..3).map(|k| all.1[k] - all.0[k]).fold(0.0, f64::max);
    if !wide.is_finite() || wide <= 0.0 {
        return Err("ground without size".into());
    }
    let place = [all.0[0] as f32, all.0[1] as f32, all.0[2] as f32, (254.0 * 65536.0 / wide) as f32];
    let off = [place[0] as f64, place[1] as f64, place[2] as f64];
    let boxes: Vec<Span> = triangles.iter().map(|t| stretch(bounds(points, t, off, (place[3] / STEP) as f64), off[2], (place[3] / STEP) as f64)).collect();
    let mut order: Vec<u16> = (0..triangles.len() as u16).collect();
    let mut code = Vec::new();
    node(&boxes, &mut order, [0.0; 3], 0, &mut code);
    Ok(Mopp { code, place })
}

fn bounds(points: &[[f32; 3]], t: &[u16; 3], off: [f64; 3], by: f64) -> Span {
    let p = t.map(|i| points[i as usize].map(|v| v as f64));
    let at = |k: usize, f: fn(f64, f64) -> f64| (f(f(p[0][k], p[1][k]), p[2][k]) - off[k]) * by;
    (std::array::from_fn(|k| at(k, f64::min)), std::array::from_fn(|k| at(k, f64::max)))
}

fn span(b: &[Span]) -> Span {
    b.iter().fold(([f64::INFINITY; 3], [f64::NEG_INFINITY; 3]), |a, b| (std::array::from_fn(|k| a.0[k].min(b.0[k])), std::array::from_fn(|k| a.1[k].max(b.1[k]))))
}

/// A little wider than it is: the game rounds its question to whole steps of 1/65536.
const SLACK: f64 = 0.01;

fn node(boxes: &[Span], tris: &mut [u16], mut org: [f64; 3], mut fine: u32, out: &mut Vec<u8>) {
    if let [t] = tris {
        out.push(0x51);
        out.extend(t.to_be_bytes());
        return;
    }
    let (lo, hi) = span(&tris.iter().map(|&t| boxes[t as usize]).collect::<Vec<_>>());
    let step = |f: u32| 0.5f64.powi(f as i32);
    // Finer steps as soon as they fit, two halvings at a time: one is not worth its four bytes.
    while fine < 8 {
        let s = step(fine);
        let m: [f64; 3] = std::array::from_fn(|k| ((lo[k] - SLACK * s - org[k]) / s).floor().clamp(0.0, 255.0));
        let fits = |c: u32| (0..3).all(|k| (hi[k] - org[k] - m[k] * s) / step(fine + c) + SLACK <= 254.0);
        let Some(c) = (2..=(8 - fine).min(4)).rev().find(|&c| fits(c)) else { break };
        out.extend([c as u8, m[0] as u8, m[1] as u8, m[2] as u8]);
        org = std::array::from_fn(|k| org[k] + m[k] * s);
        fine += c;
    }
    let s = step(fine);
    let low = |v: f64, k: usize| ((v - org[k]) / s - SLACK).floor().clamp(0.0, 255.0) as u8;
    let high = |v: f64, k: usize| ((v - org[k]) / s + SLACK).ceil().clamp(0.0, 255.0) as u8;
    out.extend([0x28, low(lo[2], 2), high(hi[2], 2)]);
    let axis = if hi[0] - lo[0] >= hi[1] - lo[1] { 0 } else { 1 };
    let mid = |t: u16| boxes[t as usize].0[axis] + boxes[t as usize].1[axis];
    tris.sort_by(|&a, &b| mid(a).total_cmp(&mid(b)).then(a.cmp(&b)));
    let (a, b) = tris.split_at_mut(tris.len() / 2);
    let reach = |t: &[u16]| span(&t.iter().map(|&t| boxes[t as usize]).collect::<Vec<_>>());
    let (to, from) = (high(reach(a).1[axis], axis), low(reach(b).0[axis], axis));
    let mut first = Vec::new();
    if a.len() <= 32 {
        node(boxes, a, org, fine, &mut first);
    }
    if (1..256).contains(&first.len()) {
        out.extend([0x10 + axis as u8, to, from, first.len() as u8]);
    } else {
        out.extend([0x23 + axis as u8, to, from, 0, 5, 0, 0]);
        out.push(0x70);
        let at = out.len();
        out.extend([0; 4]);
        // Jumps inside are counted from the start of the code, so the first half is written again in place.
        first.clear();
        node(boxes, a, org, fine, out);
        let end = out.len() as u32;
        out[at..at + 4].copy_from_slice(&end.to_be_bytes());
    }
    out.extend(first);
    node(boxes, b, org, fine, out);
}

/// Every triangle the tree answers with for a box, as the game walks it. For checks.
pub fn ask(m: &Mopp, lo: [f32; 3], hi: [f32; 3]) -> Vec<u32> {
    let by = (m.place[3] / STEP) as f64;
    let q = |v: [f32; 3]| -> [f64; 3] { std::array::from_fn(|k| (v[k] - m.place[k]) as f64 * by) };
    let (lo, hi) = (q(lo), q(hi));
    let (c, mut out) = (&m.code, Vec::new());
    let mut todo = vec![(0usize, 0u32, [0.0f64; 3], 1.0f64)];
    while let Some((mut i, mut base, mut org, mut s)) = todo.pop() {
        loop {
            let op = c[i];
            let l = |k: usize| (lo[k] - org[k]) / s;
            let h = |k: usize| (hi[k] - org[k]) / s;
            let b = |n: usize| c[i + n] as f64;
            let w = |n: usize| u16::from_be_bytes([c[i + n], c[i + n + 1]]) as usize;
            match op {
                1..=4 => {
                    org = std::array::from_fn(|k| org[k] + b(1 + k) * s);
                    s /= (1u32 << op) as f64;
                    i += 4;
                }
                0x09 => (base, i) = (base + c[i + 1] as u32, i + 2),
                0x0A => (base, i) = (base + w(1) as u32, i + 3),
                0x0B => (base, i) = (u32::from_be_bytes(c[i + 1..i + 5].try_into().unwrap()), i + 5),
                0x05 => i += 2 + c[i + 1] as usize,
                0x06 => i += 3 + w(1),
                0x70 => i = u32::from_be_bytes(c[i + 1..i + 5].try_into().unwrap()) as usize,
                0x26..=0x28 => {
                    let k = op as usize - 0x26;
                    if l(k) > b(2) || h(k) < b(1) {
                        break;
                    }
                    i += 3;
                }
                // Slanted splits of the game's own trees: no answer here, take both.
                0x10..=0x1C | 0x20..=0x25 => {
                    let (k, to, from, a, z) = match op {
                        0x20..=0x22 => (op as usize - 0x20, b(1) + 1.0, b(1), i + 3, i + 3 + c[i + 2] as usize),
                        0x23..=0x25 => (op as usize - 0x23, b(1), b(2), i + 7 + w(3), i + 7 + w(5)),
                        _ => (op as usize - 0x10, b(1), b(2), i + 4, i + 4 + c[i + 3] as usize),
                    };
                    if k > 2 || h(k) >= from {
                        todo.push((z, base, org, s));
                    }
                    if k <= 2 && l(k) > to {
                        break;
                    }
                    i = a;
                }
                0x30..=0x4F => {
                    out.push(base + op as u32 - 0x30);
                    break;
                }
                0x50 => {
                    out.push(base + c[i + 1] as u32);
                    break;
                }
                0x51 => {
                    out.push(base + w(1) as u32);
                    break;
                }
                _ => panic!("opcode {op:02x} at {i:#x}"),
            }
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Every triangle a box touches is in the answer, and not many others are.
    #[test]
    fn finds_what_a_box_touches() {
        let n = 90usize;
        let points: Vec<[f32; 3]> = (0..n * n).map(|i| [(i % n) as f32 * 2.0 - 88.0, (i / n) as f32 * 2.0 - 216.0, ((i % n) as f32 * 0.3).sin() * 9.0 + ((i * 7919) % 13) as f32]).collect();
        let mut tris = vec![];
        for y in 0..n - 1 {
            for x in 0..n - 1 {
                let a = (y * n + x) as u16;
                tris.extend([[a, a + 1, a + n as u16], [a + 1, a + n as u16 + 1, a + n as u16]]);
            }
        }
        let m = build(&points, &tris).unwrap();
        let mut all = ask(&m, [-1e4; 3], [1e4; 3]);
        all.sort();
        assert_eq!(all, (0..tris.len() as u32).collect::<Vec<_>>());
        let mut extra = 0;
        for i in 0..400 {
            let at = [(i * 37 % 170) as f32 - 85.0, (i * 53 % 170) as f32 - 213.0, (i % 20) as f32 - 5.0];
            let (lo, hi) = (at, at.map(|v| v + 0.7));
            let got = ask(&m, lo, hi);
            let touch: Vec<u32> = (0..tris.len() as u32).filter(|&t| { let b = bounds(&points, &tris[t as usize], [0.0; 3], 1.0); (0..3).all(|k| b.0[k] <= hi[k] as f64 && b.1[k] >= lo[k] as f64) }).collect();
            assert!(touch.iter().all(|t| got.contains(t)), "{i}: {touch:?} {got:?}");
            extra += got.len() - touch.len();
        }
        assert!(extra < 400 * 24, "{extra}");
    }
}
