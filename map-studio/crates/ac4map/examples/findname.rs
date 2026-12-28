//! Records whose name has PART in a forge's datafiles: entry, id, class. args: forge PART
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]);
    for e in query::load_entries(&f).unwrap().entries.iter() { let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records.iter().filter(|r| r.name.contains(a[2].as_str())) { println!("{} {:#x} {:08X} '{}' {}", e.info.name, r.id, r.class, r.name, r.body.len()); } } }
