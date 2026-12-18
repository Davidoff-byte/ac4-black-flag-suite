//! Anatomy of a record body: every known class hash at its offset, the bytes up to the next one. args: forge, datafile, id, [max bytes per row]
use ac4map::{datafile::Datafile, hashes::Dictionary, paths, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let dict = Dictionary::load(&paths::hashes_hl()).unwrap();
    let f = std::path::Path::new(&a[1]);
    let es = query::load_entries(f).unwrap().entries;
    let e = es.iter().find(|e| e.info.name == a[2]).unwrap();
    let d = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
    let r = d.find(u64::from_str_radix(a[3].trim_start_matches("0x"), 16).unwrap()).unwrap();
    let m: usize = a.get(4).map_or(60, |s| s.parse().unwrap());
    let b = &r.body;
    println!("{} body {}", r.name, b.len());
    let mut at: Vec<(usize, String)> = vec![];
    let mut o = 0;
    while o + 4 <= b.len() {
        let h = u32::from_le_bytes(b[o..o + 4].try_into().unwrap());
        if h > 0xFFFF && h & 0xFFFF != 0 { if let Some(n) = dict.lookup(h) { at.push((o, n.to_string())); o += 4; continue; } }
        o += 1;
    }
    for (i, (o, n)) in at.iter().enumerate() {
        let end = at.get(i + 1).map_or(b.len(), |x| x.0);
        let s = &b[o + 4..end.min(o + 4 + m)];
        let hex: String = s.iter().map(|x| format!("{x:02x}")).collect();
        let extra = if n == "BoundingVolume" { format!(" {:?}", (0..6).map(|k| f32::from_le_bytes(b[o + 4 + 4 * k..o + 8 + 4 * k].try_into().unwrap())).collect::<Vec<_>>()) } else { String::new() };
        println!("{o:5} {n} +{}{extra} {hex}", end - o - 4);
    }
}
