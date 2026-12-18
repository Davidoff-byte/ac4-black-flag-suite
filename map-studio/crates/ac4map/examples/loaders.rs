//! The character loaders of world files: rule, templates named in it, and whether the world lists them as companions. args: names.tsv, forge...
use ac4map::{datafile::Datafile, query};
use std::collections::*;
fn main() { let a: Vec<String> = std::env::args().collect(); let names: HashMap<u64, (String, String)> = std::fs::read_to_string(&a[1]).unwrap().lines().filter_map(|l| { let f: Vec<&str> = l.split('\t').collect(); Some((u64::from_str_radix(f[0], 16).ok()?, (f[1].into(), f[4].into()))) }).collect();
    for p in &a[2..] { let p = std::path::Path::new(p); for e in query::load_entries(p).unwrap().entries.iter().filter(|e| e.info.type_hash == 0xFBB63E47) {
        let d = match Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()) { Ok(d) => d, Err(x) => { println!("{x}"); continue } };
        println!("== {} {:x} {} records, {} B prefetch", e.info.name, e.file_id, d.records.len(), d.prefetch.len());
        let pre: HashSet<u64> = d.prefetch.windows(8).map(|w| u64::from_le_bytes(w.try_into().unwrap())).collect();
        for r in d.records.iter().filter(|r| r.class == 0x02071bc3 || r.name.contains("Loader")) {
            let t: BTreeSet<String> = r.body.windows(8).map(|w| u64::from_le_bytes(w.try_into().unwrap())).filter_map(|v| names.get(&v).filter(|n| n.0 == "971a842e" || n.0 == "f29157b2").map(|n| format!("{}{}", n.1, if pre.contains(&v) { "" } else { " (NOT LISTED)" }))).collect();
            println!("  {:x} {} {} B: {:?}", r.id, r.name, r.body.len(), t); } } } }
