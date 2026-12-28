//! Every record of the named classes, in every forge under a folder. args: dir, class name... ; HEX=1 dumps the first 400 bytes
use ac4map::{datafile::Datafile, hashes::crc32, query};
fn walk(p: &std::path::Path, o: &mut Vec<std::path::PathBuf>) { for e in std::fs::read_dir(p).unwrap().flatten() { let q = e.path(); if q.is_dir() { walk(&q, o) } else if q.extension().is_some_and(|x| x == "forge") { o.push(q) } } }
fn main() {
    let a: Vec<String> = std::env::args().skip(1).collect(); let mut fs = vec![];
    let root = std::path::PathBuf::from(&a[0]); if root.is_dir() { walk(&root, &mut fs) } else { fs.push(root) }
    let cl: Vec<(u32, &String)> = a[1..].iter().map(|n| (crc32(n), n)).collect();
    for f in fs { let Ok(es) = query::load_entries(&f) else { continue };
        for e in &es.entries { let Ok(b) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&b) else { continue };
            for r in &d.records { if let Some((_, n)) = cl.iter().find(|c| c.0 == r.class) {
                println!("{} | {} {:X} | {n} {} {:X} {} B", f.file_name().unwrap().to_string_lossy(), e.info.name, e.file_id, r.name, r.id, r.body.len());
                if std::env::var("HEX").is_ok() { for (i, c) in r.body[..r.body.len().min(400)].chunks(32).enumerate() { println!("   {:04x}: {}", i * 32, c.iter().map(|b| format!("{b:02x}")).collect::<String>()) } }
            } } } }
}
