//! Records that mention records of one class of a file. args: game dir, class hex, maps...
use ac4map::{datafile::Datafile, query};
use std::collections::*;
fn main() { let a: Vec<String> = std::env::args().collect(); let g = std::path::Path::new(&a[1]); let want = u32::from_str_radix(&a[2], 16).unwrap();
    let all = |m: &str| -> Vec<(String, Datafile)> { let p = g.join(format!("{m}.forge")); query::load_entries(&p).unwrap().entries.iter().filter(|e| ![0xa2b7e917u32, 0x415d9568].contains(&e.info.type_hash)).filter_map(|e| Some((e.info.name.clone(), Datafile::parse(&query::read_entry_bytes(&p, e.offset, e.size_on_disk as u32).ok()?).ok()?))).collect() };
    let mut t: BTreeMap<u64, String> = BTreeMap::new(); for m in ["DataPC", "DataPC_extra"] { for (_, d) in all(m) { for r in d.records { if r.class == want { t.insert(r.id, r.name); } } } }
    for (i, n) in &t { println!("{i:x} {n}"); }
    for m in &a[3..] { println!("== {m}"); for (f, d) in all(m) { for r in &d.records { let hit: BTreeSet<&str> = r.body.windows(8).filter_map(|w| t.get(&u64::from_le_bytes(w.try_into().unwrap()))).map(|s| s.as_str()).collect(); if !hit.is_empty() && !t.contains_key(&r.id) { println!("  {f} / {:x} {} [{:08x}]: {:?}", r.id, r.name, r.class, hit); } } } } }
