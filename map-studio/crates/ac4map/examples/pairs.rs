//! How plant halves name each other. args: forge
use ac4map::{datafile::Datafile, entity::ENTITY_CLASS, halves::Halves, modmap::{is_scenery, GRID_CELL_DATA_BLOCK}, query};
use std::collections::BTreeMap;
fn main() { let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap()); let mut h = Halves::default(); let mut cells = vec![];
    for e in query::load_entries(&f).unwrap().entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK) { let d = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap(); h.add(&e.info.name, &d); cells.push((e.info.name.clone(), d)); }
    let h = h.join(); let mut c: BTreeMap<String, (usize, String)> = BTreeMap::new();
    for (n, d) in &cells { for r in d.records.iter().filter(|r| r.class == ENTITY_CLASS) { let Some((oc, o)) = h.of(r.id) else { continue };
        let mut k = format!("{} ", if is_scenery(&r.body) { "solid" } else { "drawn" });
        for other in d.records.iter().filter(|x| x.class == ENTITY_CLASS && x.id != r.id) { for p in r.body.windows(8).enumerate().filter(|(_, w)| *w == other.id.to_le_bytes()).map(|x| x.0) { k += &format!("names {} {} before {:02x?}; ", if other.id == *o { "its half" } else { "ANOTHER" }, if oc == n { "same cell" } else { "other cell" }, &r.body[p.saturating_sub(7)..p]); } }
        let e = c.entry(k).or_insert((0, format!("{} {:#x} in {n}", r.name, r.id))); e.0 += 1; } }
    for (k, v) in c { println!("{} x {k} e.g. {}", v.0, v.1); } }
