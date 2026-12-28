//! Control mods for a cell: the retail datafile verbatim ("raw") or parsed and re-serialised ("reser").
use ac4map::{datafile::Datafile, forgeout, query};
use std::path::Path;
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = Path::new(&a[1]);
    let es = query::load_entries(f).unwrap().entries;
    let e = es.iter().find(|e| e.info.name == a[2]).unwrap();
    let raw = query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap();
    let re = Datafile::parse(&raw).unwrap().serialize();
    for (n, stored) in [("MapNullRaw", raw), ("MapNullReser", re)] {
        println!("{n} {}", stored.len());
        let out = forgeout::OutEntry { file_id: e.file_id, type_hash: e.info.type_hash, name: a[2].clone(), stored };
        forgeout::write_forge(&Path::new("work/proof/Mods").join(n).join(format!("DataPC_{n}.forge")), f.parent().unwrap(), &[out]).unwrap();
    }
}
