//! Where characters can stand: the walkable triangles of a `NavMesh` inside a `NavMeshManager_NNNNN` record.
//!
//! Layout (read from Havana, squares 237, 268-270 and 301; the counts check each other):
//! `u32 nv, nv x f32x3 (world metres), u32 nt, nt x {u64 0, u32 crc32("NavMeshTriangle")}, u32 3nt, 3nt x u16 corner,
//! u32 3nt, 3nt x u16 neighbour, u32 nt, nt x u8 kind`. Kind 0 is refused when the game puts a character down
//! (0x47F1C0). In the game 8 of 8 placed animals that appeared stood on kind != 0; some walkable spots stayed empty.

use crate::hashes::crc32;

pub type Triangle = [[f32; 3]; 3];

/// All triangles a character can be put on. Empty when the record holds none.
pub fn walkable(b: &[u8]) -> Vec<Triangle> {
    let h = crc32("NavMeshTriangle").to_le_bytes();
    let (mut out, mut o) = (vec![], 12);
    while o + 4 <= b.len() {
        match if b[o..o + 4] == h { block(b, o - 12, &h) } else { None } {
            Some((mut t, end)) => { out.append(&mut t); o = end }
            None => o += 1,
        }
    }
    out
}

/// Move every corner of a record's meshes up or down by what `lift` says for its place. Returns how many moved.
///
/// The game finds the triangle under a point with the same kind of search tree as solid ground has (0x7E3C90 asks it
/// through 0x540650), so each changed mesh gets a new one. After the mesh's lists stand `f32x4` lowest - 0.1,
/// `f32x4` highest + 0.1, `f32x4` offset and scale, `u32 n`, n bytes of tree, filled up to 16 with CD.
pub fn lift(b: &mut Vec<u8>, lift: impl Fn([f32; 3]) -> f32) -> Result<usize, String> {
    let h = crc32("NavMeshTriangle").to_le_bytes();
    let (mut n, mut o) = (0, 12);
    while o + 4 <= b.len() {
        let end = if b[o..o + 4] == h { block(b, o - 12, &h).map(|x| x.1) } else { None };
        let Some(end) = end else { o += 1; continue };
        let (at, nv) = corners(b, o - 12).unwrap();
        let points = |b: &[u8]| -> Vec<[f32; 3]> { b[at..at + 12 * nv].chunks(12).map(|c| std::array::from_fn(|k| f32_at(c, 4 * k))).collect() };
        let (old, mut moved) = (points(b), 0);
        for (c, p) in b[at..at + 12 * nv].chunks_mut(12).zip(&old) {
            let up = lift(*p);
            if up != 0.0 {
                c[8..12].copy_from_slice(&(p[2] + up).to_le_bytes());
                moved += 1;
            }
        }
        if moved > 0 {
            let nt = u32_at(b, o - 12).unwrap();
            let tris: Vec<[u16; 3]> = b[o - 4 + 12 * nt..][..6 * nt].chunks(6).map(|c| std::array::from_fn(|k| u16::from_le_bytes([c[2 * k], c[2 * k + 1]]))).collect();
            let (t, len) = tree(b, end, &old, &tris).ok_or("the search tree of a walkable mesh is not where I know it")?;
            let mut m = crate::mopp::build(&points(b), &tris)?;
            m.code.resize(m.code.len().next_multiple_of(16), 0xCD);
            let (lo, hi) = reach(&points(b), &tris);
            let mut new = Vec::new();
            lo.iter().map(|v| v - 0.1).chain([0.0]).chain(hi.iter().map(|v| v + 0.1)).chain([0.0]).chain(m.place).for_each(|v| new.extend(v.to_le_bytes()));
            new.extend((m.code.len() as u32).to_le_bytes());
            new.extend(m.code);
            b.splice(t..t + 52 + len, new);
            n += moved;
        }
        o = end;
    }
    Ok(n)
}

fn f32_at(b: &[u8], o: usize) -> f32 {
    f32::from_le_bytes(b[o..o + 4].try_into().unwrap())
}

/// Lowest and highest of the corners in use.
fn reach(p: &[[f32; 3]], t: &[[u16; 3]]) -> ([f32; 3], [f32; 3]) {
    t.iter().flatten().fold(([f32::INFINITY; 3], [f32::NEG_INFINITY; 3]), |a, &i| (std::array::from_fn(|k| a.0[k].min(p[i as usize][k])), std::array::from_fn(|k| a.1[k].max(p[i as usize][k]))))
}

/// Where the search tree of a mesh stands, and the length of its code. Its bounds tell it apart.
fn tree(b: &[u8], from: usize, p: &[[f32; 3]], t: &[[u16; 3]]) -> Option<(usize, usize)> {
    let (lo, hi) = reach(p, t);
    (from..b.len().saturating_sub(52)).find_map(|o| {
        let near = |o: usize, v: &[f32; 3], d: f32| (0..3).all(|k| (f32_at(b, o + 4 * k) - v[k] - d).abs() < 0.02);
        let len = u32_at(b, o + 48)?;
        (near(o, &lo, -0.1) && near(o + 16, &hi, 0.1) && near(o + 32, &lo, 0.0) && b.len() >= o + 52 + len).then_some((o, len))
    })
}

/// Where the corners stand that end at `o`, and how many.
fn corners(b: &[u8], o: usize) -> Option<(usize, usize)> {
    let nv = (3..=o.saturating_sub(4) / 12).find(|n| u32_at(b, o - 4 - 12 * n) == Some(*n))?;
    Some((o - 12 * nv, nv))
}

fn u32_at(b: &[u8], o: usize) -> Option<usize> {
    Some(u32::from_le_bytes(b.get(o..o + 4)?.try_into().ok()?) as usize)
}

/// One mesh, `o` at its triangle count.
fn block(b: &[u8], o: usize, h: &[u8; 4]) -> Option<(Vec<Triangle>, usize)> {
    let nt = u32_at(b, o)?;
    let idx = o.checked_add(4 + nt.checked_mul(12)?)?;
    if nt == 0 || b.get(idx - 4..idx)? != h || u32_at(b, idx)? != 3 * nt {
        return None;
    }
    let next = idx + 4 + 6 * nt;
    let kinds = next + 4 + 6 * nt;
    if u32_at(b, next)? != 3 * nt || u32_at(b, kinds)? != nt || b.len() < kinds + 4 + nt {
        return None;
    }
    let (at, nv) = corners(b, o)?;
    let corner = |i: usize| -> Option<[f32; 3]> {
        let v = u16::from_le_bytes(b[idx + 4 + 2 * i..][..2].try_into().ok()?) as usize;
        (v < nv).then(|| std::array::from_fn(|k| f32::from_le_bytes(b[at + 12 * v + 4 * k..][..4].try_into().unwrap())))
    };
    let mut out = vec![];
    for t in (0..nt).filter(|t| b[kinds + 4 + t] != 0) {
        out.push([corner(3 * t)?, corner(3 * t + 1)?, corner(3 * t + 2)?]);
    }
    Some((out, kinds + 4 + nt))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reads_only_walkable() {
        let mut b = vec![7u8; 5];
        b.extend(4u32.to_le_bytes());
        for v in [[0f32, 0., 1.], [2., 0., 1.], [0., 2., 1.], [2., 2., 1.]] { v.iter().for_each(|x| b.extend(x.to_le_bytes())) }
        b.extend(2u32.to_le_bytes());
        for _ in 0..2 { b.extend([0u8; 8]); b.extend(crc32("NavMeshTriangle").to_le_bytes()) }
        for list in [[0u16, 1, 2, 1, 3, 2], [9; 6]] { b.extend(6u32.to_le_bytes()); list.iter().for_each(|x| b.extend(x.to_le_bytes())) }
        b.extend(2u32.to_le_bytes());
        b.extend([0x10, 0]);
        assert_eq!(walkable(&b), vec![[[0., 0., 1.], [2., 0., 1.], [0., 2., 1.]]]);
        assert!(walkable(&b[..b.len() - 1]).is_empty());
    }

    /// Lifting all of Cozumel's walkable ground and putting it back: every mesh has its tree, and a new tree finds the
    /// triangles the game's own one finds.
    #[test]
    fn trees_are_found() {
        use crate::{datafile::Datafile, mopp, query};
        let f = crate::paths::game_dir().join("DataPC_Cozumel.forge");
        let Ok(l) = query::load_entries(&f) else { return };
        let (mut seen, mut asked) = (0, 0);
        for e in l.entries.iter().filter(|e| e.info.type_hash == 0xAC2B_BF68) {
            let d = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
            for r in d.records.iter().filter(|r| r.class == 0x0B4C_E0E0) {
                let h = crc32("NavMeshTriangle").to_le_bytes();
                let mut new = r.body.clone();
                lift(&mut new, |_| 3.0).unwrap();
                assert_eq!(walkable(&new).len(), walkable(&r.body).len());
                let mut o = 12;
                while o + 4 <= r.body.len() {
                    let Some((_, end)) = (r.body[o..o + 4] == h).then(|| block(&r.body, o - 12, &h)).flatten() else { o += 1; continue };
                    let (at, nv) = corners(&r.body, o - 12).unwrap();
                    let nt = u32_at(&r.body, o - 12).unwrap();
                    let p: Vec<[f32; 3]> = r.body[at..at + 12 * nv].chunks(12).map(|c| std::array::from_fn(|k| f32_at(c, 4 * k))).collect();
                    let t: Vec<[u16; 3]> = r.body[o - 4 + 12 * nt..][..6 * nt].chunks(6).map(|c| std::array::from_fn(|k| u16::from_le_bytes([c[2 * k], c[2 * k + 1]]))).collect();
                    let (w, len) = tree(&r.body, end, &p, &t).unwrap();
                    let theirs = mopp::Mopp { code: r.body[w + 52..w + 52 + len].to_vec(), place: std::array::from_fn(|k| f32_at(&r.body, w + 32 + 4 * k)) };
                    let mine = mopp::build(&p, &t).unwrap();
                    for q in p.iter().step_by(37) {
                        let (lo, hi) = (q.map(|v| v - 0.3), q.map(|v| v + 0.3));
                        let touch = |i: &u32| { let c = t[*i as usize].map(|i| p[i as usize]); (0..3).all(|k| c.iter().any(|c| c[k] <= hi[k]) && c.iter().any(|c| c[k] >= lo[k])) };
                        let sort = |m: &mopp::Mopp| { let mut v: Vec<u32> = mopp::ask(m, lo, hi).into_iter().filter(touch).collect(); v.sort(); v };
                        let (a, b) = (sort(&mine), sort(&theirs));
                        assert!(b.iter().all(|i| a.contains(i)), "{}: {a:?} {b:?}", r.name);
                        asked += 1;
                    }
                    seen += 1;
                    o = end;
                }
            }
        }
        println!("{seen} meshes, {asked} questions");
        assert!(seen == 198 && asked > 2500);
    }
}
