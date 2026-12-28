//! Where ids are: files and records, in every forge whose name matches. args: folder, part of forge name ("" all), ids
use ac4map::{datafile::Datafile, query}; use std::collections::*;
fn main() { let a: Vec<String> = std::env::args().collect(); let ids: HashSet<u64> = a[3..].iter().map(|s| u64::from_str_radix(s, 16).unwrap()).collect(); let mut n: HashMap<u64, usize> = HashMap::new();
    for e in std::fs::read_dir(&a[1]).unwrap().flatten() { let p = e.path(); let f = p.file_name().unwrap().to_string_lossy().to_string(); if !f.ends_with(".forge") || f.starts_with('_') || !f.contains(&a[2]) { continue }
        for x in query::load_entries(&p).unwrap().entries { if ids.contains(&x.file_id) { println!("{:x} FILE {f} {}", x.file_id, x.info.name); }
            if let Ok(d) = query::read_entry_bytes(&p, x.offset, x.size_on_disk as u32).map_err(|e| e.to_string()).and_then(|b| Datafile::parse(&b)) { for r in d.records.iter().filter(|r| ids.contains(&r.id)) { let c = n.entry(r.id).or_default(); *c += 1; if *c < 4 { println!("{:x} in {f} {} as {} class {:x} {} B", r.id, x.info.name, r.name, r.class, r.body.len()); } } } } }
    for i in ids { if !n.contains_key(&i) { println!("{i:x} nowhere as a record"); } } }
