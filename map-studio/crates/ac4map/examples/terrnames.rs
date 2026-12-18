//! Entity names in the places of a forge that match a word, by prefix before the last '_', with counts and spread. args: forge word
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let l = query::load_entries(p).unwrap(); let mut m: std::collections::BTreeMap<String, (u32, [f32; 4])> = Default::default();
    for e in l.entries.iter().filter(|e| e.info.name.starts_with("Cell")) { let Ok(b) = query::read_entry_bytes(p, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&b) else { continue };
        for r in d.records.iter().filter(|r| r.class == ac4map::entity::ENTITY_CLASS && r.name.to_lowercase().contains(&a[2].to_lowercase())) {
            let k = r.name.rsplit_once('_').map_or(r.name.clone(), |x| x.0.to_string()); let pos = ac4map::ground::position(&r.body).unwrap_or([0.0; 3]);
            let s = m.entry(k).or_insert((0, [f32::MAX, f32::MIN, f32::MAX, f32::MIN])); s.0 += 1; s.1 = [s.1[0].min(pos[0]), s.1[1].max(pos[0]), s.1[2].min(pos[1]), s.1[3].max(pos[1])]; } }
    for (k, (n, b)) in m { println!("{n:5} {k}  x {:.0}..{:.0} y {:.0}..{:.0}", b[0], b[1], b[2], b[3]); } }
