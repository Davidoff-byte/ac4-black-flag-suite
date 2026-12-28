//! Copy a mod forge, leaving some files out. args: in forge, out forge, ids (hex)...
use ac4map::{forgeout::{self, OutEntry}, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]); let drop: Vec<u64> = a[3..].iter().map(|s| u64::from_str_radix(s.trim_start_matches("0x"), 16).unwrap()).collect();
    let v: Vec<OutEntry> = query::load_entries(f).unwrap().entries.iter().filter(|e| e.info.name != "GlobalMetaFile" && !drop.contains(&e.file_id)).map(|e| OutEntry { file_id: e.file_id, type_hash: e.info.type_hash, name: e.info.name.clone(), stored: query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap() }).collect();
    println!("{} files {}", v.len(), forgeout::write_forge_meta(std::path::Path::new(&a[2]), &ac4map::paths::game_dir(), &v, None).unwrap()); }
