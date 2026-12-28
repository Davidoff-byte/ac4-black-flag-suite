//! Walkable triangles above and below points. args: forge x,y...
use ac4map::{datafile::Datafile, navmesh, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]);
    let pts: Vec<[f32; 2]> = a[2..].iter().map(|s| { let v: Vec<f32> = s.split(',').map(|x| x.parse().unwrap()).collect(); [v[0], v[1]] }).collect();
    for e in query::load_entries(f).unwrap().entries.iter().filter(|e| e.info.type_hash == 0xAC2BBF68) { let d = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
        for r in d.records.iter().filter(|r| r.class == 0x0B4CE0E0) { let t = navmesh::walkable(&r.body); let mut n = 0; for t in &t { for p in &pts {
            let c = |a: [f32; 3], b: [f32; 3]| (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]); let s = [c(t[0], t[1]), c(t[1], t[2]), c(t[2], t[0])];
            if s.iter().all(|v| *v >= 0.0) || s.iter().all(|v| *v <= 0.0) { n += 1; println!("{p:?} z {:.2} {:.2} {:.2} in {}", t[0][2], t[1][2], t[2][2], e.info.name); } } } let _ = n; } } }
