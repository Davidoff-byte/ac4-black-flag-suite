//! Where two retail siblings differ, and what a built copy has there. args: forgeA cellA idA forgeB cellB idB forgeC cellC namePartC
use ac4map::{datafile::{Datafile, Record}, query};
fn load(f: &str, c: &str) -> Datafile {
    let p = std::path::Path::new(f);
    let es = query::load_entries(p).unwrap().entries;
    let e = es.iter().find(|e| e.info.name == c).unwrap();
    Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).unwrap()
}
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let id = |s: &str| u64::from_str_radix(s.trim_start_matches("0x"), 16).unwrap();
    let (da, db, dc) = (load(&a[1], &a[2]), load(&a[4], &a[5]), load(&a[7], &a[8]));
    let (x, y) = (da.find(id(&a[3])).unwrap(), db.find(id(&a[6])).unwrap());
    let z: &Record = dc.records.iter().find(|r| r.name.contains(&a[9])).unwrap();
    println!("{} {} {} | sizes {} {} {} | prefix {:?} {:?} {:?} | extra {:?} {:?} {:?}", x.name, y.name, z.name, x.body.len(), y.body.len(), z.body.len(), x.prefix, y.prefix, z.prefix, x.table_extra, y.table_extra, z.table_extra);
    let mut o = 0;
    let hx = |b: &[u8]| b.iter().map(|v| format!("{v:02x}")).collect::<String>();
    while o < x.body.len() {
        if x.body[o] != y.body[o] || x.body[o] != z.body[o] {
            let s = o; let mut e = o;
            while e < x.body.len() && (e - s < 3 || (s..e + 3).rev().take(6).any(|k| k < x.body.len() && (x.body[k] != y.body[k] || x.body[k] != z.body[k]))) { e += 1; }
            let e = e.min(x.body.len());
            let same_xy = x.body[s..e] == y.body[s..e];
            println!("{s:5} {} {} | {} {}", hx(&x.body[s..e]), hx(&y.body[s..e]), hx(&z.body[s..e]), if same_xy { "ONLY THE COPY DIFFERS" } else if x.body[s..e] == z.body[s..e] { "COPY KEEPS A" } else { "" });
            o = e;
        } else { o += 1; }
    }
}
