//! Record classes of entries of a type (default World), with counts and a sample name. args: forge [typehex] [namepart]
use ac4map::{datafile::Datafile, query};
use std::collections::BTreeMap;
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let t = a.get(2).map(|s| u32::from_str_radix(s, 16).unwrap()).unwrap_or(ac4map::newmap::WORLD);
    for e in query::load_entries(&f).unwrap().entries.iter().filter(|e| e.info.type_hash == t && a.get(3).map_or(true, |p| e.info.name.contains(p.as_str()))) {
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        let mut c: BTreeMap<u32, (usize, String)> = BTreeMap::new(); for r in &d.records { let x = c.entry(r.class).or_insert((0, r.name.clone())); x.0 += 1; }
        println!("== {} {:#x} ({} records)", e.info.name, e.file_id, d.records.len()); for (k, (n, s)) in c { println!("  {k:08X} x{n} {s}"); } }
}
