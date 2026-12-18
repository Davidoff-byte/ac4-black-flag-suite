//! Middles of walkable triangles: file, mesh number, place. args: forge datafile step
use ac4map::{datafile::Datafile, navmesh, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]); let step: usize = a[3].parse().unwrap();
    for e in query::load_entries(f).unwrap().entries.iter().filter(|e| e.info.name == a[2]) { let d = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
        for r in d.records.iter().filter(|r| r.class == 0x0B4CE0E0) { for t in navmesh::walkable(&r.body).iter().step_by(step) { let m: Vec<f32> = (0..3).map(|k| (t[0][k] + t[1][k] + t[2][k]) / 3.0).collect(); println!("{:.2} {:.2} {:.2}", m[0], m[1], m[2]); } } } }
