//! Files of a forge: id class name. args: forge
fn main() { let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap()); for e in ac4map::query::load_entries(&f).unwrap().entries { println!("{:#x} {:08X} {}", e.file_id, e.info.type_hash, e.info.name); } }
