//! body[76] of every texture of a forge: counts per value, and per name prefix. args: forge
use ac4map::{datafile::Datafile, query};
use std::collections::BTreeMap;
fn main() { let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap()); let es = query::load_entries(&f).unwrap().entries; let mut c: BTreeMap<(u8, String), usize> = BTreeMap::new();
    for e in es.iter().filter(|e| e.info.type_hash == 0xA2B7E917) { let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&raw) else { continue }; let b = &d.records[0].body; if b.len() < 80 { continue; }
        let kind = e.info.name.split('_').next().unwrap_or("").to_string(); *c.entry((b[76], kind)).or_default() += 1; if b[76] == 0x0d && e.info.name.contains("Diffuse") { println!("{}", e.info.name); } }
    for ((v, k), n) in c { println!("{v:#04x} {k} {n}"); } }
