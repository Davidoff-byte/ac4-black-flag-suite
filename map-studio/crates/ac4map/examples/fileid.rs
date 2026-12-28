//! File id of forge entries by entry name. args: forge name...
use ac4map::query;
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]);
    for e in query::load_entries(f).unwrap().entries.iter() { if a[2..].iter().any(|n| e.info.name == *n) { println!("{} {:X} {} B", e.info.name, e.file_id, e.size_on_disk); } } }
