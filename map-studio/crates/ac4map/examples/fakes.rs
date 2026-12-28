//! The files called *_Fakes of a forge: id, size, records by class. args: forges...
use ac4map::{datafile::Datafile, query};
fn main() { for a in std::env::args().skip(1) { let p = std::path::Path::new(&a); for e in query::load_entries(p).unwrap().entries.iter().filter(|e| e.info.name.contains("Fakes")) {
    let b = query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap(); let Ok(d) = Datafile::parse(&b) else { println!("{a} {} {:#x}: not a datafile", e.info.name, e.file_id); continue };
    let mut n = std::collections::BTreeMap::<u32, (usize, usize)>::new(); for r in &d.records { let x = n.entry(r.class).or_default(); x.0 += 1; x.1 += r.body.len(); }
    println!("{a} {} {:#x} type {:08x} {} bytes, {} records: {:x?}, lists {} files", e.info.name, e.file_id, e.info.type_hash, e.size_on_disk, d.records.len(), n, ac4map::modmap::companions(&d.prefetch).map_or(0, |c| c.len())); } } }
