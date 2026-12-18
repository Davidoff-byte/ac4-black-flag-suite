//! For prop families (name without the trailing number) that occur both listed and unlisted in merged collision:
//! which of the InertComponent..end bytes differ systematically.
use ac4map::{datafile::Datafile, query};
use std::collections::*;
fn u32a(b: &[u8], o: usize) -> u32 { u32::from_le_bytes(b[o..o + 4].try_into().unwrap()) }
fn u64a(b: &[u8], o: usize) -> u64 { u64::from_le_bytes(b[o..o + 8].try_into().unwrap()) }
fn find(b: &[u8], c: u32) -> Vec<usize> { b.windows(4).enumerate().filter(|(_, w)| *w == c.to_le_bytes()).map(|(i, _)| i).collect() }
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::Path::new(&a[1]);
    let es = query::load_entries(f).unwrap().entries;
    let mut fam: BTreeMap<(String, usize), [Vec<(String, Vec<u8>)>; 2]> = BTreeMap::new();
    let mut nogroup = 0; let mut withgroup = 0;
    for e in es.iter().filter(|e| e.info.type_hash == 0xAC2B_BF68) {
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        let mut listed = HashSet::new(); let mut g = 0;
        for r in &d.records { for o in find(&r.body, 0x9A50_3477) { g += 1; for i in 0..u32a(&r.body, o + 8) as usize { if o + 21 + i * 9 <= r.body.len() { listed.insert(u64a(&r.body, o + 13 + i * 9)); } } } }
        for r in d.records.iter().filter(|r| r.class == 0x0984_415E) {
            let Some(&o) = find(&r.body, 0x228F_402A).first() else { continue };
            if r.body.len() < o + 39 || r.body[o + 12..o + 16] != [0xc2, 0x99, 0xef, 0x43] || r.body[o + 16] != 1 { continue; }
            let l = listed.contains(&r.id);
            if !l { if g == 0 { nogroup += 1 } else { withgroup += 1 } }
            let stem = r.name.trim_end_matches(|c: char| c.is_ascii_digit()).to_string();
            let v = &mut fam.entry((stem, r.body.len())).or_default()[l as usize];
            if v.len() < 6 { v.push((format!("{}@{} g{g}", r.name, e.info.name), r.body.clone())); }
        }
    }
    println!("unlisted static bodies: {nogroup} in cells without a merged group, {withgroup} in cells with one");
    for ((s, n), [u, l]) in &fam {
        if u.is_empty() || l.is_empty() { continue; }
        let k = find(&u[0].1, 0x0E5A_450A).first().copied().unwrap_or(0);
        println!("{s} {n}: unlisted {} listed {} (Inert at {k})", u.iter().map(|x| x.0.as_str()).collect::<Vec<_>>().join(","), l[0].0);
        // offsets constant in each group but different between groups
        let d: Vec<String> = (78..*n).filter(|&i| u.iter().all(|x| x.1[i] == u[0].1[i]) && l.iter().all(|x| x.1[i] == l[0].1[i]) && u[0].1[i] != l[0].1[i]).map(|i| format!("{i}:{:02x}/{:02x}", u[0].1[i], l[0].1[i])).collect();
        if u.len() > 1 && l.len() > 1 { println!("   differ u/l {}", d.join(" ")); }
    }
}
