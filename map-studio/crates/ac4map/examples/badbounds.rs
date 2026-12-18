//! Bounds of entities that `place` refuses. args: forge
use ac4map::{datafile::Datafile, entity::ENTITY_CLASS, hashes::crc32, modmap::life_kind, query};
use std::collections::BTreeMap;
fn main() {
    let p = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let h = crc32("BoundingVolume").to_le_bytes();
    let mut n: BTreeMap<String, (usize, String)> = BTreeMap::new();
    for e in query::load_entries(&p).unwrap().entries.iter().filter(|e| e.info.type_hash == 0xAC2B_BF68) {
        let b = query::read_entry_bytes(&p, e.offset, e.size_on_disk as u32).unwrap();
        for r in Datafile::parse(&b).unwrap().records.iter().filter(|r| r.class == ENTITY_CLASS) {
            for o in (8..r.body.len().saturating_sub(28)).filter(|&o| r.body[o..o + 4] == h) {
                let f: Vec<f32> = (0..6).map(|k| f32::from_le_bytes(r.body[o + 4 + 4 * k..o + 8 + 4 * k].try_into().unwrap())).collect();
                if f.iter().any(|v| !v.is_finite()) || (0..3).any(|k| f[k] > f[k + 3]) {
                    let x = n.entry(format!("{} {f:?}", life_kind(r).unwrap_or("prop"))).or_default();
                    x.0 += 1;
                    x.1 = format!("{} at {:?} body {} hash@{o} tail {:02x?}", r.name, ac4map::entity::parse_transform(&r.body[13..]).ok().flatten().map(|t| t.translation()), r.body.len(), &r.body[o + 28..(o + 40).min(r.body.len())]);
                }
            }
        }
    }
    for (k, (a, s)) in n { println!("{a} {k} {s}") }
}
