//! Objects stored in more than one grid cell. args: forge
use ac4map::{datafile::Datafile, modmap, query};
use std::collections::{BTreeMap, HashMap};
fn main() {
    let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let mut at: HashMap<u64, (Vec<String>, Vec<Vec<u8>>, String, bool)> = HashMap::new();
    for e in &query::load_entries(&f).unwrap().entries {
        if e.info.type_hash != modmap::GRID_CELL_DATA_BLOCK { continue; }
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records.iter().filter(|r| r.class == 0x0984_415E) {
            let v = at.entry(r.id).or_insert((vec![], vec![], r.name.clone(), modmap::copy_problem(&d, r).0.is_none()));
            v.0.push(e.info.name.clone()); v.1.push(r.body.clone());
        }
    }
    let many: Vec<_> = at.values().filter(|v| v.0.len() > 1).collect();
    println!("{} objects, {} in more than one cell ({} plain props), bodies differ in {}", at.len(), many.len(), many.iter().filter(|v| v.3).count(), many.iter().filter(|v| v.1.windows(2).any(|w| w[0] != w[1])).count());
    let mut fam: BTreeMap<String, usize> = BTreeMap::new();
    for v in &many { *fam.entry(v.2.trim_end_matches(|c: char| c.is_ascii_digit() || c == '_').to_string()).or_default() += 1; }
    let mut fam: Vec<_> = fam.into_iter().collect(); fam.sort_by_key(|x| std::cmp::Reverse(x.1));
    println!("{:?}", &fam[..fam.len().min(14)]);
    for v in many.iter().filter(|v| v.3).take(4) { println!("{} {:?}", v.2, v.0); }
}
