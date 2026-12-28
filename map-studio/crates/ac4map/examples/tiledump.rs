//! Ground tiles of a map, each body in a file. args: forge out
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]); std::fs::create_dir_all(&a[2]).unwrap();
    for e in query::load_entries(f).unwrap().entries.iter() { let Ok(b) = query::read_entry_bytes(f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&b) else { continue };
        for r in &d.records { let k = match r.class { 0xE1C7_2FA2 => "mesh", 0x0984_415E if r.name.contains("_Terrain_") => "ent", 0x0984_415E if r.body.windows(4).any(|w| w == 0xDBB7_3B9Bu32.to_le_bytes()) => "ent", _ => continue };
            std::fs::write(format!("{}/{k}_{}_{:x}_{}.bin", a[2], r.name, r.id, e.info.name), &r.body).unwrap(); } } }
