mod datafile;
mod forgeout;
mod recolor;
mod server;
mod slot;
mod studio;
mod tables;
mod tree;

use std::path::PathBuf;

fn game_dir() -> PathBuf {
    if let Some(d) = bf_assets::game_dir() {
        return d;
    }
    for c in [r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag"] {
        let p = PathBuf::from(c);
        if p.join("DataPC.forge").exists() {
            return p;
        }
    }
    panic!("AC4 install not found: set BF_GAME_DIR");
}

fn main() {
    if std::env::var_os("BF_HASHES").is_none() {
        let p = r"D:\AC4-RE\ac4tweaker\hashes\Hashes.hl";
        if std::path::Path::new(p).exists() {
            std::env::set_var("BF_HASHES", p);
        }
    }
    let args: Vec<String> = std::env::args().skip(1).collect();
    let dir = game_dir();
    match args.first().map(String::as_str) {
        Some("tree") => tree::run(&dir, &args[1]),
        Some("ls") => tree::ls(&dir, &args[1]),
        Some("unpack") => tree::unpack(std::path::Path::new(&args[1]), std::path::Path::new(&args[2])),
        Some("export") => {
            let p: studio::Project = serde_json::from_slice(&std::fs::read(&args[1]).unwrap()).unwrap();
            let out = args.get(2).map(PathBuf::from).unwrap_or_else(studio::default_out_root);
            let t = std::time::Instant::now();
            match studio::export(&dir, &p, &out) {
                Ok(r) => {
                    println!("{}", serde_json::to_string_pretty(&r).unwrap());
                    println!("export took {:?}", t.elapsed());
                    if !r.ok {
                        std::process::exit(2);
                    }
                }
                Err(e) => {
                    eprintln!("export failed: {e}");
                    std::process::exit(1);
                }
            }
        }
        Some("raw") => {
            // raw <id hex> <out file>: the retail datafile bytes (decompressed)
            let inst = studio::open_install(&dir, None).unwrap();
            let id = studio::unhex(&args[1]).unwrap();
            let (f, e) = inst.entry_by_id(id).expect("no such entry");
            std::fs::write(&args[2], f.read_raw(e).unwrap()).unwrap();
        }
        Some("patchdf") => {
            // env PATCH_FORGE=<forge path> searches that forge first.
            // patchdf <datafile id> <record id> <body offset> <u32 value> <mod name> [out root]: copy one retail
            // datafile, set a u32 in one record body, write it as a ModPackages forge Mods/<name>/DataPC_<name>.forge.
            let pf = std::env::var("PATCH_FORGE").ok().map(PathBuf::from); let inst = studio::open_install(&dir, pf.as_deref()).unwrap();
            let id = studio::unhex(&args[1]).unwrap();
            let rid = studio::unhex(&args[2]).unwrap();
            let off: usize = args[3].parse().unwrap();
            let val: u32 = args[4].parse().unwrap();
            let name = &args[5];
            let (f, e) = inst.entry_by_id(id).expect("no such entry");
            let raw = f.read_raw(e).unwrap();
            let mut d = datafile::Datafile::parse(&raw).unwrap();
            let r = d.find_mut(rid).expect("no such record");
            let old = u32::from_le_bytes(r.body[off..off + 4].try_into().unwrap());
            r.body[off..off + 4].copy_from_slice(&val.to_le_bytes());
            let stored = d.serialize();
            let back = bf_assets::container::read_datafile(&stored).unwrap();
            assert!(back.len() == d.records.len() && back.iter().zip(&d.records).all(|(a, b)| a.id == b.id && a.body == b.body), "round trip");
            let root = args.get(6).map(PathBuf::from).unwrap_or_else(studio::default_out_root);
            let out = root.join("Mods").join(name);
            std::fs::create_dir_all(&out).unwrap();
            let forge = out.join(format!("DataPC_{name}.forge"));
            let n = forgeout::write_forge(&forge, &dir, &[forgeout::OutEntry { file_id: id, type_hash: e.type_hash, name: e.name.clone(), stored }]).unwrap();
            println!("{}: entry {:#x} {} type {:08x}, record {:#x} +{}: {} -> {}, {} bytes", forge.display(), id, e.name, e.type_hash, rid, off, old, val, n);
        }
        Some("setbody") => {
            // setbody <datafile id> <record id> <body file> <mod name> [out root]  (env PATCH_FORGE as patchdf):
            // replace one record body of a retail datafile, write a ModPackages forge Mods/<name>/DataPC_<name>.forge.
            let pf = std::env::var("PATCH_FORGE").ok().map(PathBuf::from);
            let inst = studio::open_install(&dir, pf.as_deref()).unwrap();
            let id = studio::unhex(&args[1]).unwrap();
            let rid = studio::unhex(&args[2]).unwrap();
            let body = std::fs::read(&args[3]).unwrap();
            let name = &args[4];
            let (f, e) = inst.entry_by_id(id).expect("no such entry");
            let mut d = datafile::Datafile::parse(&f.read_raw(e).unwrap()).unwrap();
            let r = d.find_mut(rid).expect("no such record");
            let old = r.body.len();
            r.body = body;
            let stored = d.serialize();
            let back = bf_assets::container::read_datafile(&stored).unwrap();
            assert!(back.len() == d.records.len() && back.iter().zip(&d.records).all(|(a, b)| a.id == b.id && a.body == b.body), "round trip");
            let root = args.get(5).map(PathBuf::from).unwrap_or_else(studio::default_out_root);
            let out = root.join("Mods").join(name);
            std::fs::create_dir_all(&out).unwrap();
            let forge = out.join(format!("DataPC_{name}.forge"));
            let n = forgeout::write_forge(&forge, &dir, &[forgeout::OutEntry { file_id: id, type_hash: e.type_hash, name: e.name.clone(), stored }]).unwrap();
            println!("{}: entry {:#x} record {:#x} body {} -> {} bytes, forge {} bytes", forge.display(), id, rid, old, d.find(rid).unwrap().body.len(), n);
        }
        Some("mergerec") => {
            // mergerec <dst datafile id> <root body file> <mod name> <out root> <src datafile id> <record id>...
            // (env PATCH_FORGE as patchdf): replace the dst datafile's root record body, append copies of records from
            // another datafile, write a ModPackages forge Mods/<name>/DataPC_<name>.forge.
            let pf = std::env::var("PATCH_FORGE").ok().map(PathBuf::from);
            let inst = studio::open_install(&dir, pf.as_deref()).unwrap();
            let id = studio::unhex(&args[1]).unwrap();
            let body = std::fs::read(&args[2]).unwrap();
            let name = &args[3];
            let root = PathBuf::from(&args[4]);
            let sid = studio::unhex(&args[5]).unwrap();
            let (f, e) = inst.entry_by_id(id).expect("no such dst entry");
            let mut d = datafile::Datafile::parse(&f.read_raw(e).unwrap()).unwrap();
            let sinst = studio::open_install(&dir, std::env::var("SRC_FORGE").ok().map(PathBuf::from).as_deref()).unwrap();
            let (sf, se) = sinst.entry_by_id(sid).expect("no such src entry");
            let src = datafile::Datafile::parse(&sf.read_raw(se).unwrap()).unwrap();
            d.records[0].body = body;
            for r in &args[6..] {
                let rid = studio::unhex(r).unwrap();
                assert!(d.find(rid).is_none(), "record already in dst");
                d.records.push(src.find(rid).expect("no such src record").clone());
            }
            let stored = d.serialize();
            let back = bf_assets::container::read_datafile(&stored).unwrap();
            assert!(back.len() == d.records.len() && back.iter().zip(&d.records).all(|(a, b)| a.id == b.id && a.body == b.body), "round trip");
            let out = root.join("Mods").join(name);
            std::fs::create_dir_all(&out).unwrap();
            let forge = out.join(format!("DataPC_{name}.forge"));
            let n = forgeout::write_forge(&forge, &dir, &[forgeout::OutEntry { file_id: id, type_hash: e.type_hash, name: e.name.clone(), stored }]).unwrap();
            println!("{}: entry {:#x} records {}, forge {} bytes", forge.display(), id, d.records.len(), n);
        }
        Some("rawf") => {
            // rawf <forge path> <id hex> <out file>
            let f = bf_assets::Forge::open(std::path::Path::new(&args[1])).unwrap();
            let id = studio::unhex(&args[2]).unwrap();
            let e = f.entries.iter().find(|e| e.file_id == id).expect("no such entry");
            std::fs::write(&args[3], f.read_raw(e).unwrap()).unwrap();
        }
        Some("cmpdf") => {
            // cmpdf <a.data> <b.data>: compare two stored datafiles record by record
            let a = datafile::Datafile::parse(&std::fs::read(&args[1]).unwrap()).unwrap();
            let b = datafile::Datafile::parse(&std::fs::read(&args[2]).unwrap()).unwrap();
            println!("prefetch equal: {} ({} / {} bytes)", a.prefetch == b.prefetch, a.prefetch.len(), b.prefetch.len());
            println!("records {} / {}", a.records.len(), b.records.len());
            let mut diff = 0;
            for (x, y) in a.records.iter().zip(&b.records) {
                if x.id != y.id || x.class != y.class || x.name != y.name || x.name_len_raw != y.name_len_raw || x.prefix != y.prefix || x.body != y.body || x.table_extra != y.table_extra {
                    diff += 1;
                    if diff <= 5 {
                        println!("differs: {:#x} {}", x.id, x.name);
                    }
                }
            }
            println!("differing records: {diff}");
        }
        Some("deps") => {
            // deps <stored datafile>: external forge roots referenced vs the prefetch list
            let inst = studio::open_install(&dir, None).unwrap();
            let d = datafile::Datafile::parse(&std::fs::read(&args[1]).unwrap()).unwrap();
            let own: std::collections::HashSet<u64> = d.records.iter().map(|r| r.id).collect();
            let pf = &d.prefetch;
            let n = u16::from_le_bytes([pf[2], pf[3]]) as usize;
            let pre: Vec<u64> = (0..n).map(|i| u64::from_le_bytes(pf[4 + 11 * i..12 + 11 * i].try_into().unwrap())).collect();
            println!("prefetch header {:02x?}, {} ids, len ok {}", &pf[..4], n, 4 + 11 * n == pf.len());
            let mut ext: std::collections::BTreeSet<u64> = Default::default();
            for r in &d.records {
                for b in [&r.prefix, &r.body] {
                    for w in b.windows(8) {
                        let v = u64::from_le_bytes(w.try_into().unwrap());
                        if v > 0xFFFF && !own.contains(&v) && inst.entry_by_id(v).is_some() {
                            ext.insert(v);
                        }
                    }
                }
            }
            let pre_set: std::collections::BTreeSet<u64> = pre.iter().copied().collect();
            println!("external roots referenced: {}, in prefetch: {}", ext.len(), ext.intersection(&pre_set).count());
            for v in ext.difference(&pre_set).take(20) {
                println!("  not in prefetch: {v:#x}");
            }
            for v in pre_set.difference(&ext).take(20) {
                println!("  prefetch only: {v:#x}");
            }
        }
        Some("skels") => {
            // skels <stored datafile>: every skeleton reference, per record, not deduped
            let inst = studio::open_install(&dir, None).unwrap();
            let d = datafile::Datafile::parse(&std::fs::read(&args[1]).unwrap()).unwrap();
            let own: std::collections::HashMap<u64, (u32, String)> = d.records.iter().map(|r| (r.id, (r.class, r.name.clone()))).collect();
            let sk = bf_assets::skeleton::SKELETON;
            let mut total = 0;
            for r in &d.records {
                if r.class == sk {
                    println!("own skeleton record {:#x} {}", r.id, r.name);
                }
                let mut hits = Vec::new();
                for (k, w) in r.body.windows(8).enumerate() {
                    let v = u64::from_le_bytes(w.try_into().unwrap());
                    if v == r.id { continue; }
                    let name = match own.get(&v) {
                        Some((c, n)) if *c == sk => Some(format!("{n} (own)")),
                        Some(_) => None,
                        None => inst.entry_by_id(v).filter(|(_, e)| e.type_hash == sk).map(|(_, e)| e.name.clone()),
                    };
                    if let Some(n) = name { hits.push(format!("@{k:#x} {n}")); }
                }
                if !hits.is_empty() {
                    total += hits.len();
                    println!("{:#x} {} [{:#x}]: {}", r.id, r.name, r.class, hits.join(", "));
                }
            }
            println!("total skeleton refs {total}");
        }
        Some("trail") => {
            // trail <stored datafile>: check each skeleton's per-bone (index, descendants) trailer
            let d = datafile::Datafile::parse(&std::fs::read(&args[1]).unwrap()).unwrap();
            for r in d.records.iter().filter(|r| r.class == bf_assets::skeleton::SKELETON) {
                let res = bf_assets::Resource { id: r.id, class: r.class, name: r.name.clone(), body: r.body.clone() };
                let sk = bf_assets::skeleton::decode_skeleton(&res).unwrap();
                let b = &r.body;
                let pat = 0x95741049u32.to_le_bytes();
                let mut heads = Vec::new();
                let mut o = 21usize;
                while o + 4 <= b.len() {
                    if b[o..o + 4] == pat && o >= 9 && b[o - 9] == 0 { heads.push(o); }
                    o += 1;
                }
                // trailer of bone i = 2 bytes before the next bone's header (bone i+1); last bone unknown end
                let n = sk.bones.len();
                let desc = |i: usize| (0..n).filter(|&j| { let mut p = sk.bones[j].parent; while let Some(q) = p { if q == i { break; } p = sk.bones[q].parent; } p == Some(i) }).count();
                let mut bad = 0;
                let mut preorder = true;
                for i in 0..n.saturating_sub(1) {
                    let e = heads[i + 1] - 9;
                    if b[e - 2] as usize != i || b[e - 1] as usize != desc(i) { bad += 1; if bad <= 3 { println!("  {} bone {i}: trailer ({}, {}), tree ({i}, {})", r.name, b[e-2], b[e-1], desc(i)); } }
                    if let Some(p) = sk.bones[i + 1].parent { if p > i { preorder = false; } }
                    // pre-order: subtree of i is contiguous i+1..=i+desc
                    let d = desc(i);
                    if (i + 1..=i + d).any(|j| { let mut p = sk.bones[j].parent; while let Some(q) = p { if q == i { break; } p = sk.bones[q].parent; } p != Some(i) }) { preorder = false; }
                }
                println!("{} {:#x}: {} bones, {} headers, trailer mismatches {bad}, contiguous pre-order {preorder}", r.name, r.id, n, heads.len());
            }
        }
        Some("skeljson") => {
            // skeljson <stored datafile>: per skeleton, bones as [name, parent, [other bone indices referenced in the bone record]]
            let d = datafile::Datafile::parse(&std::fs::read(&args[1]).unwrap()).unwrap();
            let mut out = Vec::new();
            for r in d.records.iter().filter(|r| r.class == bf_assets::skeleton::SKELETON) {
                let res = bf_assets::Resource { id: r.id, class: r.class, name: r.name.clone(), body: r.body.clone() };
                let sk = bf_assets::skeleton::decode_skeleton(&res).unwrap();
                let b = &r.body;
                let pat = 0x95741049u32.to_le_bytes();
                let mut heads = Vec::new();
                let mut o = 21usize;
                while o + 4 <= b.len() {
                    if b[o..o + 4] == pat && o >= 9 && b[o - 9] == 0 { heads.push(o); }
                    o += 1;
                }
                let idx: std::collections::HashMap<u64, usize> = sk.bones.iter().enumerate().map(|(i, x)| (x.object_id, i)).collect();
                let mut bones = Vec::new();
                for (i, bo) in sk.bones.iter().enumerate() {
                    let s0 = heads[i] - 9;
                    let s1 = if i + 1 < heads.len() { heads[i + 1] - 9 } else { b.len() };
                    let mut refs = Vec::new();
                    for (k, w) in b[s0 + 9..s1].windows(8).enumerate() {
                        let v = u64::from_le_bytes(w.try_into().unwrap());
                        if let Some(&j) = idx.get(&v) { if j != i { refs.push(serde_json::json!([j, k, b[s0 + 9 + k - 1]])); } }
                    }
                    bones.push(serde_json::json!([bo.name, bo.parent, refs, bf_assets::hashes::name(bo.name)]));
                }
                out.push(serde_json::json!({"id": format!("{:x}", r.id), "name": r.name, "bones": bones}));
            }
            println!("{}", serde_json::to_string(&out).unwrap());
        }
        Some("recs") => {
            let d = datafile::Datafile::parse(&std::fs::read(&args[1]).unwrap()).unwrap();
            for r in &d.records {
                println!("{:#x} {:08x} {} {}", r.id, r.class, r.body.len(), r.name);
                if std::env::var_os("AC4OS_RECS_FULL").is_some() {
                    println!("   name_len_raw {:#x} prefix {:02x?} extra {:?}", r.name_len_raw, r.prefix, r.table_extra);
                }
            }
        }
        Some("name") => {
            let inst = studio::open_install(&dir, None).unwrap();
            for a in &args[1..] {
                let id = studio::unhex(a).unwrap();
                match inst.entry_by_id(id) { Some((_, e)) => println!("{a} {:08x} {}", e.type_hash, e.name), None => println!("{a} ?") }
            }
        }
        Some("findu32") => {
            // findu32 <datafile> <hex u32>...: offsets of each value in every record
            let d = datafile::Datafile::parse(&std::fs::read(&args[1]).unwrap()).unwrap();
            for a in &args[2..] {
                let v = u32::from_str_radix(a.trim_start_matches("0x"), 16).unwrap().to_le_bytes();
                for r in &d.records {
                    let hits: Vec<usize> = r.body.windows(4).enumerate().filter(|(_, w)| *w == v).map(|(i, _)| i).collect();
                    if !hits.is_empty() { println!("{a} in {} ({:08x}) at {:x?}", r.name, r.class, hits); }
                }
            }
        }
        Some("cells") => {
            // cells <datafile> <record name substring>: columns and cells of a BuildTable
            let d = datafile::Datafile::parse(&std::fs::read(&args[1]).unwrap()).unwrap();
            for r in d.records.iter().filter(|r| r.name.contains(&args[2])) {
                let Ok(s) = tables::spans(&r.body) else { continue };
                println!("== {} ({} columns)", r.name, s.columns.len());
                for c in &s.columns { println!("col idx {} id {:#x} pass {} nodes {} solver {} bytes {:02x?}", c.index, c.id, c.pass, c.nodes, c.solver, &r.body[c.span.clone()]); }
                for (ri, row) in s.rows.iter().enumerate() {
                    for c in &row.cells { println!("row {ri} cell idx {} dt {:08x} ty {:08x} ref {:#x} bytes {:02x?}", c.index, c.data_type, c.ty, c.ref_id, &r.body[c.span.clone()]); }
                }
            }
        }
        Some("body") => {
            // body <datafile> <record id hex> <out>: write one record's body
            let d = datafile::Datafile::parse(&std::fs::read(&args[1]).unwrap()).unwrap();
            let id = studio::unhex(&args[2]).unwrap();
            let r = d.find(id).expect("no record");
            std::fs::write(&args[3], &r.body).unwrap();
            println!("{} {:08x} {} bytes, prefix {} bytes", r.name, r.class, r.body.len(), r.prefix.len());
        }
        Some("bones") => {
            // bones <outfit> [mod forge]: skeleton sizes of the composed outfit
            let inst = studio::open_install(&dir, args.get(2).map(std::path::Path::new)).unwrap();
            let mut lib = bf_assets::entity::Library::new(&inst);
            let m = studio::compose(&mut lib, &args[1]).unwrap();
            let mut total = 0;
            for id in m.skeleton.as_ref().map(|s| std::iter::once(s.base).chain(s.addons.iter().copied()).collect::<Vec<_>>()).unwrap_or_default() {
                let n = lib.skeleton(id).map(|s| s.bones.len()).unwrap_or(0);
                total += n;
                println!("{:>4}  {}", n, lib.name_of(id));
            }
            println!("sum {total}, composed (deduped by name) {}", m.skeleton.as_ref().map(|s| s.bones.len()).unwrap_or(0));
            if let Some(sk) = &m.skeleton {
                let base = lib.skeleton(sk.base).unwrap();
                let adds: Vec<_> = sk.addons.iter().map(|&a| lib.skeleton(a).unwrap()).collect();
                println!("engine merge (sub_449E80 rules): {}", studio::engine_bone_count(&base, &adds));
                if std::env::var_os("AC4OS_PERM").is_some() {
                    // every addon order: min / max bone count
                    let n = adds.len();
                    let mut idx: Vec<usize> = (0..n).collect();
                    let (mut lo, mut hi) = (usize::MAX, 0);
                    let mut c = vec![0usize; n];
                    let mut eval = |idx: &Vec<usize>, lo: &mut usize, hi: &mut usize| {
                        let v: Vec<_> = idx.iter().map(|&i| adds[i].clone()).collect();
                        let k = studio::engine_bone_count(&base, &v);
                        *lo = (*lo).min(k);
                        if k > *hi {
                            *hi = k;
                            println!("  {k}: {:?}", v.iter().map(|s| s.name.as_str()).collect::<Vec<_>>());
                        }
                    };
                    eval(&idx, &mut lo, &mut hi);
                    let mut i = 0;
                    while i < n {
                        if c[i] < i {
                            if i % 2 == 0 { idx.swap(0, i) } else { idx.swap(c[i], i) }
                            eval(&idx, &mut lo, &mut hi);
                            c[i] += 1;
                            i = 0;
                        } else {
                            c[i] = 0;
                            i += 1;
                        }
                    }
                    println!("orders: min {lo} max {hi}");
                }
            }
        }
        None | Some("serve") => {
            let port = args.get(1).and_then(|s| s.parse().ok()).unwrap_or(8747);
            let install_target = std::env::var_os("AC4OS_INSTALL").map(PathBuf::from).unwrap_or_else(|| PathBuf::from(r"D:\AC4-MAIN\game"));
            let cfg = server::Config { game_dir: dir, out_root: studio::default_out_root(), install_target };
            if let Err(e) = server::serve(cfg, port) {
                eprintln!("serve failed: {e}");
                std::process::exit(1);
            }
        }
        _ => eprintln!("usage: ac4outfit [serve [port]] | export <project.json> [out] | tree <builder>"),
    }
}
