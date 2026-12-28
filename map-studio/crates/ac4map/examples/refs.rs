//! What an entity names: every 8-byte value that is a file of the forge or a record in its places. args: forge entity-name
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let l = query::load_entries(p).unwrap();
    let mut ids: std::collections::HashMap<u64, String> = l.entries.iter().map(|e| (e.file_id, format!("file {} ({:08X}, {} bytes)", e.info.name, e.info.type_hash, e.size_on_disk))).collect();
    let mut target = None;
    for e in l.entries.iter().filter(|e| e.info.name.starts_with("Cell") || std::env::var("REFS_IN").map_or(false, |f| e.info.name == f)) { let Ok(b) = query::read_entry_bytes(p, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&b) else { continue };
        for r in &d.records { ids.entry(r.id).or_insert(format!("rec {} ({:08X}) in {}", r.name, r.class, e.info.name)); if (r.name == a[2] || (a[2].ends_with('*') && r.name.starts_with(a[2].trim_end_matches('*')) && !r.name.contains("LOD") && !r.name.contains("Clutter"))) && target.is_none() { target = Some(r.clone()); } } }
    let r = target.expect("not found"); println!("{} {:X} class {:08X} {} bytes, prefix {} bytes", r.name, r.id, r.class, r.body.len(), r.prefix.len());
    for (what, b) in [("prefix", &r.prefix), ("body", &r.body)] { for o in 0..b.len().saturating_sub(7) { let v = u64::from_le_bytes(b[o..o + 8].try_into().unwrap()); if v > 0xFFFFFF && v != r.id { if let Some(n) = ids.get(&v) { println!("  {what}+{o:#x} {v:X} {n}"); } } } }
    if let Ok(f) = std::env::var("DUMPBODY") { std::fs::write(f, &r.body).unwrap(); }
    let dict = ac4map::hashes::Dictionary::load(std::path::Path::new(r"D:\AC4-RE\ac4tweaker\hashes\Hashes.hl")).ok();
    if let Some(d) = dict { let mut seen = std::collections::BTreeSet::new(); for o in 0..r.body.len().saturating_sub(3) { let h = u32::from_le_bytes(r.body[o..o + 4].try_into().unwrap()); if h > 0xFFFF { if let Some(n) = d.lookup(h) { if seen.insert(n.to_string()) { println!("  +{o:#x} {h:08X} {n}"); } } } } }
}
