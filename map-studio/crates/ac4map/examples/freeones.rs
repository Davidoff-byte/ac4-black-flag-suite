//! Layer-free entities whose name contains a word: cell, id, position, records/companions they need, ids they name that the map lacks. args: forge, word...
use ac4map::{datafile::Datafile, entity, modmap, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::PathBuf::from(&a[1]);
    for e in &query::load_entries(&f).unwrap().entries {
        if e.info.type_hash != modmap::GRID_CELL_DATA_BLOCK || !e.info.name.starts_with("Cell") { continue; }
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records[1..].iter().filter(|r| r.class == 0x0984_415E && r.table_extra.is_empty() && a[2..].iter().any(|w| r.name.contains(w.as_str()))) {
            let t = entity::parse_transform(&r.body[13..]).ok().flatten().map(|t| t.translation());
            println!("{} {:#x} {} {:?} body {} prefix {}", e.info.name, r.id, r.name, t, r.body.len(), r.prefix.len());
        }
    }
}
