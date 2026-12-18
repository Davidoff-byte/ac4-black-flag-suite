//! The game's text files (`LocalizationPackage`) and a content pack part that adds lines of our own.
//!
//! Layout as the game reads it (`0x46BC30`), all big-endian: u16 codes that take one byte, u16 entries, the entries
//! (u16 a, u16 b: `b` = 0 is the character `a`, else the text of entry `b`, then of entry `a`), u16 blocks, the blocks
//! (u32 first text number, u32 offset of its bytes, u32 offset of its index). An index: u16 more texts, u16 end of the
//! first one, then for each further text u16 number above the first, u16 end. A byte code `c` is entry `c + 1`.
//! The game asks every loaded package in turn (`0x6B1270`), so new numbers add to the retail ones.

use std::collections::{BTreeMap, BTreeSet};
use std::path::Path;

use crate::datafile::{replace_u64, Datafile};
use crate::forgeout::OutEntry;
use crate::{ids, quest};

pub const PACKAGE: u32 = 0x6E3C_9C6F;
/// Freedom Cry's addon with its text files, and its English one.
const TEXT_ADDON: u64 = 0x9_BD31_90AE;
const ENGLISH: u64 = 0x10_35A4_68A4;
/// In a package body: where the size of the text data stands; the data follows to the end.
const SIZE_AT: usize = 0x25;

fn be16(b: &[u8], o: usize) -> Option<usize> {
    Some(u16::from_be_bytes(b.get(o..o + 2)?.try_into().ok()?) as usize)
}
fn be32(b: &[u8], o: usize) -> Option<usize> {
    Some(u32::from_be_bytes(b.get(o..o + 4)?.try_into().ok()?) as usize)
}

/// One text of the data part of a package, read the way the game does.
pub fn lookup(b: &[u8], id: u32) -> Option<String> {
    let single = be16(b, 0)?;
    let at = 4 + 4 * be16(b, 2)?;
    let block = (0..be16(b, at)?).map(|i| at + 2 + 12 * i).take_while(|&o| be32(b, o).is_some_and(|f| f <= id as usize)).last()?;
    let (first, text, index) = (be32(b, block)?, be32(b, block + 4)?, be32(b, block + 8)?);
    let d = id as usize - first;
    let (from, to) = if d == 0 {
        (0, be16(b, index + 2)?)
    } else {
        let k = (0..be16(b, index)?).find(|k| be16(b, index + 4 + 4 * k) == Some(d))?;
        (be16(b, index + 2 + 4 * k)?, be16(b, index + 6 + 4 * k)?)
    };
    let mut p = text + from;
    let mut out: Vec<u16> = Vec::new();
    while p < text + to {
        let mut c = *b.get(p)? as usize;
        p += 1;
        if c >= single {
            if c == 255 {
                c = be16(b, p)?;
                p += 2;
            } else {
                c = *b.get(p)? as usize + (c << 8) - 255 * single;
                p += 1;
            }
        }
        let mut todo = vec![c + 1];
        while let Some(e) = todo.pop() {
            let (x, y) = (be16(b, 4 + 4 * e)?, be16(b, 6 + 4 * e)?);
            if y == 0 {
                out.push(x as u16);
            } else {
                todo.extend([x, y]);
            }
            if todo.len() > 256 || out.len() > 65536 {
                return None;
            }
        }
    }
    String::from_utf16(&out).ok()
}

/// The data part of a package with these texts.
pub fn encode(texts: &BTreeMap<u32, String>) -> Result<Vec<u8>, String> {
    let (&first, _) = texts.first_key_value().ok_or("no texts")?;
    let letters: BTreeSet<u16> = texts.values().flat_map(|t| t.encode_utf16()).collect();
    if letters.len() > 250 || letters.contains(&0) {
        return Err("too many different letters".into());
    }
    let mut b = Vec::new();
    b.extend(254u16.to_be_bytes());
    b.extend((letters.len() as u16 + 1).to_be_bytes());
    b.extend([0; 4]);
    for l in &letters {
        b.extend(l.to_be_bytes());
        b.extend([0; 2]);
    }
    b.extend(1u16.to_be_bytes());
    let (mut bytes, mut index) = (Vec::new(), Vec::new());
    index.extend((texts.len() as u16 - 1).to_be_bytes());
    for (id, t) in texts {
        if id - first > 0xFFFF {
            return Err("text numbers too far apart".into());
        }
        if *id != first {
            index.extend(((id - first) as u16).to_be_bytes());
        }
        bytes.extend(t.encode_utf16().map(|u| letters.iter().position(|l| *l == u).unwrap() as u8));
        index.extend(u16::try_from(bytes.len()).map_err(|_| "too much text for one map")?.to_be_bytes());
    }
    let at = b.len() + 12;
    b.extend(first.to_be_bytes());
    b.extend((at as u32).to_be_bytes());
    b.extend(((at + bytes.len() + bytes.len() % 2) as u32).to_be_bytes());
    b.extend(&bytes);
    if bytes.len() % 2 == 1 {
        b.push(0);
    }
    b.extend(index);
    Ok(b)
}

/// The data part of a package body.
pub fn data(body: &[u8]) -> Option<&[u8]> {
    let n = u32::from_le_bytes(body.get(SIZE_AT..SIZE_AT + 4)?.try_into().ok()?) as usize;
    (body.len() == SIZE_AT + 4 + n).then(|| &body[SIZE_AT + 4..])
}

/// The number of a map's `n`th text: far above the game's own (the largest one in its code is below 0x1400000).
pub fn number(tag: u16, n: u16) -> u32 {
    0x2000_0000 | (tag as u32) << 12 | n as u32 & 0xFFF
}

/// The text file, the addon that lists it for every language, and the content pack part.
pub fn pack(game: &Path, tag: u16, name: &str, texts: &BTreeMap<u32, String>) -> Result<(Vec<OutEntry>, (u64, u64, u64)), String> {
    let dlc = quest::dlc_forge(game)?;
    let own = |n: u64| ids::base(ids::Space::Quests, tag) | n;
    let (file, addon, slot) = (own(0xE001), own(0xE002), own(0xE003));
    let (class, raw) = quest::read(&dlc, ENGLISH)?;
    let mut d = Datafile::parse(&raw)?;
    d.records.truncate(1);
    let r = &mut d.records[0];
    if class != PACKAGE || data(&r.body).is_none() || replace_u64(&mut r.body, ENGLISH, file) != 1 {
        return Err("Freedom Cry's text file is not what I know".into());
    }
    let new = encode(texts)?;
    r.body.truncate(SIZE_AT);
    r.body.extend((new.len() as u32).to_le_bytes());
    r.body.extend(new);
    (r.id, r.name) = (file, format!("{name} - Text"));
    let mut out = vec![OutEntry { file_id: file, type_hash: class, name: r.name.clone(), stored: d.serialize() }];
    let (class, raw) = quest::read(&dlc, TEXT_ADDON)?;
    let mut d = Datafile::parse(&raw)?;
    d.records.truncate(1);
    let r = &mut d.records[0];
    if replace_u64(&mut r.body, TEXT_ADDON, addon) != 1 {
        return Err("Freedom Cry's text list is not what I know".into());
    }
    // Its files are numbered on from the English one, for each language the texts, the subtitles and the manual.
    let mut n = 0;
    for o in 0..r.body.len() - 7 {
        let v = u64::from_le_bytes(r.body[o..o + 8].try_into().unwrap());
        if (ENGLISH..ENGLISH + 0x100).contains(&v) {
            r.body[o..o + 8].copy_from_slice(&file.to_le_bytes());
            n += 1;
        }
    }
    if n < 22 {
        return Err("Freedom Cry's text list is not what I know".into());
    }
    (r.id, r.name) = (addon, format!("{name} - Localization"));
    out.push(OutEntry { file_id: addon, type_hash: class, name: r.name.clone(), stored: d.serialize() });
    Ok((out, (TEXT_ADDON, slot, addon)))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn what_is_written_is_read_back() {
        let t: BTreeMap<u32, String> = [(number(0xADCC, 1), "Travel to My Island?"), (number(0xADCC, 2), "L'île"), (number(0xADCC, 9), "é"), (number(0xADCC, 0xFFF), "x")].map(|(i, s)| (i, s.to_string())).into();
        let b = encode(&t).unwrap();
        for (i, s) in &t {
            assert_eq!(lookup(&b, *i).as_ref(), Some(s));
        }
        for no in [0, 547_232, number(0xADCC, 0), number(0xADCC, 3), number(0xADCD, 1)] {
            assert_eq!(lookup(&b, no), None);
        }
    }
}
