//! Which parts of whole buildings (stamps.rs) are solid and climbable, and what solid objects without a picture stand inside
//! them. args: forge
use ac4map::{datafile::Datafile, entity::{self, ENTITY_CLASS}, ground, halves::Halves, hashes::crc32, modmap::{copy_problem, is_scenery, merged_flags}, query, stamps};
use std::collections::*;
fn main() {
    let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]); let es = query::load_entries(p).unwrap().entries;
    let halves = Halves::read(p, &es).unwrap(); let st = stamps::find(p, &es, &halves, 3).unwrap();
    let files: HashSet<u64> = es.iter().filter(|e| e.info.type_hash == ground::MESH_SHAPE).map(|e| e.file_id).collect();
    let has = |b: &[u8], n: &str| { let h = crc32(n).to_le_bytes(); b.windows(4).any(|w| w == h) };
    struct E { name: String, cell: String, vis: bool, body: bool, shape: bool, guide: bool, merged: bool, layer: i32, at: [f32; 3], problem: Option<&'static str>, half: bool }
    let mut all: HashMap<u64, E> = HashMap::new();
    for e in es.iter().filter(|e| e.info.name.starts_with("Cell") && e.info.name.ends_with("_DataBlock")) {
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        let recs: HashSet<u64> = d.records.iter().filter(|r| r.class == ground::MESH_SHAPE).map(|r| r.id).collect();
        for r in d.records.iter().filter(|r| r.class == ENTITY_CLASS) {
            let shape = r.body.windows(8).any(|w| { let v = u64::from_le_bytes(w.try_into().unwrap()); recs.contains(&v) || files.contains(&v) }) || ["BoxShape", "ConvexVerticesShape", "CylinderShape", "CapsuleShape"].iter().any(|n| has(&r.body, n));
            let Ok(Some(t)) = entity::parse_transform(&r.body[13.min(r.body.len())..]) else { continue };
            let layer = r.body.windows(4).position(|w| w == 0x43EF_99C2u32.to_le_bytes()).and_then(|o| r.body.get(o + 4)).map_or(-1, |b| *b as i32);
            all.entry(r.id).or_insert(E { name: r.name.clone(), cell: e.info.name.clone(), vis: has(&r.body, "Visual"), body: is_scenery(&r.body), shape, guide: has(&r.body, "GuidanceSystem"), merged: merged_flags(&r.body).iter().any(|&o| r.body[o] == 1), layer, at: t.translation(), problem: copy_problem(&d, r).0, half: halves.of(r.id).is_some() });
        }
    }
    let (mut n, mut solid, mut guide, mut merged) = (0, 0, 0, 0); let mut lay: BTreeMap<i32, usize> = BTreeMap::new(); let mut no: BTreeMap<String, usize> = BTreeMap::new(); let mut hid: BTreeMap<String, usize> = BTreeMap::new(); let (mut noguide, mut hiddenin) = (0, 0);
    for s in &st { let mut g = false; let mut near = 0;
        for q in &s.pieces { let id = u64::from_str_radix(q.id.trim_start_matches("0x"), 16).unwrap(); let e = &all[&id]; n += 1; if e.shape { solid += 1 } else { *no.entry(e.name.clone()).or_default() += 1 } if e.guide { guide += 1; g = true } if e.merged { merged += 1 } *lay.entry(e.layer).or_default() += 1; }
        if !g { noguide += 1 }
        // where it stands in the city: first piece's place minus its offset
        let q = &s.pieces[0]; let e = &all[&u64::from_str_radix(q.id.trim_start_matches("0x"), 16).unwrap()]; let c = [e.at[0] - q.m[12], e.at[1] - q.m[13], e.at[2] - q.m[14]]; let inside: HashSet<u64> = s.pieces.iter().map(|q| u64::from_str_radix(q.id.trim_start_matches("0x"), 16).unwrap()).collect();
        for (id, x) in &all { if inside.contains(id) || !(x.shape || x.guide) { continue } if (x.at[0] - c[0]).abs() < s.size[0] / 2.0 && (x.at[1] - c[1]).abs() < s.size[1] / 2.0 && x.at[2] - c[2] > -2.0 && x.at[2] - c[2] < s.size[2] + 2.0 { near += 1; *hid.entry(format!("{} vis {} body {} guide {} half {} {}", x.name.trim_end_matches(|c: char| c.is_ascii_digit()), x.vis, x.body, x.guide, x.half, x.problem.unwrap_or(""))).or_default() += 1; } }
        if near > 0 { hiddenin += 1 } }
    println!("{} buildings, {n} parts: solid {solid}, with climbing holds {guide}, in the merged shape {merged}; layers {lay:?}; buildings without any hold {noguide}, with other solid things inside {hiddenin}", st.len());
    let mut v: Vec<_> = no.into_iter().collect(); v.sort_by_key(|x| std::cmp::Reverse(x.1)); println!("not solid: {} kinds", v.len()); v.iter().take(25).for_each(|x| println!("  {:4} {}", x.1, x.0));
    let mut v: Vec<_> = hid.into_iter().collect(); v.sort_by_key(|x| std::cmp::Reverse(x.1)); println!("left out: {} kinds", v.len()); v.iter().take(40).for_each(|x| println!("  {:4} {}", x.1, x.0));
}
