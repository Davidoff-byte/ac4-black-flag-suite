//! TagRules "Loader_" records of a map's world file, and of every other file of that forge. args: forge [all]
use ac4map::{datafile::Datafile, query};
fn main() {
    let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap()); let all = std::env::args().nth(2).is_some();
    for e in query::load_entries(&f).unwrap().entries {
        if !all && e.info.type_hash != 0xFBB6_3E47 { continue; }
        let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue };
        let Ok(d) = Datafile::parse(&raw) else { continue };
        for r in &d.records { if r.class == 0x0207_1BC3 { let want: Vec<u32> = std::env::args().skip(3).map(|a| u32::from_str_radix(&a, 16).unwrap()).collect(); if !want.is_empty() && !want.iter().any(|t| r.body.windows(4).any(|w| w == t.to_le_bytes())) { continue; } println!("{} {:#x} | {} {:#x} {} B", e.info.name, e.file_id, r.name, r.id, r.body.len()); } }
    }
}
