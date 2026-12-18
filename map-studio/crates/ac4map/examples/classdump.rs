//! First bytes of every file of a class. args: forge, class, bytes
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let c = u32::from_str_radix(&a[2], 16).unwrap(); let n: usize = a[3].parse().unwrap();
    for e in query::load_entries(&f).unwrap().entries.iter().filter(|e| e.info.type_hash == c) { let d = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap(); let b = &d.records[0].body; println!("{} {} {}", e.info.name, b.len(), b[..n.min(b.len())].iter().map(|x| format!("{x:02x}")).collect::<String>()); } }
