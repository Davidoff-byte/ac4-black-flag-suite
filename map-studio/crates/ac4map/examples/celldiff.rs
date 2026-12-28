//! Records of a datafile that differ between two forges. args: forge-a forge-b datafile
use ac4map::{datafile::Datafile, hashes::Dictionary, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let dict = Dictionary::load(&ac4map::paths::hashes_hl()).unwrap();
    let nm = |h: u32| dict.lookup(h).map(|s| s.to_string()).unwrap_or(format!("{h:08x}"));
    let rd = |p: &str| { let f = std::path::PathBuf::from(p); let es = query::load_entries(&f).unwrap().entries; let e = es.iter().find(|e| e.info.name == a[3]).unwrap(); println!("{p} {:?}", (e.file_id, e.size_on_disk)); Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap() };
    let (x, y) = (rd(&a[1]), rd(&a[2]));
    println!("records {} {} prefetch {} {}", x.records.len(), y.records.len(), x.prefetch.len(), y.prefetch.len());
    for (i, r) in y.records.iter().enumerate() {
        match x.records.iter().position(|q| q.id == r.id) {
            None => println!("new  #{i} {:x} {} {} {}", r.id, nm(r.class), r.name, r.body.len()),
            Some(j) => { let q = &x.records[j]; if q.body != r.body || q.table_extra != r.table_extra || q.class != r.class {
                let d: Vec<usize> = (0..q.body.len().min(r.body.len())).filter(|&k| q.body[k] != r.body[k]).collect();
                println!("diff #{j}->#{i} {:x} {} {} {}->{} first diffs {:?} n {} extra {}->{}", r.id, nm(r.class), r.name, q.body.len(), r.body.len(), &d[..d.len().min(6)], d.len(), q.table_extra.len(), r.table_extra.len()) } }
        }
    }
    for q in &x.records { if !y.records.iter().any(|r| r.id == q.id) { println!("gone {:x} {} {} {}", q.id, nm(q.class), q.name, q.body.len()) } }
    let same: Vec<u64> = x.records.iter().map(|r| r.id).filter(|i| y.records.iter().any(|r| r.id == *i)).collect();
    let o: Vec<u64> = y.records.iter().map(|r| r.id).filter(|i| same.contains(i)).collect();
    println!("order kept: {}", same == o);
}
