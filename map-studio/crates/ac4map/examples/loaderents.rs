//! The templates a map's Loader_ records hold, with their names. args: forge
use ac4map::{datafile::Datafile, query};
use std::collections::HashMap;
fn main() {
    let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let es = query::load_entries(&f).unwrap().entries;
    let names: HashMap<u64, String> = es.iter().map(|e| (e.file_id, e.info.name.clone())).collect();
    for e in es.iter().filter(|e| e.info.type_hash == 0xFBB6_3E47) {
        let d = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
        for r in d.records.iter().filter(|r| r.class == 0x0207_1BC3 && r.name.starts_with("Loader_")) {
            let b = &r.body; if b.len() < 35 { continue; } let n = u32::from_le_bytes(b[21..25].try_into().unwrap()) as usize;
            if b.len() != 25 + n * 49 + 10 { println!("{}: other shape", r.name); continue; }
            for k in 0..n { let o = 25 + k * 49; let tag = u32::from_le_bytes(b[o + 24..o + 28].try_into().unwrap()); let t = u64::from_le_bytes(b[o + 30..o + 38].try_into().unwrap());
                println!("{} | tag {tag:08X} | {t:#x} {}", r.name, names.get(&t).cloned().unwrap_or("?".into())); }
        }
    }
}
