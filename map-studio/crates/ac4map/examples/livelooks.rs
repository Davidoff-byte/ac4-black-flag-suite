//! Looks (materials, texture sets, textures) that a cell's things name but the cell and its files don't hold, and where the
//! map keeps them: what a piece shown before it is saved lacks. args: game dir, map=cell,cell,...
use ac4map::{datafile::Datafile, modmap::companions, query};
use std::collections::{BTreeMap, HashMap, HashSet};
const LOOKS: [u32; 4] = [0x85C8_17C3, 0xD70E_6670, 0xA2B7_E917, 0xBCFB_3C7A];
fn main() {
    let a: Vec<String> = std::env::args().skip(1).collect();
    for m in &a[1..] {
        let (m, want) = m.split_once('=').unwrap();
        let want: HashSet<&str> = want.split(',').collect();
        let f = std::path::Path::new(&a[0]).join(format!("DataPC_{m}.forge"));
        // file id -> name, listed files, records' ids, ids its records name
        let mut files: HashMap<u64, (String, Vec<u64>, HashSet<u64>, Vec<u64>, usize)> = HashMap::new();
        let mut looks: HashMap<u64, (String, Vec<u64>)> = HashMap::new();
        for e in query::load_entries(&f).unwrap().entries {
            let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
            let mut names = vec![];
            for r in d.records.iter().filter(|r| r.class != 0xA2B7_E917) {
                names.extend(r.body.windows(8).map(|w| u64::from_le_bytes(w.try_into().unwrap())).filter(|v| *v > u32::MAX as u64 && *v < 1 << 38));
            }
            for r in d.records.iter().filter(|r| LOOKS.contains(&r.class)) {
                looks.entry(r.id).or_insert((r.name.clone(), vec![])).1.push(e.file_id);
            }
            let size = d.records.iter().map(|r| r.body.len()).sum();
            files.insert(e.file_id, (e.info.name.clone(), companions(&d.prefetch).unwrap_or_default(), d.records.iter().map(|r| r.id).collect(), names, size));
        }
        let top = files.iter().filter(|f| f.1.0.starts_with("Cell")).max_by_key(|f| f.1.0.clone()).unwrap();
        println!("== {m}: biggest place {} {:#x} {} bytes, lists {}", top.1.0, top.0, top.1.4, top.1.1.len());
        let mut miss: BTreeMap<String, usize> = BTreeMap::new();
        for (_, c) in files.iter().enumerate().filter(|x| want.contains(x.1.1.0.as_str())) {
            let mut seen = HashSet::from([*c.0]);
            let mut todo = vec![*c.0];
            while let Some(x) = todo.pop() {
                for y in files.get(&x).map_or(&[][..], |f| &f.1) {
                    if seen.insert(*y) { todo.push(*y); }
                }
            }
            let have: HashSet<u64> = seen.iter().filter_map(|x| files.get(x)).flat_map(|f| f.2.iter().copied()).chain(seen.iter().copied()).collect();
            let named: HashSet<u64> = seen.iter().filter_map(|x| files.get(x)).flat_map(|f| f.3.iter().copied()).collect();
            for x in named.iter().filter(|x| !have.contains(x)) {
                let Some(l) = looks.get(x) else { continue };
                let mut at: Vec<&str> = l.1.iter().filter_map(|f| files.get(f)).map(|f| f.0.as_str()).collect();
                at.sort();
                let kind = if at.iter().any(|n| n.ends_with("_Fakes")) { "in Fakes".to_string() } else if at.contains(&top.1.0.as_str()) || top.1.1.contains(x) { format!("in the biggest place: {}", l.0) } else if at.contains(&m) { format!("in the world: {}", l.0) } else { format!("elsewhere: {} {:?}", l.0, &at[..at.len().min(3)]) };
                *miss.entry(kind).or_default() += 1;
            }
        }
        for (k, n) in miss { println!("{n:5} {k}"); }
    }
}
