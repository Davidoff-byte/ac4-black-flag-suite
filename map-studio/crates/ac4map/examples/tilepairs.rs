//! Ground tiles of a built map whose near and far shapes disagree in place or height. args: forge
use ac4map::{datafile::Datafile, entity::ENTITY_CLASS, ground, query};
use std::collections::BTreeMap;
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let (mut mesh, mut at): (BTreeMap<String, Vec<u8>>, BTreeMap<String, Vec<[f32; 3]>>) = Default::default();
    for x in query::load_entries(p).unwrap().entries.iter() { let Ok(d) = Datafile::parse(&query::read_entry_bytes(p, x.offset, x.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records { if ground::tile_size(&r.name).is_none() { continue } if r.class == ENTITY_CLASS { at.entry(r.name.clone()).or_default().push(ground::position(&r.body).unwrap()); } else if r.class == ac4map::terrain::TERRAIN_CHUNK_MESH { mesh.insert(r.name.clone(), r.body); } } }
    for (n, v) in &at { if v.len() > 1 { println!("{n}: {} places {v:?}", v.len()); } }
    let mut h: BTreeMap<(i32, i32), Vec<(f32, String)>> = BTreeMap::new();
    for (n, b) in &mesh { let Some(q) = at.get(n) else { println!("{n}: no place"); continue }; let p = q[0]; let k = u32::from_le_bytes(b[0x52..0x56].try_into().unwrap()) as usize;
        for v in b[0x8E..0x8E + 20 * k].chunks(20) { let f = |o: usize| p[o / 2] - i16::from_le_bytes([v[o], v[o + 1]]) as f32 / 256.0; h.entry(((f(0) / 2.0).round() as i32, (f(2) / 2.0).round() as i32)).or_default().push((f(4), n.clone())); } }
    let mut bad: BTreeMap<String, usize> = BTreeMap::new();
    for v in h.values() { let mut z: Vec<f32> = v.iter().map(|x| x.0).collect(); z.sort_by(f32::total_cmp); let m = z[z.len() / 2]; for (q, n) in v { if (q - m).abs() > 0.6 { *bad.entry(n.clone()).or_default() += 1; } } }
    println!("{} tiles, {} points; tiles off: {bad:?}", mesh.len(), h.len()); }
