//! Oracle for the merged-collision flag: an entity is in its cell's MultiMeshShape list exactly when a flag is 1.
use ac4map::{datafile::Datafile, modmap::merged_flags, query};
use std::collections::*;
fn main() {
    for forge in std::env::args().skip(1) {
        let f = std::path::Path::new(&forge);
        let es = query::load_entries(f).unwrap().entries;
        let mut t: BTreeMap<(bool, Vec<u8>), (usize, String)> = BTreeMap::new();
        for e in es.iter().filter(|e| e.info.type_hash == 0xAC2B_BF68) {
            let Ok(d) = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
            let mut listed = HashSet::new();
            for r in &d.records { let b = &r.body; for o in 0..b.len().saturating_sub(12) { if b[o..o + 4] == 0x9A50_3477u32.to_le_bytes() {
                let n = u32::from_le_bytes(b[o + 8..o + 12].try_into().unwrap()) as usize;
                for i in 0..n { let k = o + 13 + i * 9; if k + 8 <= b.len() { listed.insert(u64::from_le_bytes(b[k..k + 8].try_into().unwrap())); } }
            } } }
            for r in d.records.iter().filter(|r| r.class == 0x0984_415E) {
                let mut v: Vec<u8> = merged_flags(&r.body).iter().map(|&o| r.body[o]).collect();
                if v.is_empty() { continue; }
                v.sort(); v.dedup();
                let x = t.entry((listed.contains(&r.id), v)).or_default(); x.0 += 1; x.1 = format!("{}@{}", r.name, e.info.name);
            }
        }
        println!("{forge}");
        for (k, v) in t { println!("  listed {} flag values {:?}: {} (e.g. {})", k.0, k.1, v.0, v.1); }
    }
}
