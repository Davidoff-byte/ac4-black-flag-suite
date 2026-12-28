//! Entries (tag, template) of a world's TagRules records whose name has PART, plus every TagRules record naming TAG. args: forge PART [taghex]
use ac4map::{datafile::Datafile, query};
use std::collections::HashMap;
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let tag = a.get(3).map(|s| u32::from_str_radix(s, 16).unwrap());
    let es = query::load_entries(&f).unwrap().entries; let names: HashMap<u64, String> = es.iter().map(|e| (e.file_id, e.info.name.clone())).collect();
    for e in es.iter().filter(|e| e.info.type_hash == 0xFBB6_3E47 || e.info.type_hash == 0x0207_1BC3) { let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records.iter().filter(|r| r.class == 0x0207_1BC3) { let b = &r.body;
            let hit = tag.map_or(false, |t| (0..b.len().saturating_sub(3)).any(|o| b[o..o+4] == t.to_le_bytes()));
            if !r.name.contains(a[2].as_str()) && !hit { continue }
            println!("== {} '{}' {} B{}", e.info.name, r.name, b.len(), if hit { " HAS TAG" } else { "" });
            if b.len() < 35 { continue } let n = u32::from_le_bytes(b[21..25].try_into().unwrap()) as usize;
            if b.len() == 25 + n * 49 + 10 { for c in b[25..25 + n * 49].chunks(49) { let t = u32::from_le_bytes(c[24..28].try_into().unwrap()); let tm = u64::from_le_bytes(c[30..38].try_into().unwrap()); println!("   tag {t:08X} -> {tm:#x} {}", names.get(&tm).cloned().unwrap_or_default()); } } } } }
