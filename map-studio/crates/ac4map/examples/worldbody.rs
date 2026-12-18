//! Write a map's world record body to a file. args: forge, out
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]); let e = query::load_entries(p).unwrap().entries.into_iter().find(|e| e.info.type_hash == 0xFBB63E47).unwrap(); std::fs::write(&a[2], &Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).unwrap().records[0].body).unwrap(); }
