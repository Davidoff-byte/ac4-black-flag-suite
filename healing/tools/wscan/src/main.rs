use bf_assets::container::{read_datafile, Resource};
use std::io::{Read, Seek, SeekFrom};

/// Minimal forge reader for v27 (SP, header @0x41A, 192-byte info) and v26 (MP, header @0x416, 188-byte info).
struct Ent { index: usize, offset: u64, file_id: u64, size: u32, name: String }
struct Forge { file: std::sync::Mutex<std::fs::File>, entries: Vec<Ent> }
impl Forge {
    fn open(p: &Path) -> Result<Self, String> {
        let mut f = std::fs::File::open(p).map_err(|e| e.to_string())?;
        let mut h = vec![0u8; 0x500];
        f.read_exact(&mut h).map_err(|e| e.to_string())?;
        if &h[..9] != b"scimitar\0" { return Err("magic".into()); }
        let ver = u32::from_le_bytes(h[9..13].try_into().unwrap());
        let info_sz = match ver { 27 => 192usize, 26 => 188, _ => return Err(format!("ver {ver}")) };
        let dh = u64::from_le_bytes(h[13..21].try_into().unwrap()) as usize;
        let so = if ver == 26 { 0x20 } else { 0x24 }; let mut set_off = i64::from_le_bytes(h[dh + so..dh + so + 8].try_into().unwrap());
        let mut entries = Vec::new();
        while set_off >= 0 {
            let mut sh = [0u8; 48];
            f.seek(SeekFrom::Start(set_off as u64)).map_err(|e| e.to_string())?;
            f.read_exact(&mut sh).map_err(|e| e.to_string())?;
            let n = u32::from_le_bytes(sh[0..4].try_into().unwrap()) as usize;
            let io = i64::from_le_bytes(sh[8..16].try_into().unwrap()) as u64;
            let next = i64::from_le_bytes(sh[16..24].try_into().unwrap());
            let info = i64::from_le_bytes(sh[32..40].try_into().unwrap()) as u64;
            let isz = if ver == 26 { 16usize } else { 20 };
            let mut idx = vec![0u8; n * isz];
            f.seek(SeekFrom::Start(io)).map_err(|e| e.to_string())?;
            f.read_exact(&mut idx).map_err(|e| e.to_string())?;
            let mut inf = vec![0u8; n * info_sz];
            f.seek(SeekFrom::Start(info)).map_err(|e| e.to_string())?;
            f.read_exact(&mut inf).map_err(|e| e.to_string())?;
            for i in 0..n {
                let e = &idx[i * isz..];
                let m = &inf[i * info_sz + 0x2C..i * info_sz + 0x2C + 128];
                let l = m.iter().position(|&c| c == 0).unwrap_or(128);
                entries.push(Ent { index: entries.len(), offset: i64::from_le_bytes(e[0..8].try_into().unwrap()) as u64,
                    file_id: if isz == 16 { u32::from_le_bytes(e[8..12].try_into().unwrap()) as u64 } else { u64::from_le_bytes(e[8..16].try_into().unwrap()) },
                    size: if isz == 16 { i32::from_le_bytes(e[12..16].try_into().unwrap()) as u32 } else { i32::from_le_bytes(e[16..20].try_into().unwrap()) as u32 },
                    name: m[..l].iter().map(|&c| c as char).collect() });
            }
            set_off = next;
        }
        Ok(Self { file: std::sync::Mutex::new(f), entries })
    }
    fn read(&self, e: &Ent) -> Result<Vec<Resource>, String> {
        if e.file_id == 16 || e.size > 400_000_000 { return Err(format!("skip id {:#x} size {}", e.file_id, e.size)); }
        let mut b = vec![0u8; e.size as usize];
        { let mut f = self.file.lock().unwrap(); f.seek(SeekFrom::Start(e.offset)).map_err(|x| x.to_string())?; f.read_exact(&mut b).map_err(|x| x.to_string())?; }
        read_datafile(&b)
    }
}

use std::io::Write;
use std::path::Path;
fn hexs(s:&str)->u64{u64::from_str_radix(s.trim_start_matches("0x"),16).unwrap()}
fn main(){
    let a: Vec<String> = std::env::args().skip(1).collect();
    match a[0].as_str() {
    // list <out.tsv> <tag=forgepath>...
    "list" => {
        let mut w = std::io::BufWriter::new(std::fs::File::create(&a[1]).unwrap());
        writeln!(w,"forge\tentry\tentry_name\tres_id\tclass\tres_name\tbody_len").unwrap();
        for fp in &a[2..] {
            let (tag,p)=fp.split_once('=').unwrap();
            let f=match Forge::open(Path::new(p)){Ok(f)=>f,Err(e)=>{eprintln!("open {tag}: {e}");continue}};
            for e in &f.entries { match f.read(e) {
                Ok(rs)=>for r in &rs { writeln!(w,"{tag}\t{}\t{}\t{:#x}\t{:#010x}\t{}\t{}",e.index,e.name,r.id,r.class,r.name,r.body.len()).unwrap(); },
                Err(x)=>{ writeln!(w,"{tag}\t{}\t{}\t{:#x}\tERR\t\t{}",e.index,e.name,e.file_id,x).unwrap(); } } }
            eprintln!("done {tag}");
        }
    }
    // dump <forgepath> <outdir> <res_id>...   (writes full body incl. 13-byte header)
    "dump" => {
        let f=Forge::open(Path::new(&a[1])).unwrap(); std::fs::create_dir_all(&a[2]).unwrap();
        let want:std::collections::HashSet<u64>=a[3..].iter().map(|s|hexs(s)).collect();
        for e in &f.entries { let Ok(rs)=f.read(e) else {continue};
            for r in &rs { if want.contains(&r.id) {
                let n=format!("{}/{:#x}_{:08x}_{}.bin",a[2],r.id,r.class,r.name.replace(|c:char|!c.is_ascii_alphanumeric()&&c!='_',"_"));
                std::fs::write(&n,&r.body).unwrap(); println!("{n} entry={}",e.name);} } }
    }
    // dumpentry <forgepath> <outdir> <entry_name>  (all resources of one datafile)
    "dumpentry" => {
        let f=Forge::open(Path::new(&a[1])).unwrap(); std::fs::create_dir_all(&a[2]).unwrap();
        for e in &f.entries { if e.name!=a[3] {continue}; let rs=f.read(e).unwrap();
            for (i,r) in rs.iter().enumerate() {
                let n=format!("{}/{:03}_{:#x}_{:08x}_{}.bin",a[2],i,r.id,r.class,r.name.replace(|c:char|!c.is_ascii_alphanumeric()&&c!='_',"_"));
                std::fs::write(&n,&r.body).unwrap(); println!("{n}");} }
    }
    // refs <out.tsv> <u64 id>... -- <tag=forgepath>...  : resources whose body contains any id (LE u64)
    "refs" => {
        let sep=a.iter().position(|s|s=="--").unwrap();
        let ids:Vec<u64>=a[2..sep].iter().map(|s|hexs(s)).collect();
        let mut w = std::io::BufWriter::new(std::fs::File::create(&a[1]).unwrap());
        for fp in &a[sep+1..] { let (tag,p)=fp.split_once('=').unwrap();
            let Ok(f)=Forge::open(Path::new(p)) else {continue};
            for e in &f.entries { let Ok(rs)=f.read(e) else {continue};
                for r in &rs { let d=&r.body; if d.len()<8 {continue};
                    for i in 0..=d.len()-8 { let v=u64::from_le_bytes(d[i..i+8].try_into().unwrap());
                        if v!=r.id && ids.contains(&v) { writeln!(w,"{v:#x}\t{tag}\t{}\t{:#x}\t{:#010x}\t{}\t@{:#x}",e.name,r.id,r.class,r.name,i).unwrap(); } } } }
            eprintln!("done {tag}"); }
    }
    // refs32 <out.tsv> <u32 hex>... -- <tag=forgepath>... : resources whose body contains any u32 (LE)
    "refs32" => {
        let sep=a.iter().position(|s|s=="--").unwrap();
        let ids:Vec<u32>=a[2..sep].iter().map(|s|hexs(s) as u32).collect();
        let mut w = std::io::BufWriter::new(std::fs::File::create(&a[1]).unwrap());
        for fp in &a[sep+1..] { let (tag,p)=fp.split_once('=').unwrap();
            let Ok(f)=Forge::open(Path::new(p)) else {continue};
            for e in &f.entries { let Ok(rs)=f.read(e) else {continue};
                for r in &rs { let d=&r.body; if d.len()<4 {continue};
                    for i in 0..=d.len()-4 { let v=u32::from_le_bytes(d[i..i+4].try_into().unwrap());
                        if ids.contains(&v) { writeln!(w,"{v:#x}\t{tag}\t{}\t{:#x}\t{:#010x}\t{}\t@{:#x}",e.name,r.id,r.class,r.name,i).unwrap(); } } } }
            eprintln!("done {tag}"); }
    }
    // entries <forgepath> <name substring>  : forge index entries (file id = the datafile id the loader asks for)
    "entries" => {
        let f=Forge::open(Path::new(&a[1])).unwrap();
        for e in &f.entries { if e.name.contains(&a[2]) { println!("{}\t{:#x}\t{}\t{}",e.index,e.file_id,e.size,e.name); } }
    }
    _ => eprintln!("modes: list dump dumpentry refs entries")
    }
}
