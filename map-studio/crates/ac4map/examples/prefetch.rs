//! List a datafile's prefetch companions: {u16 nf, nf x 11 B filter, u16 n, n x {u64 id, u8, u16 k, u16[k]}}.
use ac4map::{datafile::Datafile, query};
use std::path::Path;
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = Path::new(&a[1]);
    let es = query::load_entries(f).unwrap().entries;
    let dump = |name: &str, id: u64| -> Option<(String, usize, Vec<(u64, u8, Vec<u16>)>, usize)> {
        let e = es.iter().find(|e| if name.is_empty() { e.file_id == id } else { e.info.name == name })?;
        let d = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()).ok()?;
        let p = &d.prefetch;
        let w = |o: usize| u16::from_le_bytes([p[o], p[o + 1]]) as usize;
        let mut v = vec![];
        let mut o = 0;
        if p.len() >= 4 {
            o = 2 + w(0) * 11;
            let n = w(o);
            o += 2;
            for _ in 0..n {
                let id = u64::from_le_bytes(p[o..o + 8].try_into().unwrap());
                let k = w(o + 9);
                v.push((id, p[o + 8], (0..k).map(|i| w(o + 11 + 2 * i) as u16).collect()));
                o += 11 + 2 * k;
            }
        }
        Some((format!("{} type {:#x} size {}", e.info.name, e.info.type_hash, e.size_on_disk), p.len() - o, v, d.records.len()))
    };
    let (n, left, v, recs) = dump(&a[2], 0).unwrap();
    println!("{n}: {recs} records, {} companions, {left} bytes unparsed", v.len());
    for (id, b, k) in v {
        match dump("", id) {
            Some((n, l, c, r)) => println!("  {id:#x} {b} {k:?} {n} records {r} companions {} left {l}", c.len()),
            None => println!("  {id:#x} {b} {k:?} not a datafile of this forge"),
        }
    }
}
