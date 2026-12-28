//! Pieces whose solid shape is not in reach. A `RigidBody` names its shape by id; when the game has read the object it takes
//! that shape without asking whether it came (0x5C7ADF: null read, and the loader never answers again). Retail cells may
//! name a shape that only a neighbour cell holds. For every catalog row: each shape its bodies name that neither its cell
//! nor a file the cell lists holds; and every cell with any such object, since lending loads the whole cell.
//! Shapes in DataPC.forge (always loaded) and in the world file of the map played on count as in reach.
//! args: game folder, catalog.txt, out folder, world (Cozumel: an own map; CaribbeanSea). Writes noshape.txt (ids) and
//! noshape_cells.txt (cell file ids).
use ac4map::{datafile::Datafile, entity::ENTITY_CLASS, layout::EntryRecord, modmap::companions, query};
use std::collections::{BTreeMap, BTreeSet, HashMap, HashSet};
use std::path::{Path, PathBuf};
const RIGID_BODY: u32 = 0x228F_402A;
const FILTER: u32 = 0x43EF_99C2;
/// (offset, tag, shape id) of every body in a record.
fn shapes(b: &[u8]) -> Vec<(usize, u8, u64)> {
    let (h, f) = (RIGID_BODY.to_le_bytes(), FILTER.to_le_bytes());
    (0..b.len().saturating_sub(40)).filter(|&o| b[o..o + 4] == h && b[o + 12..o + 16] == f).map(|o| (o, b[o + 29], u64::from_le_bytes(b[o + 31..o + 39].try_into().unwrap()))).collect()
}
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let rows: Vec<Vec<String>> = std::fs::read_to_string(&a[2]).unwrap().lines().map(|l| l.split('\t').map(String::from).collect()).filter(|r: &Vec<String>| r.len() == 5).collect();
    let mut by: BTreeMap<String, BTreeMap<String, Vec<&Vec<String>>>> = BTreeMap::new();
    for r in &rows { by.entry(if r[1].is_empty() { "CaribbeanSea".into() } else { r[1].clone() }).or_default().entry(r[2].clone()).or_default().push(r); }
    let (mut ids, mut cells) = (BTreeSet::new(), BTreeSet::new());
    let mut tags: BTreeMap<(u8, &str), usize> = BTreeMap::new();
    let mut raw = 0;
    let mut always: HashSet<u64> = HashSet::new();
    for (f, only) in [("DataPC.forge".to_string(), None), (format!("DataPC_{}.forge", a[4]), Some(a[4].as_str()))] {
        let p = Path::new(&a[1]).join(&f);
        for e in query::load_entries(&p).unwrap().entries.iter().filter(|e| only.is_none_or(|n| e.info.name == n)) {
            let Some(d) = query::read_entry_bytes(&p, e.offset, e.size_on_disk as u32).ok().and_then(|b| Datafile::parse(&b).ok()) else { continue };
            if only.is_some() { println!("world file {} with {} records", e.info.name, d.records.len()); }
            always.insert(e.file_id);
            always.extend(d.records.iter().map(|r| r.id));
        }
    }
    for (forge, list) in &by {
        let p: PathBuf = Path::new(&a[1]).join(format!("DataPC_{forge}.forge"));
        let es = query::load_entries(&p).unwrap().entries;
        let file: HashMap<u64, &EntryRecord> = es.iter().map(|e| (e.file_id, e)).collect();
        let rd = |e: &EntryRecord| query::read_entry_bytes(&p, e.offset, e.size_on_disk as u32).ok().and_then(|b| Datafile::parse(&b).ok());
        let mut inside: HashMap<u64, HashSet<u64>> = HashMap::new();
        for (cell, rs) in list {
            let Some(e) = es.iter().find(|e| e.info.name == *cell) else { println!("{forge} {cell}: no such cell"); continue };
            let Some(d) = rd(e) else { println!("{forge} {cell}: unreadable"); continue };
            let own: HashSet<u64> = d.records.iter().map(|r| r.id).collect();
            let comp = companions(&d.prefetch).unwrap();
            let listed: HashSet<u64> = comp.iter().copied().collect();
            let mut lone: Vec<(u64, String, u64, bool)> = Vec::new();
            for r in d.records.iter().filter(|r| r.class == ENTITY_CLASS) {
                raw += r.body.windows(4).filter(|w| *w == RIGID_BODY.to_le_bytes()).count();
                for (_, t, s) in shapes(&r.body) {
                    let how = if s == 0 { "none" } else if own.contains(&s) { "own" } else if listed.contains(&s) { "listed" } else if always.contains(&s) { "always there" }
                        else if comp.iter().any(|c| inside.entry(*c).or_insert_with(|| file.get(c).and_then(|e| rd(e)).map(|d| d.records.iter().map(|r| r.id).collect()).unwrap_or_default()).contains(&s)) { "in a listed file" }
                        else { "missing" };
                    *tags.entry((t, how)).or_default() += 1;
                    if how == "missing" { lone.push((r.id, r.name.clone(), s, file.contains_key(&s))); }
                }
            }
            if !lone.is_empty() {
                cells.insert(e.file_id);
                println!("cell {forge} {cell} {:X}: {} objects, e.g. {:?}", e.file_id, lone.len(), lone.iter().take(2).map(|l| format!("{:X} {} -> {:X} file {}", l.0, l.1, l.2, l.3)).collect::<Vec<_>>());
            }
            for r in rs { let id = u64::from_str_radix(&r[3], 16).unwrap();
                if let Some(l) = lone.iter().find(|l| l.0 == id) { ids.insert(id); println!("PIECE {id:X} {} {forge} {cell} {} shape {:X}", r[0], r[4], l.2); } }
        }
    }
    println!("bodies by tag and where the shape is: {tags:?}; {raw} body hashes in all");
    println!("{} pieces, {} cells of {} pieces, {} cells", ids.len(), cells.len(), rows.len(), by.values().map(|l| l.len()).sum::<usize>());
    let put = |n: &str, s: &BTreeSet<u64>| std::fs::write(Path::new(&a[3]).join(n), s.iter().map(|i| format!("{i:X}\n")).collect::<String>()).unwrap();
    put("noshape.txt", &ids); put("noshape_cells.txt", &cells);
}
