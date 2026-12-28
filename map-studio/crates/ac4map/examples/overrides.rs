//! Which of the game's own files an installed map replaces. args: game dir, forge of the map
use ac4map::query;
use std::collections::HashMap;
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let mut own: HashMap<u64, (String, Vec<String>)> = HashMap::new();
    for e in query::load_entries(std::path::Path::new(&a[2])).unwrap().entries { own.insert(e.file_id, (e.info.name.clone(), vec![])); }
    let mut seen = (0, 0);
    let mut dirs = vec![std::path::PathBuf::from(&a[1])];
    while let Some(d) = dirs.pop() {
        for f in std::fs::read_dir(d).unwrap().flatten() {
            let p = f.path();
            if p.is_dir() { if p.file_name().unwrap().to_string_lossy().starts_with("dlc") || p.file_name().unwrap() == "DataPC_10_dlc" { dirs.push(p); } continue; }
            if p.extension().is_none_or(|x| x != "forge") { continue; }
            let Ok(l) = query::load_entries(&p) else { println!("can't read {}", p.display()); continue };
            seen.0 += 1; seen.1 += l.entries.len();
            for e in l.entries { if let Some(o) = own.get_mut(&e.file_id) { o.1.push(format!("{} in {}", e.info.name, p.file_name().unwrap().to_string_lossy())); } }
        }
    }
    println!("{} files in the map; read {} forges, {} files", own.len(), seen.0, seen.1);
    let mut v: Vec<_> = own.into_iter().filter(|x| !x.1.1.is_empty()).collect(); v.sort();
    for (id, (n, w)) in v { println!("{id:x} {n}: replaces {w:?}"); }
}
