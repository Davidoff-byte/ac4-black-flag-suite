//! Write every NavMeshManager body of a forge to a folder as <cell>.bin. args: forge, out
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]); std::fs::create_dir_all(&a[2]).unwrap();
    for e in query::load_entries(p).unwrap().entries.iter().filter(|e| e.info.name.starts_with("Cell") && e.info.name.ends_with("_DataBlock")) {
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for (i, r) in d.records.iter().filter(|r| r.class == 0x0B4C_E0E0).enumerate() { std::fs::write(format!("{}/{}_{i}_{}.bin", a[2], &e.info.name[4..9], r.name), &r.body).unwrap(); }
        if !d.records.iter().any(|r| r.class == 0x0B4C_E0E0) { println!("{} has none ({} records)", e.info.name, d.records.len()); }
    } }
