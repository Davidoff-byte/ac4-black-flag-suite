//! Forge entry names containing every given part (case-insensitive). args: forge parts...
use ac4map::query;
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]);
    let parts: Vec<String> = a[2..].iter().map(|s| s.to_lowercase()).collect();
    for e in query::load_entries(f).unwrap().entries { let n = e.info.name.to_lowercase(); if parts.iter().all(|p| n.contains(p.as_str())) { println!("{:#x} {:08X} {} {}", e.file_id, e.info.type_hash, e.info.name, e.size_on_disk); } } }
