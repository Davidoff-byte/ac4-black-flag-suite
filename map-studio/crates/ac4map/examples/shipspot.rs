//! Whether the ships' chart of a built own map has water at places. args: forge, x y ...
use ac4map::{datafile::Datafile, hashes::crc32, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let l = query::load_entries(p).unwrap(); let e = l.entries.iter().find(|e| e.file_id == ac4map::newmap::FREE_WORLDS[0].1).unwrap();
    let d = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
    let b = &d.records.iter().find(|r| r.class == crc32("NavalMeshStruct")).unwrap().body;
    let u = |o: usize| u32::from_le_bytes(b[o..o + 4].try_into().unwrap()) as usize; let w = |o: usize| u16::from_le_bytes(b[o..o + 2].try_into().unwrap()) as usize;
    let tri = u(17); let mut o = 21 + 24 * tri; let pts = u(o); o += 4 + 16 * pts;
    let low = f32::from_le_bytes(b[o..o + 4].try_into().unwrap()); let (tile, n) = (w(o + 8) as f32, w(o + 12)); o += 20; let cells = u(o); o += 4;
    let mut water = Vec::new(); for _ in 0..cells { let k = u(o + 12); water.push(k > 0); o += 16 + 2 * k; }
    println!("{tri} triangles, squares of {tile} m, {} of {cells} without water", water.iter().filter(|w| !**w).count());
    for y in (((-300.0 - low) / tile) as usize..=((300.0 - low) / tile) as usize).rev() { println!("{:>6} {}", low + tile * y as f32, (((-300.0 - low) / tile) as usize..=((300.0 - low) / tile) as usize).map(|x| if water[y * n + x] { '~' } else { '#' }).collect::<String>()); }
    for c in a[2..].chunks(2) { let (x, y): (f32, f32) = (c[0].parse().unwrap(), c[1].parse().unwrap()); let (i, j) = (((x - low) / tile) as usize, ((y - low) / tile) as usize);
        println!("({x}, {y}): {}", if water[j * n + i] { "ships can sail" } else { "no ship water" }); } }
