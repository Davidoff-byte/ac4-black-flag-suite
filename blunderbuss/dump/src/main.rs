//! bbdump <forge> <name-substring|0xid>... : write each matching datafile's records in the
//! gbs_hex text format (`== name id 0x.. class 0x.. N bytes` + hex lines) on stdout.
//! bbdump <forge> --list : entry list.
use bf_assets::container::{decode_container, CONTAINER_MAGIC};
use std::io::Write;

fn u16a(b: &[u8], o: usize) -> u16 { u16::from_le_bytes([b[o], b[o + 1]]) }
fn u32a(b: &[u8], o: usize) -> u32 { u32::from_le_bytes(b[o..o + 4].try_into().unwrap()) }
fn u64a(b: &[u8], o: usize) -> u64 { u64::from_le_bytes(b[o..o + 8].try_into().unwrap()) }

fn main() {
    let a: Vec<String> = std::env::args().skip(1).collect();
    let f = bf_assets::Forge::open(std::path::Path::new(&a[0])).unwrap();
    let mut out = std::io::BufWriter::new(std::io::stdout().lock());
    for e in &f.entries {
        let hit = a[1..].iter().any(|q| {
            if let Some(h) = q.strip_prefix("0x") { u64::from_str_radix(h, 16).ok() == Some(e.file_id) } else { e.name.contains(q.as_str()) }
        });
        let recq: Vec<u32> = a[1..].iter().filter_map(|q| q.strip_prefix("rec:").and_then(|h| u32::from_str_radix(h.trim_start_matches("0x"), 16).ok())).collect();
        let grepq: Vec<Vec<u8>> = a[1..].iter().filter_map(|q| q.strip_prefix("grep:").map(|h| (0..h.len()/2).map(|i| u8::from_str_radix(&h[2*i..2*i+2],16).unwrap()).collect())).collect();
        if !grepq.is_empty() {
            if e.file_id == 16 { continue; }
            let stored = match f.read_raw(e) { Ok(s) => s, Err(_) => continue };
            if stored.len() < 4 { continue; } let pl = u32a(&stored, 0) as usize; let start = 4 + pl;
            if stored.len() < start + 8 || u64a(&stored, start) != CONTAINER_MAGIC { continue; }
            let r = std::panic::catch_unwind(|| { let (_t, next) = decode_container(&stored, start).unwrap(); decode_container(&stored, next).unwrap().0 });
            let data = match r { Ok(d) => d, Err(_) => continue };
            for g in &grepq { if data.windows(g.len()).any(|w| w == &g[..]) { writeln!(out, "GREP hit in datafile {} {:#x}", e.name, e.file_id).unwrap(); } }
            continue;
        }
        if !recq.is_empty() {
            if e.file_id == 16 { continue; }
            let stored = match f.read_raw(e) { Ok(s) => s, Err(_) => continue };
            if stored.len() < 4 { continue; } let pl = u32a(&stored, 0) as usize; let start = 4 + pl;
            if stored.len() < start + 8 || u64a(&stored, start) != CONTAINER_MAGIC { continue; }
            let (table, _next) = match std::panic::catch_unwind(|| decode_container(&stored, start).unwrap()) { Ok(x) => x, Err(_) => continue };
            let n = u16a(&table, 0) as usize; let mut te = 2usize;
            for _ in 0..n { if te + 14 > table.len() { break; } let id = u64a(&table, te); let k = u16a(&table, te + 12) as usize; te += 14 + 2 * k;
                if recq.contains(&(id as u32)) { writeln!(out, "REC {:#x} in datafile {} {:#x}", id, e.name, e.file_id).unwrap(); } }
            continue;
        }
        if !hit || e.file_id == 16 { continue; }
        let stored = match f.read_raw(e) { Ok(s) => s, Err(err) => { eprintln!("{} read: {err}", e.name); continue; } };
        let pl = u32a(&stored, 0) as usize;
        let start = 4 + pl;
        if u64a(&stored, start) != CONTAINER_MAGIC { eprintln!("{}: no container", e.name); continue; }
        let (table, next) = decode_container(&stored, start).unwrap();
        let (data, _) = decode_container(&stored, next).unwrap();
        let n = u16a(&table, 0) as usize;
        let (mut te, mut pos) = (2usize, 0usize);
        writeln!(out, "#DATAFILE {} {:#x} records {}", e.name, e.file_id, n).unwrap();
        for _ in 0..n {
            let id = u64a(&table, te);
            let size = u32a(&table, te + 8) as usize;
            let k = u16a(&table, te + 12) as usize;
            te += 14 + 2 * k;
            let class = u32a(&data, pos);
            let body_size = u32a(&data, pos + 4) as usize;
            let nl = (u32a(&data, pos + 8) & 0xFF_FFFF) as usize;
            let name: String = data[pos + 12..pos + 12 + nl].iter().map(|&c| c as char).collect();
            let end = pos + size;
            let body = &data[end - body_size..end];
            writeln!(out, "== {} id {:#x} class {:#x} {} bytes", name, id, class, body.len()).unwrap();
            for (i, ch) in body.chunks(32).enumerate() {
                let h: String = ch.iter().map(|b| format!("{b:02x}")).collect();
                writeln!(out, "  {:06x}:{}", i * 32, h).unwrap();
            }
            pos = end;
        }
    }
}
