//! Does Datafile parse+serialize give the same bytes for one file? args: forge, file id (hex)
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]); let id = u64::from_str_radix(&a[2], 16).unwrap();
    let l = query::load_entries(p).unwrap(); let e = l.entries.iter().find(|e| e.file_id == id).expect("no file");
    let raw = query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap();
    let d = Datafile::parse(&raw).unwrap(); let s = d.serialize();
    let d2 = Datafile::parse(&s).unwrap(); let same = d.records.len() == d2.records.len() && d.records.iter().zip(&d2.records).all(|(a, b)| a.id == b.id && a.class == b.class && a.body == b.body && a.name == b.name);
    println!("{} records, raw {} out {} records same after reparse {}", d.records.len(), raw.len(), s.len(), same);
    if raw != s { let i = raw.iter().zip(s.iter()).position(|(a,b)| a!=b); println!("first diff {:?}", i); } }
