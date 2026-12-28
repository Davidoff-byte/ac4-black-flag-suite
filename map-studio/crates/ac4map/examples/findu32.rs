//! Records that hold a 32-bit value, grid cells counted only. args: values (hex, comma separated), forges...
use ac4map::{datafile::Datafile, query};
use std::collections::BTreeMap;
fn main() { let a: Vec<String> = std::env::args().collect(); let want: Vec<u32> = a[1].split(',').map(|x| u32::from_str_radix(x, 16).unwrap()).collect();
    for f in &a[2..] { let p = std::path::Path::new(f); let mut cells: BTreeMap<u32, usize> = BTreeMap::new(); println!("== {}", p.file_name().unwrap().to_string_lossy());
        for e in query::load_entries(p).unwrap().entries { if [0xa2b7e917u32, 0x415d9568].contains(&e.info.type_hash) { continue } let Ok(raw) = query::read_entry_bytes(p, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&raw) else { continue };
            for r in &d.records { for w in &want { let k = w.to_le_bytes(); let at: Vec<usize> = (0..r.body.len().saturating_sub(3)).filter(|&o| r.body[o..o + 4] == k).collect(); if at.is_empty() { continue } if e.info.type_hash == 0xac2bbf68 { *cells.entry(*w).or_default() += 1; continue } println!("  {w:08x} in {:x} {} [{:08x}] rec {:x} {} [{:08x}] {} B at {:x?}", e.file_id, e.info.name, e.info.type_hash, r.id, r.name, r.class, r.body.len(), &at[..at.len().min(4)]); } } }
        println!("  in cells: {:x?}", cells); } }
