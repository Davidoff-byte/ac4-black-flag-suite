//! Which forges have files with these ids (entry tables only). args: folder; ids on stdin
fn main() { let a: Vec<String> = std::env::args().collect(); let mut b = String::new(); std::io::Read::read_to_string(&mut std::io::stdin(), &mut b).unwrap();
    let ids: Vec<u64> = b.split_whitespace().map(|s| u64::from_str_radix(s.trim_start_matches("0x"), 16).unwrap()).collect(); let mut at: std::collections::BTreeMap<u64, Vec<String>> = Default::default();
    for f in std::fs::read_dir(&a[1]).unwrap().flatten().map(|f| f.path()).filter(|f| f.extension().is_some_and(|e| e == "forge")) { for e in ac4map::query::load_entries(&f).unwrap().entries { if ids.contains(&e.file_id) { at.entry(e.file_id).or_default().push(format!("{} {}", f.file_stem().unwrap().to_string_lossy(), e.info.name)); } } }
    for i in ids { println!("{i:x} {:?}", at.get(&i).map(|v| &v[..v.len().min(3)])); } }
