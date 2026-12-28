//! looks.txt for the editor: the looks (materials, texture sets, textures) an island keeps in its far-away stand-ins' file and
//! its biggest place, and that the catalog's blocks name. The game drops what nothing refers to when those two files come in,
//! so the editor takes a reference on these first. args: catalog.txt forge... ; rows "<short>\t<id hex>", sizes on stderr.
use ac4map::{datafile::Datafile, query};
use std::collections::{HashMap, HashSet};
const LOOKS: [u32; 4] = [0x85C8_17C3, 0xD70E_6670, 0xA2B7_E917, 0xBCFB_3C7A];
fn main() {
    let a: Vec<String> = std::env::args().skip(1).collect();
    let mut want: HashSet<(String, String)> = HashSet::new();
    for l in std::fs::read_to_string(&a[0]).unwrap().lines() {
        let c: Vec<&str> = l.split('\t').collect();
        if c.len() > 4 && c[0] == "prop" { want.insert((if c[1].is_empty() { "CaribbeanSea" } else { c[1] }.to_string(), c[2].to_string())); }
    }
    for f in &a[1..] {
        let p = std::path::Path::new(f);
        let short = p.file_stem().unwrap().to_string_lossy().trim_start_matches("DataPC_").to_string();
        let es = query::load_entries(p).unwrap().entries;
        let top = es.iter().filter(|e| e.info.name.starts_with("Cell")).map(|e| e.info.name.clone()).max().unwrap();
        let fakes = format!("{short}_Fakes");
        let mut looks: HashMap<u64, usize> = HashMap::new();
        let mut kids: HashMap<u64, Vec<u64>> = HashMap::new();
        let mut named: HashSet<u64> = HashSet::new();
        let mut cells = 0;
        for e in &es {
            let base = e.info.name == top || e.info.name == fakes;
            let cell = want.contains(&(short.clone(), e.info.name.clone()));
            if !base && !cell { continue; }
            cells += cell as usize;
            let Ok(d) = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
            for r in &d.records {
                let look = LOOKS.contains(&r.class);
                if base && look { looks.insert(r.id, r.body.len()); }
                if r.class == 0xA2B7_E917 { continue; }
                let v = r.body.windows(8).map(|w| u64::from_le_bytes(w.try_into().unwrap())).filter(|v| *v > u32::MAX as u64 && *v < 1 << 38);
                if base && look { kids.insert(r.id, v.collect()); } else if cell { named.extend(v); }
            }
        }
        let mut out: Vec<u64> = named.iter().copied().filter(|x| looks.contains_key(x)).collect();
        out.sort();
        let (mut seen, mut todo, mut size) = (HashSet::new(), out.clone(), 0);
        while let Some(x) = todo.pop() {
            let Some(s) = looks.get(&x) else { continue };
            if seen.insert(x) { size += s; todo.extend(kids.get(&x).into_iter().flatten()); }
        }
        eprintln!("{short}: {cells} blocks, {} looks in the two files, {} named, {} with theirs, {} KB", looks.len(), out.len(), seen.len(), size / 1024);
        for x in out { println!("{short}\t{x:X}"); }
    }
}
