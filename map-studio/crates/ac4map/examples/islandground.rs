//! Which Caribbean islands have a solid ground mesh the ground tool can read (ground::is_solid + Ground::read).
//! args: forge [name filter]
use ac4map::{datafile::Datafile, ground, query};
fn main() {
    let a: Vec<String> = std::env::args().skip(1).collect();
    let f = std::path::PathBuf::from(&a[0]);
    let (mut solid, mut ok) = (0, 0);
    for e in query::load_entries(&f).unwrap().entries.iter() {
        let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue };
        let Ok(d) = Datafile::parse(&raw) else { continue };
        for r in d.records.iter().filter(|r| std::env::var("LIST").is_ok() && (r.name.contains("Terrain") || r.name.contains("DryTortuga")) && r.class != 0x0984415E && r.class != 0x3F742D26) {
            println!("{:08X} {} in {} {} B", r.class, r.name, e.info.name, r.body.len());
        }
        for r in d.records.iter().filter(|r| r.class == 0xB22B3E61 && r.name.contains("_Terrain_LOD0_Chunk_")) {
            match ground::solid_mesh(&r.body) {
                Ok((p, t)) => {
                    let grid = p.iter().filter(|q| ((q[0] / 2.0).round() * 2.0 - q[0]).abs() < 0.01 && ((q[1] / 2.0).round() * 2.0 - q[1]).abs() < 0.01).count();
                    let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
                    for q in &p { for k in 0..3 { lo[k] = lo[k].min(q[k]); hi[k] = hi[k].max(q[k]); } }
                    println!("CHUNK {} in {}: {} points ({} on 2 m grid), {} tris, x {:.0}..{:.0} y {:.0}..{:.0} z {:.1}..{:.1}", r.name, e.info.name, p.len(), grid, t.len(), lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]);
                }
                Err(x) => println!("CHUNKERR {} in {}: {x}", r.name, e.info.name),
            }
        }
        for r in d.records.iter().filter(|r| ground::is_solid(r)) {
            solid += 1;
            match ground::Ground::read(&r.body) {
                Ok(g) => { ok += 1; if a.get(1).map_or(true, |s| r.name.contains(s.as_str())) { println!("OK  {} in {}: {} corners", r.name, e.info.name, g.z.len()); } }
                Err(x) => println!("ERR {} in {}: {x}", r.name, e.info.name),
            }
        }
    }
    println!("{solid} solid ground meshes, {ok} readable");
}
