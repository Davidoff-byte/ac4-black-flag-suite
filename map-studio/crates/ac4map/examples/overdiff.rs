//! For each game file an installed map replaces: is the map's copy the same as the one in each retail forge? args: map forge, retail forges...
use ac4map::{datafile::Datafile, query};
use std::collections::BTreeMap;
type R = BTreeMap<u64, (u32, String, u32)>;
fn recs(p: &std::path::Path, e: &ac4map::layout::EntryRecord) -> R { Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).map(|d| d.records.iter().map(|r| (r.id, (r.class, r.name.clone(), crc(&r.body)))).collect()).unwrap_or_default() }
fn crc(b: &[u8]) -> u32 { b.iter().fold(0x811c9dc5u32, |h, b| (h ^ *b as u32).wrapping_mul(0x01000193)) }
fn main() {
    let a: Vec<String> = std::env::args().collect(); let m = std::path::Path::new(&a[1]);
    let own: Vec<_> = query::load_entries(m).unwrap().entries.into_iter().filter(|e| e.file_id != 0x10).collect();
    for f in &a[2..] { let f = std::path::Path::new(f); let l = query::load_entries(f).unwrap().entries; let (mut same, mut n) = (0, 0);
        for o in &own { let Some(r) = l.iter().find(|e| e.file_id == o.file_id) else { continue }; n += 1;
            let (x, y) = (recs(m, o), recs(f, r)); if x == y { same += 1; continue }
            let gone: Vec<_> = y.iter().filter(|(k, _)| !x.contains_key(k)).collect(); let new = x.keys().filter(|k| !y.contains_key(k)).count(); let diff = x.iter().filter(|(k, v)| y.get(k).is_some_and(|w| w != *v)).count();
            println!("  {:x} {} class {:08x}: {} records lost, {} new, {} other. lost: {:?}", o.file_id, o.info.name, o.info.type_hash, gone.len(), new, diff, gone.iter().take(3).map(|g| format!("{:x} {:08x} {}", g.0, g.1.0, g.1.1)).collect::<Vec<_>>());
        }
        println!("{}: {} shared with the map, {} the same", f.file_name().unwrap().to_string_lossy(), n, same); }
}
