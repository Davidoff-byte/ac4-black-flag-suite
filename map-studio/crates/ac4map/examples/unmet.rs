//! What added objects and carried files name that no record or file of the mod holds in reach, but the source map has. args: mod forge, source forge
use ac4map::{datafile::Datafile, modmap::companions, query}; use std::collections::*;
fn ids(b: &[u8]) -> impl Iterator<Item = u64> + '_ { b.windows(8).map(|w| u64::from_le_bytes(w.try_into().unwrap())).filter(|v| *v > u32::MAX as u64 && *v < 1 << 38) }
fn main() { let a: Vec<String> = std::env::args().collect(); let (m, s) = (std::path::Path::new(&a[1]), std::path::Path::new(&a[2]));
    let open = |p: &std::path::Path| -> Vec<(u64, u32, String, Datafile)> { query::load_entries(p).unwrap().entries.iter().filter_map(|e| Some((e.file_id, e.info.type_hash, e.info.name.clone(), Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).ok()?).ok()?))).collect() };
    let mine = open(m); let mut src: HashMap<u64, (u32, String, String)> = HashMap::new();
    for (id, t, n, d) in open(s) { src.entry(id).or_insert((t, "FILE ".to_string() + &n, n.clone())); for r in d.records { src.entry(r.id).or_insert((r.class, r.name, n.clone())); } }
    let files: HashMap<u64, usize> = mine.iter().enumerate().map(|(i, x)| (x.0, i)).collect(); let mut out: BTreeMap<u64, (BTreeSet<String>, String)> = BTreeMap::new();
    for (_, t, n, d) in &mine { let cell = n.starts_with("Cell"); if !cell { continue } let _ = t;
        // reach: own records, listed files and their lists, and the records of those
        let mut have: HashSet<u64> = d.records.iter().map(|r| r.id).collect(); let mut todo = companions(&d.prefetch).unwrap(); let mut seen = HashSet::new(); let mut all = vec![d];
        while let Some(f) = todo.pop() { if !seen.insert(f) { continue } have.insert(f); if let Some(&i) = files.get(&f) { have.extend(mine[i].3.records.iter().map(|r| r.id)); all.push(&mine[i].3); todo.extend(companions(&mine[i].3.prefetch).unwrap_or_default()); } }
        for d in all { for r in d.records.iter().filter(|r| r.class != 0xA2B7_E917 && r.class != 0x0B4C_E0E0) { for x in ids(&r.body) { if !have.contains(&x) { if let Some(s) = src.get(&x) { out.entry(x).or_insert((BTreeSet::new(), format!("{:x} {} in {}", s.0, s.1, s.2))).0.insert(format!("{n}:{}", r.name)); } else if files.contains_key(&x) { out.entry(x).or_insert((BTreeSet::new(), "a file of the mod, not listed: ".to_string() + &mine[files[&x]].2)).0.insert(format!("{n}:{}", r.name)); } } } } } }
    for (i, (w, n)) in out { println!("{i:x} {n} <- {} {:?}", w.len(), w.iter().take(2).collect::<Vec<_>>()); } }
