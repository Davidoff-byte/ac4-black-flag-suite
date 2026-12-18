//! Record differences between two forges. args: a, b
use ac4map::{datafile::Datafile, query};
use std::collections::BTreeMap;
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let all = |f: &str| { let f = std::path::PathBuf::from(f); query::load_entries(&f).unwrap().entries.iter().map(|e| (e.file_id, (e.info.name.clone(), query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()))).collect::<BTreeMap<_, _>>() };
    let (x, y) = (all(&a[1]), all(&a[2]));
    for (id, (n, _)) in &x { if !y.contains_key(id) { println!("only a: {id:#x} {n}"); } }
    for (id, (n, r)) in &y { let Some((_, q)) = x.get(id) else { println!("only b: {id:#x} {n}"); continue }; if q == r { continue; }
        let (Ok(p), Ok(s)) = (Datafile::parse(q), Datafile::parse(r)) else { println!("{n} raw differs"); continue };
        println!("{n} {id:#x}: records {} / {}, prefetch same {}", p.records.len(), s.records.len(), p.prefetch == s.prefetch);
        for r in &s.records { match p.find(r.id) { None => println!("   b adds {:08X} {} {:#x}", r.class, r.name, r.id), Some(o) if o.body != r.body || o.prefix != r.prefix => println!("   {:08X} {} {:#x} body {}/{} first {:?} prefix same {}", r.class, r.name, r.id, o.body.len(), r.body.len(), o.body.iter().zip(&r.body).position(|(a, b)| a != b), o.prefix == r.prefix), _ => {} } }
        for r in &p.records { if s.find(r.id).is_none() { println!("   a only {:08X} {} {:#x}", r.class, r.name, r.id); } } }
}
