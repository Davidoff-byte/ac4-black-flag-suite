//! Names of entities without a visual, per map. args: forge
use ac4map::{datafile::Datafile, query, hashes::crc32};
use std::collections::BTreeMap;
fn main() { let a = std::env::args().nth(1).unwrap(); let p = std::path::Path::new(&a); let v = crc32("Visual").to_le_bytes(); let mut m: BTreeMap<String, (usize, String, usize)> = BTreeMap::new();
    for e in query::load_entries(p).unwrap().entries { if e.info.type_hash != 0xac2bbf68 && e.info.type_hash != 0xFBB63E47 { continue } let Ok(raw) = query::read_entry_bytes(p, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&raw) else { continue };
        for r in &d.records[..] { if r.body.windows(4).any(|w| w == v) { continue } let n = format!("{:08x} {}", r.class, r.name.trim_end_matches(|c: char| c.is_ascii_digit() || c == '_')); let x = m.entry(n).or_insert((0, e.info.name.clone(), r.body.len())); x.0 += 1; } }
    for (n, (c, f, l)) in m { println!("{c}\t{n}\t{f}\t{l}"); } }
