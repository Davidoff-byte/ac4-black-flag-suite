//! Every part of a map's buildings with its box, as JSON (for tools/mkbuildings.py). args: forge, json out
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]); let es = ac4map::query::load_entries(p).unwrap().entries;
    let h = ac4map::halves::Halves::read(p, &es).unwrap(); let v = ac4map::stamps::all_parts(p, &es, &h).unwrap(); println!("{} parts", v.len()); std::fs::write(&a[2], serde_json::to_string(&v).unwrap()).unwrap(); }
