//! Everything a prop needs, walked through records AND through files of their own; marks what a built mod's cell lacks.
//! args: forge, source cell, entity id, mod forge, target cell
use ac4map::{datafile::Datafile, modmap, query};
use std::collections::{HashMap, HashSet};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::PathBuf::from(&a[1]);
    let es = query::load_entries(&f).unwrap().entries;
    let by: HashMap<u64, usize> = es.iter().enumerate().map(|(i, e)| (e.file_id, i)).collect();
    let rd = |p: &std::path::Path, es: &Vec<ac4map::layout::EntryRecord>, i: usize| Datafile::parse(&query::read_entry_bytes(p, es[i].offset, es[i].size_on_disk as u32).unwrap()).unwrap();
    let from = rd(&f, &es, es.iter().position(|e| e.info.name == a[2]).unwrap());
    let mf = std::path::PathBuf::from(&a[4]);
    let ms = query::load_entries(&mf).unwrap().entries;
    let tgt = rd(&mf, &ms, ms.iter().position(|e| e.info.name == a[5]).unwrap());
    let inmod: HashSet<u64> = ms.iter().map(|e| e.file_id).collect();
    let tc: HashSet<u64> = modmap::companions(&tgt.prefetch).unwrap().into_iter().collect();
    let tr: HashSet<u64> = tgt.records.iter().map(|r| r.id).collect();
    let comp: HashSet<u64> = modmap::companions(&from.prefetch).unwrap().into_iter().collect();
    let recs: HashMap<u64, &ac4map::datafile::Record> = from.records[1..].iter().filter(|r| r.class != 0x0984_415E).map(|r| (r.id, r)).collect();
    let ent = from.find(u64::from_str_radix(a[3].trim_start_matches("0x"), 16).unwrap()).unwrap();
    println!("{} body {}", ent.name, ent.body.len());
    let mut seen: HashSet<u64> = HashSet::from([ent.id]);
    let mut todo: Vec<(u64, usize, Vec<u8>)> = vec![(ent.id, 0, ent.body.clone())];
    while let Some((who, dep, b)) = todo.pop() {
        let mut o = 0;
        while o + 8 <= b.len() {
            let x = u64::from_le_bytes(b[o..o + 8].try_into().unwrap());
            o += 1;
            if x < 0x100_0000 || x >= 1 << 40 || seen.contains(&x) { continue; }
            let (r, e) = (recs.get(&x), by.get(&x));
            if r.is_none() && e.is_none() { continue; }
            seen.insert(x);
            let mut body = vec![]; let mut what = String::new();
            if let Some(r) = r { what += &format!("record {} {:#x}", r.name, r.class); body.extend(&r.body); }
            if let Some(&i) = e { let d = rd(&f, &es, i); what += &format!(" file {} {:#x} ({} records)", es[i].info.name, es[i].info.type_hash, d.records.len()); for r in &d.records { body.extend(&r.body); } }
            println!("{}{x:#x} <- {who:#x} {what} | source lists it {} | target: record {} listed {} in mod {}", "  ".repeat(dep + 1), comp.contains(&x), tr.contains(&x), tc.contains(&x), inmod.contains(&x));
            todo.push((x, dep + 1, body));
        }
    }
}
