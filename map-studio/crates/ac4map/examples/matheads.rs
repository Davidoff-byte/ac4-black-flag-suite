//! Material bodies by name: the first bytes and the last. args: forge, name parts
use ac4map::{datafile::Datafile, query}; use std::collections::*;
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]); let mut seen = HashSet::new();
  for e in query::load_entries(f).unwrap().entries { let Ok(d) = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()) else { continue }; for r in d.records.iter().filter(|r| r.class == 0x85C8_17C3 && a[2..].iter().any(|n| r.name.contains(n.as_str()))) { if seen.insert(r.id) { println!("{} {:x} {}\n  {}", r.name, r.id, r.body.len(), r.body[13..].iter().take(150).map(|b| format!("{b:02x}")).collect::<Vec<_>>().join(" ")); } } } }
