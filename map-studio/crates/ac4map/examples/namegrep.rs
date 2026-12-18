//! Record names (and class) in a forge that contain any of the given substrings. args: forge sub1 [sub2...]
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]); let mut n = 0;
    for e in query::load_entries(f).unwrap().entries.iter() {
        let Ok(b) = query::read_entry_bytes(f, e.offset, e.size_on_disk as u32) else { continue };
        let Ok(d) = Datafile::parse(&b) else { continue };
        for r in d.records.iter().filter(|r| a[2..].iter().any(|s| r.name.contains(s.as_str()))) { n += 1; if n <= 60 { println!("{} id {:X} class {:08X} {} B in {:X} {}", r.name, r.id, r.class, r.body.len(), e.file_id, d.records.first().map(|q| q.name.as_str()).unwrap_or("")); } }
    } println!("total {n}"); }
