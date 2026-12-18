//! World-space f32x3 copies of an entity's own position anywhere in its body, by kind and by what precedes them. args: forge
use ac4map::{datafile::Datafile, entity, entity::ENTITY_CLASS, hashes::Dictionary, modmap::life_kind, query};
use std::collections::BTreeMap;
fn main() {
    let p = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let dict = Dictionary::load(&ac4map::paths::hashes_hl()).unwrap();
    let mut n: BTreeMap<String, (usize, String)> = BTreeMap::new();
    for e in query::load_entries(&p).unwrap().entries.iter().filter(|e| e.info.type_hash == 0xAC2B_BF68) {
        let b = query::read_entry_bytes(&p, e.offset, e.size_on_disk as u32).unwrap();
        for r in Datafile::parse(&b).unwrap().records.iter().filter(|r| r.class == ENTITY_CLASS && life_kind(r).is_some()) {
            let Ok(Some(t)) = entity::parse_transform(&r.body[13..]) else { continue };
            let want = t.translation();
            if want[0].abs() < 5.0 || want[1].abs() < 5.0 { continue }
            let f = |o: usize| f32::from_le_bytes(r.body[o..o + 4].try_into().unwrap());
            for o in 80..r.body.len().saturating_sub(16) {
                if (0..3).all(|k| (f(o + 4 * k) - want[k]).abs() < 0.5) {
                    // nearest class hash before
                    let c = (4..64).find_map(|d| { let h = u32::from_le_bytes(r.body[o - d..o - d + 4].try_into().unwrap()); (h > 0xFFFF).then(|| dict.lookup(h)).flatten().map(|s| format!("{s}+{}", d - 4)) }).unwrap_or_default();
                    let x = n.entry(format!("{} {c} then {}", life_kind(r).unwrap(), f(o + 12))).or_default();
                    x.0 += 1; x.1 = r.name.clone();
                }
            }
        }
    }
    for (k, (a, s)) in n { println!("{a} {k} {s}") }
}
