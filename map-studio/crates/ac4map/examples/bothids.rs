//! Records (not class 85C817C3 ground materials) whose body holds all given ids. args: forge id...
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let es = query::load_entries(&f).unwrap().entries;
    let ids: Vec<[u8; 8]> = a[2..].iter().map(|s| u64::from_str_radix(s.trim_start_matches("0x"), 16).unwrap().to_le_bytes()).collect();
    let mut n = 0;
    for e in &es { if e.info.type_hash == 0xA2B7E917 { continue; } let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&raw) else { continue };
        for r in d.records.iter().filter(|r| r.class != 0x85C8_17C3) { if ids.iter().all(|i| r.body.windows(8).any(|w| w == i)) { n += 1; if n < 15 { println!("{} rec {:#x} class {:08X} len {}", e.info.name, r.id, r.class, r.body.len()); } } } }
    println!("{n} records"); }
