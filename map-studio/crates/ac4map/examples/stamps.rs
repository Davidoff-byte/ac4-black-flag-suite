//! Whole buildings of a map. args: forge [json out]
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]); let es = ac4map::query::load_entries(p).unwrap().entries;
    let h = ac4map::halves::Halves::read(p, &es).unwrap(); let s = ac4map::stamps::find(p, &es, &h, 3).unwrap();
    for x in &s { println!("{:4} {:.1?} {}", x.pieces.len(), x.size, x.name); } if let Some(o) = a.get(2) { std::fs::write(o, serde_json::to_string(&s).unwrap()).unwrap(); } }
