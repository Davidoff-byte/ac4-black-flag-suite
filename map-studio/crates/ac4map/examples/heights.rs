//! Heights of a built map's solid ground every 2 m as "x y z" lines. args: forge
use ac4map::{datafile::Datafile, ground, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    for e in &query::load_entries(p).unwrap().entries { let Ok(d) = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        if let Some(r) = d.records.iter().find(|r| ground::is_solid(r)) { let g = ground::Ground::read(&r.body).unwrap();
            for y in -128..128 { for x in -64..128 { let (x, y) = (x as f32 * 2.0 + 0.5, y as f32 * 2.0 + 0.5); if let Some(z) = g.height(x, y) { println!("{x} {y} {z:.2}"); } } } return; } } }
