//! Last N bytes of a record, with floats. args: forge, datafile, id, n
use ac4map::{datafile::Datafile, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::Path::new(&a[1]);
    let es = query::load_entries(f).unwrap().entries;
    let e = es.iter().find(|e| e.info.name == a[2]).unwrap();
    let d = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
    let r = d.find(u64::from_str_radix(a[3].trim_start_matches("0x"), 16).unwrap()).unwrap();
    let n: usize = a[4].parse().unwrap();
    let b = &r.body;
    println!("{} matrix {:?}", r.name, (0..16).map(|i| f32::from_le_bytes(b[14 + 4 * i..18 + 4 * i].try_into().unwrap())).collect::<Vec<_>>());
    for o in b.len().saturating_sub(n)..b.len() - 3 {
        let v = f32::from_le_bytes(b[o..o + 4].try_into().unwrap());
        print!("{:4}:{:02x}", b.len() - o, b[o]);
        if v.abs() > 0.01 && v.abs() < 500.0 { print!(" {v}"); }
        print!(" |");
    }
    println!();
}
