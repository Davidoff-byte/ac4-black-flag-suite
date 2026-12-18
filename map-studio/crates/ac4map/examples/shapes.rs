//! Which collision shapes solid objects use: classes by name ending in Shape, embedded in the object or as a record/file it names. args: forge
use ac4map::{datafile::Datafile, entity::ENTITY_CLASS, hashes::crc32, modmap::is_scenery, query};
use std::collections::*;
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let names = ["MeshShape","BoxShape","SphereShape","CapsuleShape","CylinderShape","ConvexShape","ConvexVerticesShape","ListShape","MultiMeshShape","TransformShape","ConvexTransformShape","ConvexTranslateShape","MoppShape","ShapeInstance","CollisionShape","CompoundShape","MultiSphereShape","TriangleShape","PlaneShape","HeightFieldShape","RigidBody","MeshShapeInstance","ConvexHullShape","PolytopeShape"];
    let h: HashMap<u32, &str> = names.iter().map(|n| (crc32(n), *n)).collect();
    let es = query::load_entries(p).unwrap().entries; let files: HashMap<u64, u32> = es.iter().map(|e| (e.file_id, e.info.type_hash)).collect();
    let mut by: BTreeMap<Vec<&str>, (usize, String)> = BTreeMap::new(); let mut rec: BTreeMap<&str, usize> = BTreeMap::new();
    for e in es.iter() { if let Some(n) = h.get(&e.info.type_hash) { *rec.entry(n).or_default() += 1; } }
    println!("files {rec:?}"); let mut rr: BTreeMap<&str, usize> = BTreeMap::new();
    for e in es.iter().filter(|e| e.info.name.ends_with("_DataBlock")) { let Ok(d) = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        let recs: HashMap<u64, u32> = d.records.iter().map(|r| (r.id, r.class)).collect();
        for r in &d.records { if let Some(n) = h.get(&r.class) { *rr.entry(n).or_default() += 1; } 
            if r.class != ENTITY_CLASS || !is_scenery(&r.body) { continue }
            let mut s: BTreeSet<&str> = r.body.windows(4).filter_map(|w| h.get(&u32::from_le_bytes(w.try_into().unwrap())).copied()).collect();
            for w in r.body.windows(8) { let v = u64::from_le_bytes(w.try_into().unwrap()); if let Some(n) = recs.get(&v).and_then(|c| h.get(c)) { s.insert(if *n == "MeshShape" { "->MeshShape rec" } else { n }); } if let Some(n) = files.get(&v).and_then(|c| h.get(c)) { s.insert(if *n == "MeshShape" { "->MeshShape file" } else { "->other file" }); } }
            let x = by.entry(s.into_iter().collect()).or_insert((0, r.name.clone())); x.0 += 1; } }
    println!("records {rr:?}"); for (k, v) in by { println!("{:6} {k:?} {}", v.0, v.1); } }
