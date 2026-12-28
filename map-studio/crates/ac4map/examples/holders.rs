//! Which files of the game hold records with these ids. args: game dir, ids hex...
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let w: Vec<u64> = a[2..].iter().map(|s| u64::from_str_radix(s, 16).unwrap()).collect(); let mut n = std::collections::BTreeMap::<(u64, u32, String), (usize, Vec<String>)>::new();
    for f in std::fs::read_dir(&a[1]).unwrap().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == "forge") && !p.file_name().unwrap().to_string_lossy().starts_with('_')) { for e in query::load_entries(&f).unwrap().entries { let Ok(b) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&b) else { continue };
        for (i, r) in d.records.iter().enumerate() { if w.contains(&r.id) { let x = n.entry((r.id, r.class, r.name.clone())).or_default(); x.0 += 1; x.1.push(format!("{}:{}#{i}", f.file_name().unwrap().to_string_lossy().replace("DataPC_", "").replace(".forge", ""), e.info.name)); } } } }
    for ((id, c, s), (k, v)) in n { println!("{id:#x} {c:08X} {s}: {k}"); for x in v.iter().take(40) { print!(" {x}"); } println!(); } }
