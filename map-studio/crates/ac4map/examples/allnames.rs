//! Every entry of a forge: type, size, name. args: forge
use ac4map::query;
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    for e in query::load_entries(p).unwrap().entries.iter() { println!("{:08X} {:>9} {}", e.info.type_hash, e.size_on_disk, e.info.name); } }
