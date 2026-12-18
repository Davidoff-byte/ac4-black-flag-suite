//! Records that hold a navmesh class hash: name, class, size, offsets. args: forge datafile [dump-name out]
use ac4map::{datafile::Datafile, hashes::crc32, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let p = std::path::PathBuf::from(&a[1]);
    let c = ["NavMesh","SingleStateNavMeshData","MultiStateNavMeshData","NavZoneNavMeshData","NavMeshManager","NavMeshTriangle","NavMeshElementRange","NavMeshRef","NavMeshTriangleRef","NavMeshExternalATGRef","NavMeshDynamicNeighbor","NavMeshLinkingData"];
    for e in query::load_entries(&p).unwrap().entries.iter().filter(|e| e.info.name == a[2]) {
        let b = query::read_entry_bytes(&p, e.offset, e.size_on_disk as u32).unwrap();
        for r in &Datafile::parse(&b).unwrap().records {
            let mut s = String::new();
            for n in c {
                let h = crc32(n).to_le_bytes();
                let v: Vec<usize> = r.body.windows(4).enumerate().filter(|(_, w)| *w == h).map(|(i, _)| i).collect();
                if !v.is_empty() { s += &format!(" {n}x{}@{:?}", v.len(), &v[..v.len().min(3)]) }
            }
            if !s.is_empty() { println!("{} {:#x} body {}{s}", r.name, r.id, r.body.len()) }
            if a.len() > 4 && r.name == a[3] { std::fs::write(&a[4], &r.body).unwrap() }
        }
    }
}
