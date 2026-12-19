//! Records of every datafile in a forge that hold BuildTag TAG (class 0xB332698E followed by the tag). args: forge taghex [max]
use ac4map::{datafile::Datafile, query};
use std::collections::BTreeMap;
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let t = u32::from_str_radix(&a[2], 16).unwrap(); let max: usize = a.get(3).map(|s| s.parse().unwrap()).unwrap_or(40);
    let mut k = 0xB332_698Eu32.to_le_bytes().to_vec(); k.extend_from_slice(&t.to_le_bytes()); let mut by: BTreeMap<u32, usize> = BTreeMap::new(); let mut shown = 0;
    for e in query::load_entries(&f).unwrap().entries.iter() { let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&raw) else { continue };
        for r in d.records.iter().filter(|r| r.body.windows(8).any(|w| w == &k[..])) { *by.entry(r.class).or_default() += 1; if shown < max { shown += 1; println!("{} [{:08X}] {:#x} {:08X} '{}'", e.info.name, e.info.type_hash, r.id, r.class, r.name); } } }
    println!("by class: {by:08X?}"); }
