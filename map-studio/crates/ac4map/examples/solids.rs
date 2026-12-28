//! Are MeshShape records readable, and do their points lie in their object's own bounds? args: forge
use ac4map::{datafile::Datafile, entity::ENTITY_CLASS, ground, modmap::is_scenery, query};
use std::collections::*;
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let (mut ok, mut bad, mut inb, mut out) = (0, 0, 0, 0); let mut ex = vec![]; let mut err: BTreeMap<String, usize> = BTreeMap::new();
    for e in query::load_entries(p).unwrap().entries.iter().filter(|e| e.info.name.ends_with("_DataBlock")) { let Ok(d) = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        let s: HashMap<u64, Result<(Vec<[f32; 3]>, Vec<[u16; 3]>), String>> = d.records.iter().filter(|r| r.class == ground::MESH_SHAPE).map(|r| (r.id, ground::solid_mesh(&r.body))).collect();
        for (_, v) in &s { match v { Ok(_) => ok += 1, Err(e) => { bad += 1; *err.entry(e.clone()).or_default() += 1 } } }
        for r in d.records.iter().filter(|r| r.class == ENTITY_CLASS && is_scenery(&r.body)) { let h = 0x4AEC_3476u32.to_le_bytes(); let Some(o) = r.body.windows(4).rposition(|w| w == h) else { continue };
            let b: Vec<f32> = r.body[o + 4..o + 28].chunks(4).map(|c| f32::from_le_bytes(c.try_into().unwrap())).collect();
            for w in r.body.windows(8) { if let Some(Ok((pt, _))) = s.get(&u64::from_le_bytes(w.try_into().unwrap())) {
                let lo: [f32; 3] = std::array::from_fn(|k| pt.iter().map(|p| p[k]).fold(f32::INFINITY, f32::min)); let hi: [f32; 3] = std::array::from_fn(|k| pt.iter().map(|p| p[k]).fold(f32::NEG_INFINITY, f32::max));
                if (0..3).all(|k| lo[k] >= b[k] - 0.2 && hi[k] <= b[k + 3] + 0.2) { inb += 1 } else { out += 1; if ex.len() < 12 { ex.push(format!("{} {lo:.1?} {hi:.1?} in {b:.1?}", r.name)) } } } } } }
    println!("shapes read {ok}, not {bad} {err:?}; inside their object {inb}, not {out}"); ex.iter().for_each(|e| println!("{e}")); }
