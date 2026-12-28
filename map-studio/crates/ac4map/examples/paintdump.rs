//! What a map's ground is made of at places. args: forge, x,y ...
use ac4map::{datafile::Datafile, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::Path::new(&a[1]);
    let l = query::load_entries(f).unwrap();
    let files: Vec<Datafile> = l.entries.iter().filter(|e| e.info.name.contains("_DataBlock") || e.info.name.contains("_Terrain_") || ac4map::paint::needs(&e.info.name)).map(|e| Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()).unwrap()).collect();
    for p in &a[2..] {
        let v: Vec<f32> = p.split(',').map(|v| v.parse().unwrap()).collect();
        println!("{p}: {}", ac4map::paint::at(&files, v[0], v[1]).unwrap());
    }
}
