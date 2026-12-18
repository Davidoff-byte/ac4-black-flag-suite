//! What a spawner of one map needs: every id it and its records in the cell mention, and which forges hold it as a file.
//! Also its build tags against other maps' world records. args: game dir, map, cell, object hex, other maps...
use ac4map::{datafile::Datafile, modmap, query};
use std::collections::*;
use std::path::Path;
fn read(p: &Path, f: impl Fn(&ac4map::layout::EntryRecord) -> bool) -> Vec<Datafile> { query::load_entries(p).unwrap().entries.iter().filter(|e| f(e)).filter_map(|e| Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).ok()?).ok()).collect() }
fn main() { let a: Vec<String> = std::env::args().collect(); let g = Path::new(&a[1]); let f = |m: &str| g.join(format!("DataPC_{m}.forge"));
    let d = read(&f(&a[2]), |e| e.info.name == a[3]).remove(0); let id = u64::from_str_radix(&a[4], 16).unwrap();
    let by: HashMap<u64, &ac4map::datafile::Record> = d.records.iter().map(|r| (r.id, r)).collect();
    let mut files: HashMap<u64, Vec<(String, String)>> = HashMap::new();
    for p in std::fs::read_dir(g).unwrap().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == "forge") && !p.file_name().unwrap().to_string_lossy().starts_with('_')) { for e in query::load_entries(&p).unwrap().entries { files.entry(e.file_id).or_default().push((p.file_stem().unwrap().to_string_lossy().replace("DataPC_", ""), e.info.name.clone())); } }
    let comp: BTreeMap<u64, u8> = modmap::companion_flags(&d.prefetch).unwrap().into_iter().collect();
    let mut todo = vec![id]; let mut seen = BTreeSet::new(); let mut out = BTreeSet::new(); let mut tags = BTreeSet::new();
    while let Some(i) = todo.pop() { if !seen.insert(i) { continue } let Some(r) = by.get(&i) else { continue }; println!("rec {i:x} {:08x} {} {} B", r.class, r.name, r.body.len()); tags.extend(modmap::build_tags(&r.body).into_iter().map(|t| t.1));
        for w in r.body.windows(8) { let v = u64::from_le_bytes(w.try_into().unwrap()); if v == d.records[0].id { continue } if by.contains_key(&v) { todo.push(v) } else if v > 0xFFFFF && files.contains_key(&v) { out.insert(v); } } }
    for v in &out { let h = &files[v]; println!("file {v:x} {} listed {} in {:?}", h[0].1, comp.contains_key(v), h.iter().map(|x| x.0.as_str()).collect::<Vec<_>>()); }
    println!("tags {tags:x?}");
    for m in &a[5..] { let mut t = BTreeSet::new(); for w in read(&f(m), |e| e.info.type_hash == 0xFBB63E47) { t.extend(modmap::build_tags(&w.records[0].body).into_iter().map(|t| t.1)); } println!("{m}: world has {} tags, of these {:x?}", t.len(), tags.iter().filter(|x| t.contains(x)).collect::<Vec<_>>()); } }
