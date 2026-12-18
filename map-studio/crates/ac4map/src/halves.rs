//! Plants and trees are two objects at one spot: a solid one that isn't drawn (`GEN_Palm_03`) and a drawn one that
//! isn't solid (`GEN_Palm_03_NG`). They share their world matrix, and the solid one names the drawn one, except for the
//! few whose halves are stored in different cells (Cozumel 19 of 408, Havana 11 of 386, `examples/pairs.rs`).
//! Cozumel: 712 of 713 solid-only objects have one, Havana 513 of 528 (`work/halves.py`).

use std::collections::HashMap;

use crate::datafile::{Datafile, Record};
use crate::entity::{self, ENTITY_CLASS};
use crate::hashes::crc32;
use crate::modmap::{is_scenery, MapEdits};

/// Closest and furthest a half may be from the other, in every number of the matrix.
const SAME: f32 = 0.01;

fn has(r: &Record, class: &str) -> bool {
    let h = crc32(class).to_le_bytes();
    r.body.windows(4).any(|w| w == h)
}

struct Half {
    cell: String,
    id: u64,
    m: [f32; 16],
}

/// Object -> (cell, id) of its other half, both ways round.
#[derive(Default)]
pub struct Halves {
    solid: Vec<Half>,
    drawn: HashMap<[i32; 3], Vec<Half>>,
    other: HashMap<u64, (String, u64)>,
}

impl Halves {
    pub fn add(&mut self, cell: &str, d: &Datafile) {
        for r in d.records.iter().filter(|r| r.class == ENTITY_CLASS && r.body.len() > 13) {
            let (scenery, visual) = (is_scenery(&r.body), has(r, "Visual"));
            if scenery == visual || scenery && (!has(r, "RigidBody") || has(r, "MultiMeshShape")) {
                continue;
            }
            let Ok(Some(t)) = entity::parse_transform(&r.body[13..]) else { continue };
            if t.is_identity() {
                continue;
            }
            let m = glam::Mat4::from_cols_array_2d(&t.matrix).to_cols_array();
            let h = Half { cell: cell.into(), id: r.id, m };
            if scenery { self.solid.push(h) } else { self.drawn.entry(spot(&m)).or_default().push(h) }
        }
    }

    pub fn join(mut self) -> Self {
        for s in &self.solid {
            let [x, y, z] = spot(&s.m);
            let near = (0..27).filter_map(|i| self.drawn.get(&[x + i % 3 - 1, y + i / 3 % 3 - 1, z + i / 9 - 1])).flatten();
            let Some(v) = near.into_iter().find(|v| v.m.iter().zip(&s.m).all(|(a, b)| (a - b).abs() < SAME)) else { continue };
            self.other.entry(s.id).or_insert((v.cell.clone(), v.id));
            self.other.entry(v.id).or_insert((s.cell.clone(), s.id));
        }
        self
    }

    pub fn of(&self, id: u64) -> Option<&(String, u64)> {
        self.other.get(&id)
    }

    /// All places of a map.
    pub fn read(forge: &std::path::Path, entries: &[crate::layout::EntryRecord]) -> Result<Self, String> {
        let mut h = Halves::default();
        for e in entries.iter().filter(|e| e.info.type_hash == crate::modmap::GRID_CELL_DATA_BLOCK) {
            h.add(&e.info.name, &Datafile::parse(&crate::query::read_entry_bytes(forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)?);
        }
        Ok(h.join())
    }

    /// The edits with everything done to one half also done to the other. `lent`: the halves of other maps.
    pub fn complete(&self, e: &MapEdits, lent: &std::collections::BTreeMap<String, Halves>) -> MapEdits {
        let mut out = e.clone();
        let half = |s: &str| crate::edit::parse_hex_id(s).and_then(|id| self.of(id)).map(|(c, i)| (c.clone(), crate::edit::hex_id(*i)));
        let touched: Vec<&String> = e.moves.iter().map(|m| &m.resource_id).chain(e.hides.iter().map(|h| &h.resource_id)).collect();
        for m in &e.moves {
            if let Some((datafile, resource_id)) = half(&m.resource_id).filter(|h| !touched.contains(&&h.1)) {
                out.moves.push(crate::modmap::MapMove { datafile, resource_id, ..m.clone() });
            }
        }
        for h in &e.hides {
            if let Some((datafile, resource_id)) = half(&h.resource_id).filter(|h| !touched.contains(&&h.1)) {
                out.hides.push(crate::modmap::Hide { datafile, resource_id });
            }
        }
        for a in &e.adds {
            let there = match &a.from {
                Some(m) => crate::edit::parse_hex_id(&a.source_id).and_then(|id| lent.get(m)?.of(id)).map(|(c, i)| (c.clone(), crate::edit::hex_id(*i))),
                None => half(&a.source_id),
            };
            if let Some((datafile, source_id)) = there {
                let into = Some(a.into.clone().unwrap_or(a.datafile.clone()));
                out.adds.push(crate::modmap::Add { datafile, source_id, into, ..a.clone() });
            }
        }
        out
    }
}

fn spot(m: &[f32; 16]) -> [i32; 3] {
    std::array::from_fn(|i| m[12 + i].round() as i32)
}
