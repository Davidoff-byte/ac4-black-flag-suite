//! Which spawners carry typed values that look like ids. args: forge
use ac4map::{datafile::Datafile, entity::ENTITY_CLASS, hashes::Dictionary, modmap::life_kind, query};
use std::collections::BTreeMap;
fn main() {
    let p = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let dict = Dictionary::load(&ac4map::paths::hashes_hl()).unwrap();
    let mut n: BTreeMap<String, (usize, usize, String)> = BTreeMap::new();
    for e in query::load_entries(&p).unwrap().entries.iter().filter(|e| e.info.type_hash == 0xAC2B_BF68) {
        let b = query::read_entry_bytes(&p, e.offset, e.size_on_disk as u32).unwrap();
        for r in Datafile::parse(&b).unwrap().records.iter().filter(|r| r.class == ENTITY_CLASS) {
            let Some(k) = life_kind(r) else { continue };
            let hit = (13..r.body.len().saturating_sub(11)).any(|o| {
                let id = u64::from_le_bytes(r.body[o..o + 8].try_into().unwrap());
                let c = u32::from_le_bytes(r.body[o + 8..o + 12].try_into().unwrap());
                id >> 32 == 1 && (id as u32 == 0 || dict.lookup(id as u32).is_some()) && c != 0 && dict.lookup(c).is_some()
            });
            let x = n.entry(k.to_string()).or_default();
            x.0 += 1;
            if hit { x.1 += 1; x.2 = r.name.clone() }
        }
    }
    for (k, (a, h, s)) in n { println!("{k}: {h} of {a} hit, e.g. {s}") }
}
