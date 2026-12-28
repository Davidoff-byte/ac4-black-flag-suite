//! `ac4outfit tree <builder>`: print an outfit builder's tables, rows and cells.
use bf_assets::entity::{self, decode_build_table, Library, Value};
use bf_assets::hashes;
use std::collections::HashSet;

pub fn run(dir: &std::path::Path, builder: &str) {
    let install = crate::studio::open_install(dir, None).unwrap();
    let mut lib = Library::new(&install);
    let root = lib.load_datafile_by_name(builder).unwrap();
    let mut seen = HashSet::new();
    tree(&mut lib, root, 0, &mut seen);
}

fn cls(lib: &mut Library, id: u64) -> String {
    lib.class_of(id).map(hashes::name).unwrap_or("?".into())
}

fn tree(lib: &mut Library, id: u64, d: usize, seen: &mut HashSet<u64>) {
    let pad = "  ".repeat(d);
    if !seen.insert(id) {
        println!("{pad}(seen {id:#x})");
        return;
    }
    let Some(r) = lib.get(id).cloned() else {
        println!("{pad}{id:#x} NOT FOUND");
        return;
    };
    let t = match decode_build_table(&r) {
        Ok(t) => t,
        Err(e) => {
            println!("{pad}{} [{}] {e}", r.name, hashes::name(r.class));
            return;
        }
    };
    println!("{pad}{} {:#x} [{}]", t.name, id, hashes::name(r.class));
    if let Some(tp) = t.template {
        let n = lib.name_of(tp);
        println!("{pad}  template {n} {tp:#x} [{}]", cls(lib, tp));
    }
    for c in &t.columns {
        let nodes: Vec<String> = c
            .nodes
            .iter()
            .map(|n| {
                format!(
                    "{}{}",
                    hashes::name(n.target_property),
                    match n.solver {
                        Some(entity::Solver::Material { target }) => format!("<mat {target:#x}>"),
                        Some(entity::Solver::Visual { target }) => format!("<vis {target:#x}>"),
                        None => String::new(),
                    }
                )
            })
            .collect();
        println!("{pad}  col {} pass {} {:?}", c.index, c.pass, nodes);
    }
    for (ri, row) in t.rows.iter().enumerate() {
        println!("{pad}  row {ri} w {} tag {}", row.weight, hashes::name(row.tag));
        for (k, p) in &row.cells {
            match &p.value {
                Value::Ref(rid) if *rid != 0 => {
                    let n = lib.name_of(*rid);
                    let c = cls(lib, *rid);
                    println!("{pad}    [{k}] {n} {rid:#x} [{c}]");
                    if c == "BuildTable" || c == "EntityBuilder" {
                        tree(lib, *rid, d + 3, seen);
                    }
                }
                v => println!("{pad}    [{k}] {v:?}"),
            }
        }
    }
    for sub in t.tables.clone() {
        println!("{pad}  subtable:");
        tree(lib, sub, d + 2, seen);
    }
}

pub fn ls(dir: &std::path::Path, forge: &str) {
    let f = bf_assets::Forge::open(&dir.join(format!("{forge}.forge"))).unwrap();
    for e in &f.entries {
        println!("{:#x} {} {} {}", e.file_id, hashes::name(e.type_hash), e.size, e.name);
    }
}

/// Write each datafile of a forge as `<name>.data` (BF-RW `BF_MODS` overlay layout).
pub fn unpack(forge: &std::path::Path, out: &std::path::Path) {
    let f = bf_assets::Forge::open(forge).unwrap();
    std::fs::create_dir_all(out).unwrap();
    for e in &f.entries {
        if e.file_id == 16 {
            continue;
        }
        let safe: String = e.name.chars().map(|c| if c.is_ascii_alphanumeric() || "_-.".contains(c) { c } else { '_' }).collect();
        let fname = format!("{:x}_{}.data", e.file_id, safe);
        std::fs::write(out.join(fname), f.read_raw(e).unwrap()).unwrap();
        println!("{}", e.name);
    }
}
