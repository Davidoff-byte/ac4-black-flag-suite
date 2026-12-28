//! RigidBody bytes of entities listed / not listed in their cell's merged static collision (class 0x9A503477).
use ac4map::{datafile::Datafile, query};
use std::collections::*;
fn u32a(b: &[u8], o: usize) -> u32 { u32::from_le_bytes(b[o..o + 4].try_into().unwrap()) }
fn u64a(b: &[u8], o: usize) -> u64 { u64::from_le_bytes(b[o..o + 8].try_into().unwrap()) }
fn find(b: &[u8], c: u32) -> Vec<usize> { b.windows(4).enumerate().filter(|(_, w)| *w == c.to_le_bytes()).map(|(i, _)| i).collect() }
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::Path::new(&a[1]);
    let es = query::load_entries(f).unwrap().entries;
    let mut hist: BTreeMap<(bool, String), (usize, BTreeSet<String>)> = BTreeMap::new();
    let (mut cells, mut groups) = (0, 0);
    for e in es.iter().filter(|e| e.info.type_hash == 0xAC2B_BF68) {
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        cells += 1;
        let mut listed = HashSet::new();
        for r in &d.records {
            for o in find(&r.body, 0x9A50_3477) {
                groups += 1;
                let n = u32a(&r.body, o + 8) as usize;
                for i in 0..n { if o + 21 + i * 9 <= r.body.len() { listed.insert(u64a(&r.body, o + 13 + i * 9)); } }
            }
        }
        for r in d.records.iter().filter(|r| r.class == 0x0984_415E) {
            let b = &r.body;
            for o in find(b, 0x228F_402A) {
                // bytes before the shape reference and after it up to 60
                if o + 110 > b.len() || b.len() < 14 { continue; }
                let pre: Vec<String> = b[o + 4..o + 31].iter().map(|x| format!("{x:02x}")).collect();
                let post: Vec<String> = b[o + 39..(o + 121).min(b.len())].iter().map(|x| format!("{x:02x}")).collect();
                let k = format!("{} | {}", pre.join(""), post.join(""));
                let h = hist.entry((listed.contains(&r.id), k)).or_default();
                h.0 += 1;
                if h.1.len() < 4 { h.1.insert(format!("{}@{}", r.name, e.info.name)); }
            }
        }
    }
    println!("{cells} cells, {groups} merged groups");
    let mut v: Vec<_> = hist.into_iter().collect();
    for l in [true, false] {
        let mut w: Vec<_> = v.iter().filter(|x| x.0 .0 == l).collect();
        w.sort_by_key(|x| std::cmp::Reverse(x.1 .0));
        println!("--- listed={l}: {} bodies, {} patterns", w.iter().map(|x| x.1 .0).sum::<usize>(), w.len());
        for x in w.iter().take(14) { println!("{:6} {}\n       {:?}", x.1 .0, x.0 .1, x.1 .1); }
    }
    v.clear();
}
