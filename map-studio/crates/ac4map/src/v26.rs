//! Forge-v26 (`multi/*.forge`) datafile payload reader (READ-ONLY support).
//!
//! v26 datafile layout (verified on all 27,107 v26 entries in T-011, and all 5,378 AC3MP entries
//! in U-001):
//!
//! ```text
//! entry region   u8 "FILEDATA", name @+8 (128 B slot), root class hash @+0x1B4
//! +0x1BC         container 1 (header table): u16 record count @+0 (then per-record table)
//! next           container 2 (data stream): records back to back
//! record         u32 class, i32 body_size, u32 name_len_flags, name[name_len],
//!                prefix (0x00 | 0x01 + u32 n + n*12 bytes), body[body_size]
//! body           u8 1, u32 id, u32 class, object data      (9-byte header; ids are 32-bit)
//! references     u8 tag, u8 global, u32 id                  (6 bytes, inside object data)
//! ```
//!
//! Containers are byte-identical to v27 (`bf_assets::container::decode_container`).
//!
//! The returned [`Resource`]s are normalised to the v27-style 13-byte body header
//! (`u8 1, u64 id, u32 class, object data`), so [`Resource::data`] yields exactly the v26 object
//! data (e.g. an Entity's object data starts directly with its 16-float `GlobalMatrix` at v26
//! body offset 9; U-001 §4.6). Nothing here writes: forge-v26 writing is not supported.

use crate::bf_assets::container::{decode_container, Resource, CONTAINER_MAGIC};
use crate::layout::V26_FILEDATA_HEADER;

fn u16_at(b: &[u8], o: usize) -> Result<u16, String> {
    b.get(o..o + 2)
        .map(|s| u16::from_le_bytes([s[0], s[1]]))
        .ok_or_else(|| format!("truncated u16 at {o:#x}"))
}

fn u32_at(b: &[u8], o: usize) -> Result<u32, String> {
    b.get(o..o + 4)
        .map(|s| u32::from_le_bytes(s.try_into().unwrap()))
        .ok_or_else(|| format!("truncated u32 at {o:#x}"))
}

fn u64_at(b: &[u8], o: usize) -> Result<u64, String> {
    b.get(o..o + 8)
        .map(|s| u64::from_le_bytes(s.try_into().unwrap()))
        .ok_or_else(|| format!("truncated u64 at {o:#x}"))
}

/// Does this stored entry begin with the v26 `FILEDATA` header?
pub fn is_v26_datafile(stored: &[u8]) -> bool {
    stored.len() >= 8 && &stored[..8] == b"FILEDATA"
}

/// Decode a v26 datafile region (`FILEDATA` header + two containers) into resources.
///
/// `stored` must be the full entry region (`index size + 0x1B8` bytes). GlobalMetaFile-like
/// payloads without containers return an empty list, matching the v27 reader's behaviour.
pub fn read_datafile_v26(stored: &[u8]) -> Result<Vec<Resource>, String> {
    if !is_v26_datafile(stored) {
        return Err("no FILEDATA header".into());
    }
    let start = V26_FILEDATA_HEADER as usize;
    if stored.len() < start + 17 || u64_at(stored, start).ok() != Some(CONTAINER_MAGIC) {
        // e.g. GlobalMetaFile: `FILEDATA` + name, no containers (T-011).
        return Ok(Vec::new());
    }
    let (table, next) = decode_container(stored, start)?;
    let (data, end) = decode_container(stored, next)?;
    if end != stored.len() {
        return Err(format!(
            "data container ends at {end}, region is {} bytes",
            stored.len()
        ));
    }
    if table.len() < 2 {
        return Err("header table shorter than 2 bytes".into());
    }
    let count = u16_at(&table, 0)? as usize;
    let mut out = Vec::with_capacity(count);
    let mut pos = 0usize;
    for i in 0..count {
        let class = u32_at(&data, pos)?;
        let body_size_i = u32_at(&data, pos + 4)? as i32;
        if body_size_i < 0 {
            return Err(format!("record {i}: negative body_size {body_size_i}"));
        }
        let body_size = body_size_i as usize;
        let nl_raw = u32_at(&data, pos + 8)?;
        let enc = (nl_raw >> 24) != 0;
        let nlen = (nl_raw & 0x00FF_FFFF) as usize;
        pos += 12;
        let name_len = if enc {
            if nlen == 0 {
                0
            } else {
                (nlen + 15) & !15
            }
        } else {
            nlen
        };
        let name_slice = data
            .get(pos..pos + name_len)
            .ok_or_else(|| format!("record {i}: truncated name at {pos:#x}"))?;
        let name: String = if enc {
            String::new()
        } else {
            name_slice.iter().map(|&c| c as char).collect()
        };
        pos += name_len;
        let p0 = *data
            .get(pos)
            .ok_or_else(|| format!("record {i}: missing prefix at {pos:#x}"))?;
        let plen = if p0 == 0 {
            1usize
        } else if p0 == 1 {
            let n = u32_at(&data, pos + 4)? as usize;
            8usize
                .checked_add(12usize.checked_mul(n).ok_or("prefix overflow")?)
                .ok_or("prefix overflow")?
        } else {
            return Err(format!("record {i}: prefix tag {p0} at {pos:#x}"));
        };
        pos = pos.checked_add(plen).ok_or("pos overflow")?;
        let body_end = pos.checked_add(body_size).ok_or("pos overflow")?;
        if body_end > data.len() {
            return Err(format!("record {i}: body {body_size} exceeds data at {pos:#x}"));
        }
        let body = &data[pos..body_end];
        if body.len() < 9 || body[0] != 1 {
            return Err(format!("record {i}: bad 9-byte body header"));
        }
        let bid = u32_at(body, 1)?;
        let bcls = u32_at(body, 5)?;
        if bcls != class {
            return Err(format!(
                "record {i}: body class {bcls:#010x} != record class {class:#010x}"
            ));
        }
        // Normalise to the v27-style 13-byte body header so `Resource::data()` returns the v26
        // object data unchanged.
        let mut norm = Vec::with_capacity(body.len() + 4);
        norm.push(1u8);
        norm.extend_from_slice(&(bid as u64).to_le_bytes());
        norm.extend_from_slice(&class.to_le_bytes());
        norm.extend_from_slice(&body[9..]);
        out.push(Resource {
            id: bid as u64,
            class,
            name,
            body: norm,
        });
        pos += body_size;
    }
    if pos != data.len() {
        return Err(format!("records cover {pos} of {} data bytes", data.len()));
    }
    Ok(out)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::adler::adler32;

    /// One raw (uncompressed) container: header, one block table entry (raw == packed), block.
    fn container(payload: &[u8]) -> Vec<u8> {
        let mut c = Vec::new();
        c.extend_from_slice(&CONTAINER_MAGIC.to_le_bytes());
        c.extend_from_slice(&1i16.to_le_bytes()); // version
        c.push(0); // algorithm
        c.extend_from_slice(&0x8000u16.to_le_bytes()); // max raw
        c.extend_from_slice(&0x8000u16.to_le_bytes()); // max packed
        c.extend_from_slice(&1u16.to_le_bytes()); // one block
        c.extend_from_slice(&(payload.len() as u16).to_le_bytes());
        c.extend_from_slice(&(payload.len() as u16).to_le_bytes());
        c.extend_from_slice(&adler32(payload).to_le_bytes());
        c.extend_from_slice(payload);
        c
    }

    /// Synthetic v26 datafile: one Entity-like record with a 32-bit id and a 9-byte body header
    /// whose object data starts with a 16-float identity matrix with translation (10, 20, 30).
    fn synthetic_v26(entity_name: &str, entity_id: u32) -> Vec<u8> {
        let class: u32 = 0x0984_415E;
        let mut body = Vec::new();
        body.push(1u8);
        body.extend_from_slice(&entity_id.to_le_bytes());
        body.extend_from_slice(&class.to_le_bytes());
        for v in [
            1f32, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 10.0, 20.0, 30.0, 1.0,
        ] {
            body.extend_from_slice(&v.to_le_bytes());
        }
        let mut rec = Vec::new();
        rec.extend_from_slice(&class.to_le_bytes());
        rec.extend_from_slice(&(body.len() as i32).to_le_bytes());
        rec.extend_from_slice(&(entity_name.len() as u32).to_le_bytes());
        rec.extend_from_slice(entity_name.as_bytes());
        rec.push(0u8); // prefix: none
        rec.extend_from_slice(&body);

        let mut table = Vec::new();
        table.extend_from_slice(&1u16.to_le_bytes()); // record count

        let mut out = vec![0u8; V26_FILEDATA_HEADER as usize];
        out[..8].copy_from_slice(b"FILEDATA");
        out[8..8 + entity_name.len()].copy_from_slice(entity_name.as_bytes());
        out[0x1B4..0x1B8].copy_from_slice(&class.to_le_bytes());
        out.extend_from_slice(&container(&table));
        out.extend_from_slice(&container(&rec));
        out
    }

    #[test]
    fn reads_a_synthetic_v26_record_with_32bit_id_and_9byte_body_header() {
        let stored = synthetic_v26("AC3MP_TestEntity", 0xD67C_BEEF);
        let res = read_datafile_v26(&stored).expect("must parse");
        assert_eq!(res.len(), 1);
        assert_eq!(res[0].id, 0xD67C_BEEF);
        assert_eq!(res[0].class, 0x0984_415E);
        assert_eq!(res[0].name, "AC3MP_TestEntity");
        // Resource::data() skips the 13-byte normalised header and yields the v26 object data,
        // which begins directly with the 16-float matrix.
        let d = res[0].data();
        assert_eq!(d.len(), 64);
        let f = |i: usize| f32::from_le_bytes(d[i * 4..i * 4 + 4].try_into().unwrap());
        assert_eq!([f(12), f(13), f(14), f(15)], [10.0, 20.0, 30.0, 1.0]);
        // Normalised body header: 1, u64 id, u32 class.
        assert_eq!(res[0].body[0], 1);
        assert_eq!(&res[0].body[1..9], &(0xD67C_BEEFu64).to_le_bytes());
        assert_eq!(&res[0].body[9..13], &0x0984_415Eu32.to_le_bytes());
    }

    #[test]
    fn reads_v26_prefix_01_form_and_rejects_bad_magic() {
        // Build a record with the `01 + u32 n + n*12` prefix form (n = 1) and an empty-ish body.
        let class: u32 = 0x1234_5678;
        let mut body = Vec::new();
        body.push(1u8);
        body.extend_from_slice(&7u32.to_le_bytes());
        body.extend_from_slice(&class.to_le_bytes());
        let mut rec = Vec::new();
        rec.extend_from_slice(&class.to_le_bytes());
        rec.extend_from_slice(&(body.len() as i32).to_le_bytes());
        rec.extend_from_slice(&0u32.to_le_bytes()); // empty name
        rec.push(1u8); // prefix form 0x01
        rec.extend_from_slice(&[0u8; 3]);
        rec.extend_from_slice(&1u32.to_le_bytes()); // n = 1
        rec.extend_from_slice(&[0u8; 12]); // one 12-byte entry
        rec.extend_from_slice(&body);
        let mut out = vec![0u8; V26_FILEDATA_HEADER as usize];
        out[..8].copy_from_slice(b"FILEDATA");
        out.extend_from_slice(&container(&1u16.to_le_bytes()));
        out.extend_from_slice(&container(&rec));
        let res = read_datafile_v26(&out).expect("must parse prefix 01");
        assert_eq!(res.len(), 1);
        assert_eq!(res[0].id, 7);
        assert_eq!(res[0].name, "");
        assert_eq!(res[0].data().len(), 0);

        // A payload without FILEDATA is not a v26 datafile.
        assert!(read_datafile_v26(b"not a datafile").is_err());
        // FILEDATA without containers (GlobalMetaFile-like) yields no resources.
        let mut gm = vec![0u8; V26_FILEDATA_HEADER as usize];
        gm[..8].copy_from_slice(b"FILEDATA");
        gm.extend_from_slice(&[0u8; 220]); // region = 0x1B8 + 0x1BC bytes, no container magic
        assert!(read_datafile_v26(&gm).unwrap().is_empty());
    }
}
