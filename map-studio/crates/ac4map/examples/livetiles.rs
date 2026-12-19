//! Ground tiles of a built map, for the in-game editor's live ground: mesh id, entity id, x y z, size, corners, triangles,
//! name. And the solid's id. args: forge out.txt
use ac4map::{datafile::Datafile, ground, query, terrain};
use std::collections::BTreeMap;
use std::io::Write;
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::PathBuf::from(&a[1]);
    let mut ents: BTreeMap<String, (u64, [f32; 3])> = BTreeMap::new();
    let mut meshes: Vec<(u64, String, usize, usize)> = vec![];
    let mut out = std::fs::File::create(&a[2]).unwrap();
    for e in &query::load_entries(&f).unwrap().entries {
        let Ok(b) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue };
        let Ok(d) = Datafile::parse(&b) else { continue };
        for r in &d.records {
            if ground::is_solid(r) { writeln!(out, "solid {:X} {}", r.id, r.name).unwrap(); }
            if r.class == terrain::TERRAIN_CHUNK_MESH {
                let (p, t) = terrain::tile(&r.body).map(|(p, t)| (p.len(), t.len() / 3)).unwrap_or((0, 0));
                meshes.push((r.id, r.name.clone(), p, t));
            } else if r.class == 0x0984_415E && ground::tile_size(&r.name).is_some() {
                if let Ok(p) = ground::position(&r.body) { ents.insert(r.name.clone(), (r.id, p)); }
            }
        }
    }
    for (id, n, p, t) in meshes {
        let Some((eid, at)) = ents.get(&n) else { continue };
        writeln!(out, "tile {id:X} {eid:X} {} {} {} {} {p} {t} {n}", at[0], at[1], at[2], ground::tile_size(&n).unwrap()).unwrap();
    }
}
