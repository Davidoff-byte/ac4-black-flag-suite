//! Fourth corner value (+128 / -128) of every ground tile's points. args: forge
use ac4map::{datafile::Datafile, query}; use std::collections::BTreeMap;
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]); let mut m: BTreeMap<(String, Vec<i16>), Vec<String>> = BTreeMap::new();
    for x in query::load_entries(p).unwrap().entries.iter() { let Ok(d) = Datafile::parse(&query::read_entry_bytes(p, x.offset, x.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records { if r.class != ac4map::terrain::TERRAIN_CHUNK_MESH { continue } let b = &r.body; let k = u32::from_le_bytes(b[0x52..0x56].try_into().unwrap()) as usize; if b.len() < 0x8E + 20 * k { continue }
            let mut w: Vec<i16> = b[0x8E..0x8E + 20 * k].chunks(20).map(|c| i16::from_le_bytes([c[6], c[7]])).collect(); w.sort(); w.dedup();
            let lod = r.name.find("LOD").map(|i| r.name[i..i + 4].to_string()).unwrap_or_default(); let v = m.entry((lod, w)).or_default(); if !v.contains(&r.name) { v.push(r.name.clone()); } } }
    for ((l, w), v) in m { println!("{l} w {w:?}: {} tiles {:?}", v.len(), &v[..v.len().min(12)]); } }
