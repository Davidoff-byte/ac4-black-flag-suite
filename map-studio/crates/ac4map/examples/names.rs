//! Forge entries whose name holds any of the words. args: forge word...
use ac4map::query;
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    for e in query::load_entries(p).unwrap().entries.iter().filter(|e| a[2..].iter().any(|w| e.info.name.to_lowercase().contains(&w.to_lowercase()))) { println!("{:08X} {:>9} {}", e.info.type_hash, e.size_on_disk, e.info.name); } }
