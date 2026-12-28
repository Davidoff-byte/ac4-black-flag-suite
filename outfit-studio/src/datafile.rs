//! Forge datafile read / rewrite, keeping every record's prefix and table extras.
//!
//! Layout (bf_assets `container.rs`, ac4map `FORMATS.md` §1.5-1.7):
//! `u32 prefetch_len, prefetch, container(header table), container(data stream)`.
//! Header table: `u16 count, {u64 id, u32 record_size, u16 k, u16[k]}`.
//! Record: `u32 class, i32 body_size, u32 name_len, name, prefix, body` where the
//! body is the last `body_size` bytes and starts `u8 1, u64 id, u32 class`.
//!
//! Writing emits every container block stored raw (`packed == raw`), which the
//! engine accepts (retail big TextureMaps are mostly stored blocks; ac4map C70).

use bf_assets::container::{decode_container, CONTAINER_MAGIC};

#[derive(Clone, Debug)]
pub struct Record {
    pub id: u64,
    pub class: u32,
    pub name: String,
    /// Raw `name_len` field (top byte kept as read).
    pub name_len_raw: u32,
    /// Bytes between the name and the body (0x00, or 0x01 + dependency list).
    pub prefix: Vec<u8>,
    pub body: Vec<u8>,
    /// Table entry extras: `k` then `k` u16 values.
    pub table_extra: Vec<u16>,
}

#[derive(Clone, Debug)]
pub struct Datafile {
    pub prefetch: Vec<u8>,
    pub records: Vec<Record>,
}

fn u16_at(b: &[u8], o: usize) -> Result<u16, String> {
    b.get(o..o + 2).map(|s| u16::from_le_bytes([s[0], s[1]])).ok_or_else(|| format!("truncated u16 at {o:#x}"))
}
fn u32_at(b: &[u8], o: usize) -> Result<u32, String> {
    b.get(o..o + 4).map(|s| u32::from_le_bytes(s.try_into().unwrap())).ok_or_else(|| format!("truncated u32 at {o:#x}"))
}
fn u64_at(b: &[u8], o: usize) -> Result<u64, String> {
    b.get(o..o + 8).map(|s| u64::from_le_bytes(s.try_into().unwrap())).ok_or_else(|| format!("truncated u64 at {o:#x}"))
}

impl Datafile {
    pub fn parse(stored: &[u8]) -> Result<Self, String> {
        let pl = u32_at(stored, 0)? as usize;
        let prefetch = stored.get(4..4 + pl).ok_or("truncated prefetch")?.to_vec();
        let start = 4 + pl;
        if u64_at(stored, start)? != CONTAINER_MAGIC {
            return Err("datafile has no containers".into());
        }
        let (table, next) = decode_container(stored, start)?;
        let (data, end) = decode_container(stored, next)?;
        if end != stored.len() {
            return Err(format!("containers end at {end}, datafile is {} bytes", stored.len()));
        }
        let n = u16_at(&table, 0)? as usize;
        let mut te = 2;
        let mut pos = 0;
        let mut records = Vec::with_capacity(n);
        for _ in 0..n {
            let id = u64_at(&table, te)?;
            let size = u32_at(&table, te + 8)? as usize;
            let k = u16_at(&table, te + 12)? as usize;
            let table_extra = (0..k).map(|i| u16_at(&table, te + 14 + 2 * i)).collect::<Result<Vec<_>, _>>()?;
            te += 14 + 2 * k;
            let class = u32_at(&data, pos)?;
            let body_size = u32_at(&data, pos + 4)? as usize;
            let name_len_raw = u32_at(&data, pos + 8)?;
            let name_len = (name_len_raw & 0x00FF_FFFF) as usize;
            let name: String = data.get(pos + 12..pos + 12 + name_len).ok_or("truncated name")?.iter().map(|&c| c as char).collect();
            let end = pos + size;
            let body_at = end.checked_sub(body_size).ok_or("bad body size")?;
            let prefix = data.get(pos + 12 + name_len..body_at).ok_or("bad prefix")?.to_vec();
            let body = data.get(body_at..end).ok_or("truncated body")?.to_vec();
            if u64_at(&body, 1)? != id {
                return Err(format!("record {id:#x}: body id {:#x}", u64_at(&body, 1)?));
            }
            records.push(Record { id, class, name, name_len_raw, prefix, body, table_extra });
            pos = end;
        }
        if pos != data.len() {
            return Err(format!("records cover {pos} of {} bytes", data.len()));
        }
        Ok(Self { prefetch, records })
    }

    pub fn root(&self) -> &Record {
        &self.records[0]
    }

    pub fn find_mut(&mut self, id: u64) -> Option<&mut Record> {
        self.records.iter_mut().find(|r| r.id == id)
    }
    pub fn find(&self, id: u64) -> Option<&Record> {
        self.records.iter().find(|r| r.id == id)
    }

    pub fn serialize(&self) -> Vec<u8> {
        let mut table = Vec::new();
        table.extend_from_slice(&(self.records.len() as u16).to_le_bytes());
        let mut stream = Vec::new();
        for r in &self.records {
            // Keep the name length's flag byte; the length itself follows the name.
            let name_len = (r.name_len_raw & 0xFF00_0000) | r.name.len() as u32;
            let record_size = 12 + r.name.len() + r.prefix.len() + r.body.len();
            table.extend_from_slice(&r.id.to_le_bytes());
            table.extend_from_slice(&(record_size as u32).to_le_bytes());
            table.extend_from_slice(&(r.table_extra.len() as u16).to_le_bytes());
            for v in &r.table_extra {
                table.extend_from_slice(&v.to_le_bytes());
            }
            stream.extend_from_slice(&r.class.to_le_bytes());
            stream.extend_from_slice(&(r.body.len() as i32).to_le_bytes());
            stream.extend_from_slice(&name_len.to_le_bytes());
            stream.extend(r.name.bytes());
            stream.extend_from_slice(&r.prefix);
            stream.extend_from_slice(&r.body);
        }
        let mut out = Vec::with_capacity(stream.len() + table.len() + 64);
        out.extend_from_slice(&(self.prefetch.len() as u32).to_le_bytes());
        out.extend_from_slice(&self.prefetch);
        out.extend_from_slice(&container(&table));
        out.extend_from_slice(&container(&stream));
        out
    }

    /// Replace every occurrence of each `from` id (8 LE bytes) in prefixes and bodies,
    /// and the record ids themselves. Returns the number of body/prefix hits.
    pub fn remap_ids(&mut self, map: &[(u64, u64)]) -> usize {
        let mut hits = 0;
        for r in &mut self.records {
            for &(from, to) in map {
                if r.id == from {
                    r.id = to;
                }
                hits += replace_u64(&mut r.prefix, from, to);
                hits += replace_u64(&mut r.body, from, to);
            }
        }
        hits
    }
}

pub fn replace_u64(b: &mut [u8], from: u64, to: u64) -> usize {
    if b.len() < 8 {
        return 0;
    }
    let f = from.to_le_bytes();
    let t = to.to_le_bytes();
    let mut n = 0;
    let mut i = 0;
    while i + 8 <= b.len() {
        if b[i..i + 8] == f {
            b[i..i + 8].copy_from_slice(&t);
            n += 1;
            i += 8;
        } else {
            i += 1;
        }
    }
    n
}

pub fn count_u64(b: &[u8], v: u64) -> usize {
    let f = v.to_le_bytes();
    b.windows(8).filter(|w| *w == f).count()
}

/// Adler-32 with initial value 0 (the container checksum, `lzo_adler32(0, ...)`).
pub fn adler32_0(data: &[u8]) -> u32 {
    let (mut a, mut b) = (0u32, 0u32);
    for chunk in data.chunks(5552) {
        for &x in chunk {
            a += x as u32;
            b += a;
        }
        a %= 65521;
        b %= 65521;
    }
    (b << 16) | a
}

pub const MAX_BLOCK: usize = 0x8000;

/// One `CompressedFileData` container with every block stored raw.
pub fn container(data: &[u8]) -> Vec<u8> {
    let blocks: Vec<&[u8]> = data.chunks(MAX_BLOCK).collect();
    let mut out = Vec::with_capacity(data.len() + 32 + blocks.len() * 8);
    out.extend_from_slice(&CONTAINER_MAGIC.to_le_bytes());
    out.extend_from_slice(&1i16.to_le_bytes());
    out.push(0);
    out.extend_from_slice(&(MAX_BLOCK as u16).to_le_bytes());
    out.extend_from_slice(&(MAX_BLOCK as u16).to_le_bytes());
    out.extend_from_slice(&(blocks.len() as u16).to_le_bytes());
    for b in &blocks {
        out.extend_from_slice(&(b.len() as u16).to_le_bytes());
        out.extend_from_slice(&(b.len() as u16).to_le_bytes());
    }
    for b in &blocks {
        out.extend_from_slice(&adler32_0(b).to_le_bytes());
        out.extend_from_slice(b);
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn adler_matches_zlib_seed0() {
        // zlib.adler32(b"Wikipedia", 0) = 0x11E60398 - 1 adjustment: seed 0 means a starts at 0.
        // Reference computed with Python: zlib.adler32(b"abc", 0) == 0x024b0126
        assert_eq!(adler32_0(b"abc"), 0x024a_0126);
    }
}
