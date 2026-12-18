//! What a placed object and its scripts refer to outside themselves, and whether a cell of another map holds it.
//! args: forge, cell, object hex, other forge
use ac4map::{datafile::Datafile, modmap, query};
use std::collections::*;
fn cell(f: &str, n: &str) -> Datafile { let p = std::path::Path::new(f); let e = query::load_entries(p).unwrap().entries.into_iter().find(|e| e.info.name == n).unwrap(); Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).unwrap() }
fn main() { let a: Vec<String> = std::env::args().collect(); let d = cell(&a[1], &a[2]); let id = u64::from_str_radix(&a[3], 16).unwrap();
    let by: HashMap<u64, &ac4map::datafile::Record> = d.records.iter().map(|r| (r.id, r)).collect(); let comp: BTreeMap<u64, u8> = modmap::companion_flags(&d.prefetch).unwrap().into_iter().collect();
    let mut todo = vec![id]; let mut seen = BTreeSet::new(); let (mut recs, mut files) = (vec![], BTreeSet::new());
    while let Some(i) = todo.pop() { if !seen.insert(i) { continue } let r = by[&i]; recs.push(i); for o in 0..r.body.len().saturating_sub(7) { let v = u64::from_le_bytes(r.body[o..o + 8].try_into().unwrap()); if by.contains_key(&v) && v != d.records[0].id { todo.push(v) } else if comp.contains_key(&v) { files.insert(v); } } }
    println!("{} records, {} files", recs.len(), files.len());
    let p = std::path::Path::new(&a[4]); let mut held: HashMap<u64, Vec<String>> = HashMap::new(); let mut listed: HashMap<u64, Vec<String>> = HashMap::new(); let es = query::load_entries(p).unwrap().entries; let own: HashSet<u64> = es.iter().map(|e| e.file_id).collect();
    for e in es.iter().filter(|e| e.info.type_hash == modmap::GRID_CELL_DATA_BLOCK || e.info.type_hash == 0xFBB63E47) { let Ok(b) = query::read_entry_bytes(p, e.offset, e.size_on_disk as u32) else { continue }; let Ok(x) = Datafile::parse(&b) else { continue }; for r in &x.records { if recs.contains(&r.id) { held.entry(r.id).or_default().push(e.info.name.clone()) } } for (c, _) in modmap::companion_flags(&x.prefetch).unwrap_or_default() { if files.contains(&c) { listed.entry(c).or_default().push(e.info.name.clone()) } } }
    for i in &recs { println!("rec {i:#x} {:08X} {} {} B  there: {:?}", by[i].class, by[i].name, by[i].body.len(), held.get(i).map(|v| v.iter().take(4).collect::<Vec<_>>())) }
    for i in &files { println!("file {i:#x} flag {} in forge {} listed {:?}", comp[i], own.contains(i), listed.get(i).map(|v| v.iter().take(4).collect::<Vec<_>>())) } }
