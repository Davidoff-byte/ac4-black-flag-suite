//! BuildTags of life.txt's people records (CaribbeanSea forge). args: forge life.txt
use ac4map::{datafile::Datafile, query};
use std::collections::{HashMap, BTreeSet};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]);
    let mut want: HashMap<String, Vec<(u64, String)>> = HashMap::new();
    for l in std::fs::read_to_string(&a[2]).unwrap().lines() { let c: Vec<&str> = l.split('\t').collect(); if c.len() < 4 || c[0] != "people" { continue } want.entry(c[1].to_string()).or_default().push((u64::from_str_radix(c[2], 16).unwrap(), c[3].to_string())); }
    let k = 0xB332_698Eu32.to_le_bytes();
    for e in query::load_entries(&f).unwrap().entries.iter().filter(|e| want.contains_key(&e.info.name)) { let d = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
        for (id, n) in &want[&e.info.name] { if let Some(r) = d.records.iter().find(|r| r.id == *id) { let b = &r.body;
            let t: BTreeSet<String> = (0..b.len().saturating_sub(7)).filter(|&o| b[o..o+4] == k).map(|o| format!("{:08X}", u32::from_le_bytes(b[o+4..o+8].try_into().unwrap()))).collect();
            println!("{n}\t{}", t.into_iter().collect::<Vec<_>>().join(",")); } } } }
