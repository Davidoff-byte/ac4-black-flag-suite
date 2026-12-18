//! Scenery families with size and why not copyable. args: forge
use ac4map::{datafile::Datafile, entity::ENTITY_CLASS, modmap::*, query};
use std::collections::*;
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let mut m: BTreeMap<String, (usize, [f32; 3], BTreeSet<String>, bool)> = BTreeMap::new();
    let vis = ac4map::hashes::crc32("Visual").to_le_bytes();
    for e in query::load_entries(p).unwrap().entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK && e.info.name.starts_with("Cell")) { let Ok(d) = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records.iter().filter(|r| r.class == ENTITY_CLASS && is_scenery(&r.body)) { let h = 0x4AEC_3476u32.to_le_bytes(); let Some(o) = r.body.windows(4).rposition(|w| w == h) else { continue }; if o + 28 > r.body.len() { continue }
            let b: Vec<f32> = r.body[o + 4..o + 28].chunks(4).map(|c| f32::from_le_bytes(c.try_into().unwrap())).collect();
            let fam = r.name.trim_end_matches(|c: char| c.is_ascii_digit()).trim_end_matches('_').to_string();
            let x = m.entry(fam).or_insert((0, [0.; 3], BTreeSet::new(), false)); x.0 += 1; for k in 0..3 { x.1[k] = x.1[k].max(b[k + 3] - b[k]); }
            x.3 |= r.body.windows(4).any(|w| w == vis); let (why, own) = copy_problem(&d, r); if let Some(w) = why { x.2.insert(w.into()); } else if own { x.2.insert("own".into()); } else { x.2.insert("ok".into()); } } }
    let mut v: Vec<_> = m.into_iter().collect(); v.sort_by(|a, b| b.1.1[0].total_cmp(&a.1.1[0])); for (n, x) in v { println!("{:4} {:5.1?} vis {} {n} {:?}", x.0, x.1, x.3 as u8, x.2); } }
