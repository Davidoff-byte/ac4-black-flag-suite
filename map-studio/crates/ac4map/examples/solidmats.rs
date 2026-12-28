//! Ground collision (the "_Terrain_..._LargeMesh_" MeshShape) of a forge: how many triangles use each material byte,
//! and the bytes after the material list (where what a byte means should be named). args: forge
use ac4map::{datafile::Datafile, ground, query};
use std::collections::BTreeMap;
fn main() {
    let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    for e in &query::load_entries(&f).unwrap().entries {
        let Ok(b) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue };
        let Ok(d) = Datafile::parse(&b) else { continue };
        for r in d.records.iter().filter(|r| ground::is_solid(r)) {
            let body = &r.body;
            // same walk as ground.rs shape()
            let rd = |o: usize| u32::from_le_bytes(body[o..o + 4].try_into().unwrap()) as usize;
            let mut o = 17; let n = rd(o); o += 4 + n + 16; o += 2;
            let n = rd(o); o += 4 + n * 12; let n = rd(o); o += 4 + n * 2; let n = rd(o); o += 4;
            let mats = &body[o..o + n]; o += n;
            let mut h: BTreeMap<u8, usize> = BTreeMap::new(); for &m in mats { *h.entry(m).or_default() += 1; }
            println!("{} {:X} tris {} mats {:?}", r.name, r.id, n, h);
            let tail = &body[o..];
            let h = 0x8F80_39AFu32.to_le_bytes();
            let ids: Vec<String> = (0..tail.len().saturating_sub(12)).filter(|&k| tail[k..k + 4] == h).map(|k| format!("{:X}", u64::from_le_bytes(tail[k + 6..k + 14].try_into().unwrap()))).collect();
            println!("  material ids {:?}", ids);
            if std::env::var("TAIL").is_ok() { println!("  tail {} bytes: {}", tail.len(), tail.iter().take(160).map(|b| format!("{b:02X}")).collect::<Vec<_>>().join(" ")); }
        }
    }
}
