//! Diffuse textures the ground materials of a map use, with how many materials use each. args: forge
use ac4map::{datafile::Datafile, query};
use std::collections::BTreeMap;
fn main() {
    let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let es = query::load_entries(&f).unwrap().entries;
    let names: BTreeMap<u64, String> = es.iter().map(|e| (e.file_id, e.info.name.clone())).collect();
    let mut seen: BTreeMap<u64, usize> = BTreeMap::new();
    for e in &es { let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&raw) else { continue };
        for r in d.records.iter().filter(|r| r.class == 0x85C8_17C3 && r.body.len() == 1061) {
            for o in [0x202usize, 0x243, 0x298, 0x2D9] { let i = u64::from_le_bytes(r.body[o..o + 8].try_into().unwrap()); *seen.entry(i).or_default() += 1; } } }
    for (i, n) in seen { println!("{n:5} {i:#x} {}", names.get(&i).cloned().unwrap_or("?".into())); }
}
