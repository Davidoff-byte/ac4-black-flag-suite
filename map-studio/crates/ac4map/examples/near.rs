//! Scenery whose own bounds' middle lies in the (grown) bounds of the nth object of a family. args: forge, family, n, grow
use ac4map::{datafile::Datafile, entity::{self, ENTITY_CLASS}, modmap::*, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]); let n: usize = a[3].parse().unwrap(); let g: f32 = a[4].parse().unwrap();
    let mut all = std::collections::BTreeMap::new(); let vis = ac4map::hashes::crc32("Visual").to_le_bytes();
    for e in query::load_entries(p).unwrap().entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK && e.info.name.starts_with("Cell")) { let Ok(d) = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records.iter().filter(|r| r.class == ENTITY_CLASS) { let h = 0x4AEC_3476u32.to_le_bytes(); let Some(o) = r.body.windows(4).rposition(|w| w == h) else { continue }; if o + 28 > r.body.len() { continue }
            let Ok(Some(t)) = entity::parse_transform(&r.body[13..]) else { continue }; let t = t.translation();
            let b: Vec<f32> = r.body[o + 4..o + 28].chunks(4).enumerate().map(|(i, c)| f32::from_le_bytes(c.try_into().unwrap()) + t[i % 3]).collect();
            all.insert(r.id, (r.name.clone(), e.info.name.clone(), t, b, is_scenery(&r.body), r.body.windows(4).any(|w| w == vis), copy_problem(&d, r))); } }
    let x = all.values().filter(|x| x.0.starts_with(&a[2])).nth(n).unwrap().clone(); println!("{:?}", x);
    for (id, y) in &all { let m: [f32; 3] = std::array::from_fn(|k| (y.3[k] + y.3[k + 3]) / 2.0); if (0..3).all(|k| m[k] > x.3[k] - g && m[k] < x.3[k + 3] + g) { println!("{id:X} {} {} {:.1?} size {:.1?} scenery {} vis {} {:?}", y.0, &y.1[..9], y.2, [y.3[3] - y.3[0], y.3[4] - y.3[1], y.3[5] - y.3[2]], y.4, y.5, y.6); } } }
