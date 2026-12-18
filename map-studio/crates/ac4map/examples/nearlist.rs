//! For each prop's models: nearest other cells that list them. args: forge, cell-number target, (srccell entity)...
use ac4map::{datafile::Datafile, modmap, query};
use std::collections::HashMap;
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::PathBuf::from(&a[1]);
    let es = query::load_entries(&f).unwrap().entries;
    let t: i32 = a[2].parse().unwrap();
    let mut by: HashMap<u64, Vec<(i32, i32)>> = HashMap::new();
    let mut ds: HashMap<String, Datafile> = HashMap::new();
    for e in &es {
        let Some(n) = e.info.name.strip_prefix("Cell").and_then(|s| s.strip_suffix("_DataBlock")).and_then(|s| s.parse::<i32>().ok()) else { continue };
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        let dist = if n < 1024 { ((n % 32 - t % 32).abs()).max((n / 32 - t / 32).abs()) } else { -1 };
        for c in modmap::companions(&d.prefetch).unwrap_or_default() { by.entry(c).or_default().push((dist, n)); }
        ds.insert(e.info.name.clone(), d);
    }
    for p in a[3..].chunks(2) {
        let d = &ds[&p[0]];
        let r = d.find(u64::from_str_radix(p[1].trim_start_matches("0x"), 16).unwrap()).unwrap();
        println!("{}", r.name);
        for o in 0..r.body.len() - 8 {
            let x = u64::from_le_bytes(r.body[o..o + 8].try_into().unwrap());
            if let Some(v) = by.get(&x) { let mut v = v.clone(); v.sort(); println!("  model {x:#x}: {} places, nearest (rings, cell) {:?}", v.len(), &v[..v.len().min(5)]); }
        }
    }
}
