use ac4map::{datafile::Datafile, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::Path::new(&a[1]);
    let es = query::load_entries(f).unwrap().entries;
    let e = es.iter().find(|e| e.info.name == a[2]).unwrap();
    let d = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
    for r in d.records.iter().filter(|r| a[3..].iter().any(|x| r.name.contains(x.as_str()))) {
        let b = &r.body; let h = 0x4AEC_3476u32.to_le_bytes();
        let o = b.windows(4).position(|w| w == h).unwrap() + 4;
        let t = ac4map::entity::parse_transform(&b[13..]).unwrap().unwrap();
        let fl: Vec<f32> = b[o..].chunks_exact(4).map(|c| f32::from_le_bytes(c.try_into().unwrap())).collect();
        println!("{} pos {:?} tail {} bytes {:02x?}\n  {:?}", r.name, t.matrix[3], b.len() - o, &b[o..], fl);
    }
}
