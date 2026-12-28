//! Texts of the game. args: forge, package hex, numbers or "~word"
use ac4map::{datafile::Datafile, query, text};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]); let id = u64::from_str_radix(&a[2], 16).unwrap(); let e = query::load_entries(f).unwrap().entries.into_iter().find(|e| e.file_id == id).unwrap(); let d = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()).unwrap(); let b = text::data(&d.records[0].body).expect("layout");
    for q in &a[3..] { match q.strip_prefix('~') { Some(w) => for i in 0..1_000_000 { if let Some(t) = text::lookup(b, i) { if t.to_lowercase().contains(w) { println!("{i} {t:?}") } } }, None => println!("{q} {:?}", text::lookup(b, q.parse().unwrap())) } } }
