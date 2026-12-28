//! Every file, in every forge of a folder, that holds a record or is a file with one of the given ids. args: folder, id...
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let ids: Vec<u64> = a[2..].iter().map(|s| u64::from_str_radix(s, 16).unwrap()).collect();
    let mut fs: Vec<_> = std::fs::read_dir(&a[1]).unwrap().flatten().map(|e| e.path()).filter(|p| p.extension().is_some_and(|x| x == "forge")).collect(); fs.sort();
    for p in fs { let Ok(l) = query::load_entries(&p) else { continue }; for e in l.entries.iter() { if ids.contains(&e.file_id) { println!("{:X} file {} {}", e.file_id, p.file_name().unwrap().to_string_lossy(), e.info.name); }
        let Ok(b) = query::read_entry_bytes(&p, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&b) else { continue };
        for r in d.records.iter().filter(|r| ids.contains(&r.id)) { println!("{:X} {:08X} {} in {} {}", r.id, r.class, r.name, p.file_name().unwrap().to_string_lossy(), e.info.name); } } } }
