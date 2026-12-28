//! What stands outside the rim of retail walkable meshes: ground height 0.5 m out minus the edge's, by edge code. args: dir of nav bins, forge
use ac4map::{datafile::Datafile, ground, query};
use std::collections::BTreeMap;
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[2]);
    let mut g = None;
    for e in query::load_entries(p).unwrap().entries.iter().filter(|e| e.info.name.starts_with("Cell00340")) { let d = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).unwrap(); if let Some(r) = d.records.iter().find(|r| ground::is_solid(r)) { g = Some(ground::Ground::read(&r.body).unwrap()); } }
    let g = g.unwrap(); let mut h: BTreeMap<(usize, &str), [usize; 5]> = BTreeMap::new();
    let mut buf = String::new(); std::io::Read::read_to_string(&mut std::io::stdin(), &mut buf).unwrap();
    for l in buf.lines() { let v: Vec<f32> = l.split_whitespace().map(|x| x.parse().unwrap()).collect(); let code = if v[0] == 65506.0 { "E2" } else { "E4" };
        let (Some(mid), Some(out)) = (g.height(v[2], v[3]), g.height(v[5], v[6])) else { continue };
        if (mid - v[4]).abs() > 0.4 { continue }
        let d = out - mid; let b = if d < -1.5 { 0 } else if d < -0.5 { 1 } else if d < 0.5 { 2 } else if d < 1.5 { 3 } else { 4 }; h.entry((v[1] as usize, code)).or_default()[b] += 1; }
    println!("outside is <-1.5 | <-.5 | level | >.5 | >1.5"); for (k, v) in h { println!("{k:?} {v:?}"); } }
