//! The minimap tiles of a place (`<Place>_<level>_<x>_<y>_MapDesc` in DataPC_extra), each decoded to RGBA and written
//! raw with its size, for a look. args: forge place out_dir
use ac4map::{bf_assets::{container::Resource, texture}, datafile::Datafile, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let p = std::path::Path::new(&a[1]);
    for e in query::load_entries(p).unwrap().entries {
        if !e.info.name.starts_with(&format!("{}_", a[2])) || !e.info.name.ends_with("_MapDesc") {
            continue;
        }
        let d = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
        for r in &d.records {
            print!("{} rec {:X} {:08X} {} B", e.info.name, r.id, r.class, r.body.len());
            let res = Resource { id: r.id, class: r.class, name: r.name.clone(), body: r.body.clone() };
            match texture::decode_texture(&res) {
                Ok(t) => match texture::decode_rgba8(&t, 0) {
                    Some((w, h, px)) => {
                        println!(" -> {w}x{h}");
                        let mut out = (w as u32).to_le_bytes().to_vec();
                        out.extend((h as u32).to_le_bytes());
                        out.extend(px);
                        std::fs::write(format!("{}/{}.rgba", a[3], r.name), out).unwrap();
                    }
                    None => println!(" -> no decode"),
                },
                Err(x) => println!(" ({x})"),
            }
        }
    }
}
