//! Try every distinct prop family of a city as a copy into one cell; count what builds and why the rest does not.
use ac4map::{datafile::Datafile, hashes::Dictionary, modmap::*, paths, query};
use std::collections::*;
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::Path::new(&a[1]);
    let es = query::load_entries(f).unwrap().entries;
    let mut fam: BTreeMap<String, (String, u64)> = BTreeMap::new();
    for e in es.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK && e.info.name.starts_with("Cell") && e.info.name != a[2]) {
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records.iter().filter(|r| r.class == 0x0984_415E && !merged_flags(&r.body).is_empty()) {
            fam.entry(r.name.trim_end_matches(|c: char| c.is_ascii_digit() || c == '_').to_string()).or_insert((e.info.name.clone(), r.id));
        }
    }
    let dict = Dictionary::load(&paths::hashes_hl()).unwrap();
    let (mut ok, mut bad) = (0, BTreeMap::<String, (usize, String)>::new());
    for (n, (df, id)) in fam.iter().take(a.get(3).and_then(|s| s.parse().ok()).unwrap_or(usize::MAX)) {
        let ed = MapEdits { adds: vec![Add { datafile: df.clone(), source_id: format!("{id:#x}"), into: Some(a[2].clone()), x: 100.0, y: -74.0, z: 2.4, matrix: None, swap: vec![], ship: None, quest: None, travel: None, place: None, from: None, ..Default::default() }], ..Default::default() };
        match build(f, &ed, "Cross", std::path::Path::new("work/cross"), &dict, Companions::Keep) {
            Ok(_) => ok += 1,
            Err(e) => { let k = if e.contains("works together") { "needs another object".into() } else if e.contains("game layer") { "game layer".into() } else { e.clone() }; let b = bad.entry(k).or_default(); b.0 += 1; b.1 = n.clone(); }
        }
    }
    println!("{} families, {ok} build", fam.len());
    for (k, v) in bad { println!("  {} x {k} (e.g. {})", v.0, v.1); }
}
