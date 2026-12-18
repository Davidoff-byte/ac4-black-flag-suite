//! Write one record's body to a file. args: forge, file hex, record hex, out
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let h = |s: &str| u64::from_str_radix(s, 16).unwrap(); let p = std::path::Path::new(&a[1]); let e = query::load_entries(p).unwrap().entries.into_iter().find(|e| e.file_id == h(&a[2])).unwrap(); let d = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).unwrap(); std::fs::write(&a[4], &d.records.iter().find(|r| r.id == h(&a[3])).unwrap().body).unwrap(); }
