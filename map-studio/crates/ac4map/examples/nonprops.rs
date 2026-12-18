//! Entities that are not plain props, grouped by name family: count, components, what they name, example. args: forge
use ac4map::{datafile::Datafile, hashes::Dictionary, modmap, paths, query};
use std::collections::{BTreeMap, BTreeSet, HashSet};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let dict = Dictionary::load(&paths::hashes_hl()).unwrap();
    let f = std::path::PathBuf::from(&a[1]);
    let mut g: BTreeMap<String, (usize, BTreeSet<String>, String, usize, usize)> = BTreeMap::new();
    for e in &query::load_entries(&f).unwrap().entries {
        if e.info.type_hash != modmap::GRID_CELL_DATA_BLOCK { continue; }
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        let ents: HashSet<u64> = d.records[1..].iter().filter(|r| r.class == 0x0984_415E).map(|r| r.id).collect();
        for r in d.records[1..].iter().filter(|r| r.class == 0x0984_415E) {
            if modmap::copy_problem(&d, r).0.is_none() { continue; }
            let fam = r.name.trim_end_matches(|c: char| c.is_ascii_digit()).trim_end_matches('_').to_string();
            let mut c = BTreeSet::new(); let mut links = 0; let mut o = 9;
            while o + 8 <= r.body.len() {
                let h = u32::from_le_bytes(r.body[o..o + 4].try_into().unwrap());
                if h > 0xFFFF && h & 0xFFFF != 0 { if let Some(n) = dict.lookup(h) { c.insert(n.to_string()); } }
                let x = u64::from_le_bytes(r.body[o..o + 8].try_into().unwrap());
                if x != r.id && ents.contains(&x) { links += 1; }
                o += 1;
            }
            let v = g.entry(fam).or_insert((0, c.clone(), format!("{} {:#x}", e.info.name, r.id), 0, 0));
            v.0 += 1; v.3 += links; v.4 += (!r.table_extra.is_empty()) as usize;
        }
    }
    let mut v: Vec<_> = g.into_iter().collect(); v.sort_by_key(|x| std::cmp::Reverse(x.1 .0));
    for (n, (k, c, ex, l, t)) in v {
        let skip = ["Entity", "BoundingVolume", "EntityDescriptor", "DataLayerFilter", "InertComponent", "RigidBody", "CollisionFilterInfo", "Visual", "LODSelectorInstance", "MeshInstanceData", "CompiledMeshInstance", "MeshInstanceMaterialInfo"];
        let c: Vec<_> = c.iter().filter(|x| !skip.contains(&x.as_str())).take(14).cloned().collect();
        println!("{k:5} {n} | links {l} layered {t} | {ex} | {}", c.join(","));
    }
}
