//! Which cells list or name each ClutterMeshData file, where in the cell's own file it is named, and its place in the forge. args: forge
use ac4map::{datafile::Datafile, modmap, query};
use std::collections::BTreeMap;
fn main() {
    let p = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let es = query::load_entries(&p).unwrap().entries;
    let c: BTreeMap<u64, String> = es.iter().filter(|e| e.info.type_hash == 0xEEED_0831).map(|e| (e.file_id, e.info.name.clone())).collect();
    println!("{} clutter files", c.len());
    let mut by: BTreeMap<u64, Vec<String>> = BTreeMap::new();
    let mut n = 0;
    for e in es.iter().filter(|e| e.info.type_hash == 0xAC2B_BF68) {
        let Ok(b) = query::read_entry_bytes(&p, e.offset, e.size_on_disk as u32) else { continue };
        let d = Datafile::parse(&b).unwrap();
        let l = modmap::companions(&d.prefetch).unwrap_or_default();
        let mut any = false;
        for id in c.keys() {
            let listed = l.contains(id);
            let named = d.records.iter().filter(|r| r.body.windows(8).any(|w| w == id.to_le_bytes())).map(|r| r.name.clone()).collect::<Vec<_>>();
            if listed || !named.is_empty() { any = true; by.entry(*id).or_default().push(format!("{}{}{}", e.info.name.replace("_DataBlock", ""), if listed { "+list" } else { "" }, if named.is_empty() { String::new() } else { format!("+{}", named.join("/")) })); }
        }
        n += any as usize;
    }
    println!("{n} cells with clutter");
    for (id, v) in by { println!("{id:#x} {} : {} cells {}", c[&id], v.len(), v.iter().take(6).cloned().collect::<Vec<_>>().join(" ")); }
}
