//! Squares whose corners differ a lot, before and after a map's ground edits, inside a box. args: forge edits.json x0 y0 x1 y1
use ac4map::{datafile::Datafile, ground, query};
fn main() {
    let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let v: serde_json::Value = serde_json::from_str(&std::fs::read_to_string(&a[2]).unwrap()).unwrap();
    let e: ground::GroundEdits = serde_json::from_value(v["ground"].clone()).unwrap();
    let b: Vec<f32> = a[3..7].iter().map(|s| s.parse().unwrap()).collect();
    let l = query::load_entries(p).unwrap();
    let body = l.entries.iter().filter(|e| e.info.name.starts_with("Cell00340")).find_map(|e| Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).ok()?).ok()?.records.into_iter().find(|r| ground::is_solid(r)).map(|r| r.body)).unwrap();
    let mut g = ground::Ground::read(&body).unwrap();
    let count = |g: &ground::Ground| { let mut n = 0; let mut ex = vec![]; for (&s, _) in &g.squares { let (x, y) = (s.0 as f32 * 2.0, s.1 as f32 * 2.0); if x < b[0] || x > b[2] || y < b[1] || y > b[3] { continue; }
        let zs: Vec<f32> = ground::corners(s).iter().map(|c| g.z[c]).collect(); let d = zs.iter().cloned().fold(f32::MIN, f32::max) - zs.iter().cloned().fold(f32::MAX, f32::min); if d > 6.0 { n += 1; if ex.len() < 6 { ex.push((s, zs)); } } } (n, ex) };
    println!("before: {:?}", count(&g));
    g.apply(&e).unwrap();
    println!("after: {:?}", count(&g));
    let mut holes = 0; let mut ex = vec![];
    for x in (b[0] / 2.0) as i32..(b[2] / 2.0) as i32 { for y in (b[1] / 2.0) as i32..(b[3] / 2.0) as i32 { if !g.squares.contains_key(&(x, y)) { holes += 1; if ex.len() < 8 { ex.push((x * 2, y * 2, ground::corners((x, y)).iter().map(|c| g.z.get(c).copied()).collect::<Vec<_>>())); } } } }
    println!("holes in the box: {holes} {ex:?}");
}
// (holes: run with HOLES=1 to list missing squares inside the box after the edits)
