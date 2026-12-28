//! Which file of a forge holds each id. args: forge, file with hex ids
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]);
    let ids: std::collections::HashSet<u64> = std::fs::read_to_string(&a[2]).unwrap().lines().filter_map(|l| u64::from_str_radix(l.trim_start_matches("0x"), 16).ok()).collect();
    for e in query::load_entries(&f).unwrap().entries { let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        let h: Vec<_> = d.records.iter().filter(|r| ids.contains(&r.id)).collect();
        if !h.is_empty() { println!("{} {:#x}: {} ids, e.g. {:?}", e.info.name, e.file_id, h.len(), h.iter().take(4).map(|r| format!("{:08X} {}", r.class, r.name)).collect::<Vec<_>>()); } } }
