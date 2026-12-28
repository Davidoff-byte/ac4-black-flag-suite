//! In a built map: has every scenery object with a body its own collision (merged flag 0), a readable shape that came along, and
//! climbing holds where the source has them? args: built forge, game folder
use ac4map::{datafile::Datafile, entity::{self, ENTITY_CLASS}, ground::MESH_SHAPE, hashes::crc32, modmap::{is_scenery, merged_flags}, query};
use std::collections::*;
fn main() {
    let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]); let es = query::load_entries(p).unwrap().entries;
    let has = |b: &[u8], n: &str| { let h = crc32(n).to_le_bytes(); b.windows(4).any(|w| w == h) };
    let mut shapes: HashSet<u64> = es.iter().filter(|e| e.info.type_hash == MESH_SHAPE).map(|e| e.file_id).collect(); let mut cells = vec![];
    for e in &es { if let Ok(b) = query::read_entry_bytes(p, e.offset, e.size_on_disk as u32) { if let Ok(d) = Datafile::parse(&b) { shapes.extend(d.records.iter().filter(|r| r.class == MESH_SHAPE).map(|r| r.id)); if e.info.name.ends_with("_DataBlock") { cells.push((e.info.name.clone(), d)); } } } }
    for (n, d) in &cells { let (mut body, mut merged, mut shape, mut holds) = (0, 0, 0, 0); let mut bare: BTreeMap<String, usize> = BTreeMap::new();
        for r in d.records.iter().filter(|r| r.class == ENTITY_CLASS && is_scenery(&r.body)) { let _ = entity::parse_transform(&r.body[13..]); body += 1; if merged_flags(&r.body).iter().any(|&o| r.body[o] == 1) { merged += 1; }
            if r.body.windows(8).any(|w| shapes.contains(&u64::from_le_bytes(w.try_into().unwrap()))) || ["BoxShape", "ConvexVerticesShape", "CylinderShape", "CapsuleShape", "SphereShape"].iter().any(|s| has(&r.body, s)) { shape += 1; } else { *bare.entry(r.name.trim_end_matches(|c: char| c.is_ascii_digit() || c == '_').into()).or_default() += 1; }
            if has(&r.body, "GuidanceSystem") { holds += 1; } }
        println!("{n}: {body} bodies, still in a merged shape {merged}, with a shape in this file {shape}, with holds {holds}; without a shape here: {} kinds {:?}", bare.len(), bare.iter().take(8).collect::<Vec<_>>()); }
}
