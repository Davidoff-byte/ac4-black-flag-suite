//! The files of a mod forge: class, name, records with their ids. args: forge
use ac4map::{datafile::Datafile, query};
fn main() { let p = std::env::args().nth(1).unwrap(); let p = std::path::Path::new(&p);
    for e in query::load_entries(p).unwrap().entries { let Ok(d) = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()) else { println!("{:x} {} ?", e.file_id, e.info.name); continue };
        let r: Vec<_> = d.records.iter().skip(1).take(6).map(|r| format!("{:x}:{:08x}:{}", r.id, r.class, r.name)).collect(); println!("{:x} {:08x} {} n={} {:?}", e.file_id, e.info.type_hash, e.info.name, d.records.len(), r); } }
