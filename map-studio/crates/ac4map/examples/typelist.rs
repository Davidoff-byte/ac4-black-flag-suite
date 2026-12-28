//! Names of a forge's entries of one type. args: forge type-hex
use ac4map::query;
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]); let t = u32::from_str_radix(&a[2], 16).unwrap();
    for e in query::load_entries(p).unwrap().entries.iter().filter(|e| e.info.type_hash == t) { println!("{:>9} {}", e.size_on_disk, e.info.name); } }
