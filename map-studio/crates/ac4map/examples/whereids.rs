//! Which forges hold the given file ids (name, type). args: idsfile forge...
use ac4map::query;
fn main() { let a: Vec<String> = std::env::args().collect(); let ids: Vec<u64> = std::fs::read_to_string(&a[1]).unwrap().split_whitespace().map(|s| u64::from_str_radix(s.trim_start_matches("0x"), 16).unwrap()).collect();
    let mut found = std::collections::HashSet::new();
    for f in &a[2..] { for e in query::load_entries(std::path::Path::new(f)).unwrap().entries { if ids.contains(&e.file_id) { found.insert(e.file_id); println!("{:#x} {} [{:08X}] in {}", e.file_id, e.info.name, e.info.type_hash, f.rsplit('/').next().unwrap()); } } }
    for i in ids { if !found.contains(&i) { println!("{i:#x} NOWHERE"); } } }
