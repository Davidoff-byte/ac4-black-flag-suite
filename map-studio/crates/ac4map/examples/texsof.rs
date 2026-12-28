//! What a record inside a file points at, by name. args: forge filename recordhex
use ac4map::{datafile::Datafile, query}; use std::collections::HashMap;
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]); let l = query::load_entries(f).unwrap().entries; let want = u64::from_str_radix(&a[3], 16).unwrap();
    let mut names: HashMap<u64, (u32, String, String)> = HashMap::new(); let mut body = vec![];
    for e in &l { let Ok(b) = query::read_entry_bytes(f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&b) else { continue };
        for r in &d.records { names.entry(r.id).or_insert((r.class, r.name.clone(), e.info.name.clone())); if r.id == want && e.info.name == a[2] { body = r.body.clone(); } } }
    for o in 0..body.len().saturating_sub(7) { let v = u64::from_le_bytes(body[o..o + 8].try_into().unwrap()); if v >> 32 == 0 || v >> 32 > 63 { continue } if let Some(n) = names.get(&v) { println!("{o:#x} {v:#x} {:08X} {} in {}", n.0, n.1, n.2); } } }
