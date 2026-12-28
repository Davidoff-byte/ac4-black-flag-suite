//! One map (forge) for the page: its places, props, meshes and textures.

use std::collections::{BTreeMap, HashMap};
use std::path::{Path, PathBuf};

use ac4map::bf_assets::entity::{decode_entity, mirror_matrix, Library};
use ac4map::bf_assets::mesh::{near_mesh_id, Mesh, LOD_SELECTOR, MESH};
use ac4map::bf_assets::scene::{self, PlacementSource};
use ac4map::bf_assets::{texture, Install};
use ac4map::datafile::Datafile;
use ac4map::edit::hex_id;
use ac4map::entity::{self, ENTITY_CLASS};
use ac4map::halves::Halves;
use ac4map::layout::EntryRecord;
use ac4map::modmap::{build_tags, can_place, copy_problem, decor_problem, files_of, is_scenery, life_kind, life_problem, route_points, stand_points, SHIP_MODELS, GRID_CELL_DATA_BLOCK};
use ac4map::newmap::{self, Land};
use ac4map::{ground, paint};
use ac4map::terrain::{tile, TERRAIN_CHUNK_MESH};
use ac4map::{query, quest};
use serde::Serialize;

/// Maps offered: forge suffix, title, cells per grid row and cell size in metres. Cell number =
/// row * width + column, the origin in the middle (`examples/gridrule.rs`: 91 / 89 / 91 % of objects;
/// the rest straddle a border).
pub const MAPS: &[(&str, &str, u32, f32)] = &[("Havana", "Havana", 32, 32.0), ("Kingston", "Kingston", 32, 32.0), ("CaribbeanSea", "Caribbean Sea", 128, 128.0), ("Cozumel", "Cozumel", 16, 32.0)];
/// The class of a map's main record.
const WORLD: u32 = 0xFBB6_3E47;
/// Forges that hold what the maps share.
const SHARED: &[&str] = &["DataPC", "DataPC_extra", "DataPC_extra_chr"];

#[derive(Serialize, Clone)]
pub struct Cell {
    name: String,
    /// Middle of its objects, and how many there are.
    x: f32,
    y: f32,
    n: usize,
}

#[derive(Serialize, Clone)]
pub struct Prop {
    pub name: String,
    cell: String,
    id: String,
    /// How often the game uses it on this map.
    n: usize,
    /// Can only be copied inside its own cell.
    own: bool,
    /// "prop", or what it brings to life (`life_kind`), or "loot".
    kind: &'static str,
    /// The ship model the copy launches, when it isn't the original's (`modmap::SHIP_MODELS`).
    #[serde(skip_serializing_if = "Option::is_none")]
    ship: Option<&'static str>,
    /// The other map it comes from (`guests`).
    #[serde(skip_serializing_if = "Option::is_none")]
    from: Option<String>,
    /// It asks for files only its own map has.
    #[serde(skip)]
    tied: bool,
}

/// Maps a map of the user's own can borrow from: everything that stands there, guards and animals. Its world keeps the
/// same Spanish and British soldiers loaded, and the build brings the animals (docs/evidence/life-on-own-maps-2026-12-16.md).
pub const LENDERS: &[&str] = &["Havana", "Kingston", "Nassau", "CaribbeanSea", "Hideout", "Principe"];
/// Of these only objects are offered: who walks there needs characters the build doesn't bring along.
const ONLY_PROPS: &[&str] = &["Nassau", "CaribbeanSea", "Hideout", "Principe"];

fn kind_of(r: &ac4map::datafile::Record) -> &'static str {
    life_kind(r).unwrap_or(if r.name.contains("TreasureChest") { "loot" } else if ac4map::travel::is_boat(&r.name) { "boat" } else { "prop" })
}

fn has_visual(r: &ac4map::datafile::Record) -> bool {
    let h = ac4map::hashes::crc32("Visual").to_le_bytes();
    r.body.windows(4).any(|w| w == h)
}

fn problem_of(d: &Datafile, r: &ac4map::datafile::Record, halves: &Halves) -> (Option<&'static str>, bool) {
    let (p, own) = if life_kind(r).is_some() { life_problem(d, r) } else if halves.of(r.id).is_some() && !is_scenery(&r.body) { decor_problem(d, r) } else { copy_problem(d, r) };
    (p.or_else(|| (!can_place(r)).then_some("can't be moved yet")), own)
}

/// Ships live in "long range" places: 16 a row, 1024 m each on the Caribbean Sea
/// (`examples/longrange.rs`: 12,270 of 13,257 objects).
#[derive(Serialize, Default)]
pub struct Ships {
    cells: Vec<String>,
    items: Vec<Placed>,
}

#[derive(Serialize)]
pub struct Placed {
    cell: String,
    item: Item,
}

#[derive(Serialize)]
pub struct Part {
    mesh: String,
    /// Relative to the object.
    m: [f32; 16],
    mats: Vec<String>,
}

#[derive(Serialize)]
pub struct Item {
    id: String,
    name: String,
    m: [f32; 16],
    /// Can be moved / copied.
    edit: bool,
    copy: bool,
    own: bool,
    kind: &'static str,
    /// Where a guard walks, relative to the object.
    route: Vec<[f32; 3]>,
    /// Where each person of a group stands, relative to the object.
    stands: Vec<[f32; 3]>,
    parts: Vec<Part>,
}

/// The model's own materials, for an object that doesn't bring others.
fn mesh_mats(m: &Mesh) -> Vec<String> {
    m.submeshes.iter().map(|s| hex_id(s.material)).collect()
}

/// A spawner as the page shows it: a pin, and where it walks or sails.
fn life_item(d: &Datafile, r: &ac4map::datafile::Record) -> Option<Item> {
    let t = entity::parse_transform(r.body.get(13..)?).ok().flatten()?;
    if t.is_identity() {
        return None;
    }
    let (problem, own) = life_problem(d, r);
    let m = glam::Mat4::from_cols_array_2d(&t.matrix).to_cols_array();
    let inv = glam::Mat4::from_cols_array(&m).inverse();
    let route = route_points(d, r).into_iter().map(|p| inv.transform_point3(p.into()).to_array()).collect();
    Some(Item { id: hex_id(r.id), name: r.name.clone(), m, edit: problem.is_none(), copy: problem.is_none(), own, kind: kind_of(r), route, stands: if life_kind(r) == Some("people") { stand_points(r) } else { vec![] }, parts: vec![] })
}

/// What a quest item can look like on this map, and the pickup of the game it is cut from.
#[derive(Serialize, Default, Clone)]
pub struct Quests {
    cell: String,
    id: String,
    looks: Vec<Look>,
    /// The messages the game can show on pickup.
    words: Vec<&'static str>,
}

#[derive(Serialize, Clone)]
pub struct Look {
    id: String,
    name: &'static str,
}

pub struct World {
    forge: PathBuf,
    entries: Vec<EntryRecord>,
    install: &'static Install,
    lib: Library<'static>,
    /// Maps opened only for the ground textures they lend.
    lenders: HashMap<&'static str, Library<'static>>,
    cells: Vec<Cell>,
    props: Vec<Prop>,
    ships: Ships,
    quests: Quests,
    halves: Halves,
    png: HashMap<u64, Vec<u8>>,
}

impl World {
    pub fn open(game: &Path, map: &str) -> Result<Self, String> {
        let name = format!("DataPC_{map}");
        let forge = game.join(format!("{name}.forge"));
        let mut names = vec![name.as_str()];
        names.extend(SHARED);
        // Lives as long as the app: one per map, at most three.
        let install: &'static Install = Box::leak(Box::new(Install::open(game, &names)?));
        let entries = query::load_entries(&forge).map_err(|e| e.to_string())?.entries;
        let mut w = World { forge, entries, install, lib: Library::new(install), lenders: HashMap::new(), cells: vec![], props: vec![], ships: Ships::default(), quests: Quests::default(), halves: Halves::default(), png: HashMap::new() };
        // Shared textures and materials are not files of their own: they sit inside the startup file, the
        // map's "_Fakes" file and its root cell (the highest-numbered one, which covers the whole map).
        let root = MAPS.iter().find(|m| m.0 == map).map(|m| format!("Cell{:05}_DataBlock", (4 * m.2 * m.2 - 1) / 3 - 1)).unwrap_or_default();
        let mut shared = vec!["Game Bootstrap Settings".to_string(), root];
        shared.extend(w.entries.iter().filter(|e| e.info.name.ends_with("_Fakes")).map(|e| e.info.name.clone()));
        for n in shared {
            if let Err(e) = w.lib.load_datafile_by_name(&n) {
                eprintln!("{n}: {e}"); // some textures will show grey
            }
        }
        w.index()?;
        Ok(w)
    }

    fn datafile(&self, name: &str) -> Result<Datafile, String> {
        let e = self.entries.iter().find(|e| e.info.name == name && e.info.type_hash == GRID_CELL_DATA_BLOCK).ok_or_else(|| format!("no place {name}"))?;
        Datafile::parse(&query::read_entry_bytes(&self.forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)
    }

    fn index(&mut self) -> Result<(), String> {
        let mut props: BTreeMap<String, Prop> = BTreeMap::new();
        let mut halves = Halves::default();
        for e in self.entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK) {
            halves.add(&e.info.name, &Datafile::parse(&query::read_entry_bytes(&self.forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)?);
        }
        self.halves = halves.join();
        for e in self.entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK && e.info.name.starts_with("Cell") && !e.info.name.contains("LongRange")) {
            let d = Datafile::parse(&query::read_entry_bytes(&self.forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)?;
            let (mut xs, mut ys) = (vec![], vec![]);
            for r in d.records.iter().filter(|r| r.class == ENTITY_CLASS && r.body.len() > 13) {
                if self.quests.id.is_empty() && life_kind(r) == Some("pickup") && life_problem(&d, r) == (None, false) && quest::fit_pickup(&mut r.body.clone(), 1, &[], 0).is_ok() {
                    (self.quests.cell, self.quests.id) = (e.info.name.clone(), hex_id(r.id));
                }
                let Ok(Some(t)) = entity::parse_transform(&r.body[13..]) else { continue };
                if t.is_identity() {
                    continue;
                }
                xs.push(t.translation()[0]);
                ys.push(t.translation()[1]);
                // A plant is offered once, as the half that can be seen; the build brings the solid one.
                // Walls and zones nobody sees aren't offered.
                if is_scenery(&r.body) && !has_visual(r) {
                    continue;
                }
                if let (None, own) = problem_of(&d, r, &self.halves) {
                    let fam = r.name.trim_end_matches(|c: char| c.is_ascii_digit()).trim_end_matches('_').to_string();
                    // Objects of one mission may need that mission running.
                    let mission = life_kind(r).is_some() && ["SQ", "AVT", "ASC"].iter().any(|p| fam.starts_with(p));
                    let ground = fam.ends_with("_Chunk");
                    let fixed = ground || life_kind(r).is_some() && own || kind_of(r) == "loot" && !fam.ends_with("TreasureChest_01A");
                    if fam.is_empty() || mission || fixed {
                        continue;
                    }
                    let p = props.entry(fam.clone()).or_insert_with(|| Prop { name: fam, cell: e.info.name.clone(), id: hex_id(r.id), n: 0, own, kind: kind_of(r), ship: None, from: None, tied: false });
                    p.n += 1;
                    if matches!(p.kind, "guard" | "animal") && files_of(&d, r).map_or(true, |f| !f.is_empty()) {
                        p.tied = true;
                    }
                    // Prefer an example that can go anywhere.
                    if p.own && !own {
                        (p.cell, p.id, p.own) = (e.info.name.clone(), hex_id(r.id), false);
                    }
                }
            }
            if xs.is_empty() {
                continue;
            }
            let mid = |v: &mut Vec<f32>| { v.sort_by(f32::total_cmp); v[v.len() / 2] };
            self.cells.push(Cell { name: e.info.name.clone(), n: xs.len(), x: mid(&mut xs), y: mid(&mut ys) });
        }
        // The ship models this world keeps ready. Any other may or may not be there, so it isn't offered.
        let mut ready = std::collections::HashSet::new();
        for e in self.entries.iter().filter(|e| e.info.type_hash == WORLD) {
            let d = Datafile::parse(&query::read_entry_bytes(&self.forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)?;
            ready.extend(build_tags(&d.records[0].body).into_iter().map(|t| t.1));
        }
        let mut seen = std::collections::HashSet::new();
        for e in self.entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK && e.info.name.contains("_LongRange_")) {
            let d = Datafile::parse(&query::read_entry_bytes(&self.forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)?;
            self.ships.cells.push(e.info.name.clone());
            for r in d.records.iter().filter(|r| life_kind(r) == Some("ship")) {
                let Some(item) = life_item(&d, r) else { continue };
                // Story ships and scripted encounters need more than the ship.
                let fam = r.name.trim_end_matches(|c: char| c.is_ascii_digit()).trim_end_matches('_').to_string();
                let tags = build_tags(&r.body);
                let first_ready = tags.first().is_some_and(|t| ready.contains(&t.1));
                if item.copy && !item.own && fam.starts_with("NAV_") && !fam.contains("SQ") && first_ready {
                    // A plain warship stands in for all of them: only the model differs.
                    if fam == "NAV_SCH_SFleet_Rank01" {
                        for &(name, _) in SHIP_MODELS.iter().filter(|m| ready.contains(&m.1)) {
                            let p = Prop { name: name.into(), cell: e.info.name.clone(), id: hex_id(r.id), n: 0, own: false, kind: "ship", ship: Some(name), from: None, tied: false };
                            props.entry(name.into()).or_insert(p);
                        }
                    } else if !SHIP_MODELS.iter().any(|m| m.0 == fam) {
                        props.entry(fam.clone()).or_insert_with(|| Prop { name: fam, cell: e.info.name.clone(), id: hex_id(r.id), n: 0, own: false, kind: "ship", ship: None, from: None, tied: false }).n += 1;
                    }
                }
                if seen.insert(r.id) {
                    self.ships.items.push(Placed { cell: e.info.name.clone(), item });
                }
            }
        }
        self.props = props.into_values().collect();
        if !self.quests.id.is_empty() {
            self.quests.looks = quest::LOOKS.iter().filter(|l| self.entries.iter().any(|e| e.file_id == l.0)).map(|l| Look { id: hex_id(l.0), name: l.1 }).collect();
            self.quests.words = quest::WORDS.iter().map(|w| w.0).collect();
        }
        Ok(())
    }

    pub fn ships(&self) -> &Ships {
        &self.ships
    }
    pub fn quests(&self) -> &Quests {
        &self.quests
    }

    /// A quest item as the page shows it: the object's own model, or a marker for the light.
    pub fn look(&mut self, id: u64) -> Result<Item, String> {
        let e = self.entries.iter().find(|e| e.file_id == id && e.info.type_hash == quest::LOOK_CLASS).ok_or("this map doesn't have that object")?;
        let d = Datafile::parse(&query::read_entry_bytes(&self.forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)?;
        let name = quest::LOOKS.iter().find(|l| l.0 == id).map_or(String::new(), |l| l.1.into());
        let mut parts = vec![];
        if id != quest::LIGHT {
            let object = quest::looks(id, &d)?[1].1;
            self.lib.get(id);
            let info = decode_entity(self.lib.get(object).ok_or("no object")?)?;
            for v in info.visuals.iter().filter(|v| v.active) {
                let mesh = match self.lib.class_of(v.object) {
                    Some(MESH) => Some(v.object),
                    Some(LOD_SELECTOR) => self.lib.get(v.object).and_then(|r| near_mesh_id(r).ok()),
                    _ => None,
                };
                if let Some(mesh) = mesh {
                    parts.push(Part { mesh: hex_id(mesh), m: mirror_matrix(v.mirror_axis).to_cols_array(), mats: match self.lib.mesh(mesh) {
                        Ok(m) if v.material_infos.is_empty() => mesh_mats(&m),
                        _ => v.material_infos.iter().map(|m| hex_id(m.0)).collect(),
                    } });
                }
            }
        }
        Ok(Item { id: hex_id(id), name, m: glam::Mat4::IDENTITY.to_cols_array(), edit: true, copy: true, own: false, kind: "quest", route: vec![], stands: vec![], parts })
    }

    pub fn cells(&self) -> &[Cell] {
        &self.cells
    }
    /// The places of a map of its own: every file of the grid, also where the game's map has nothing.
    pub fn own_cells(&self, grid: u32, size: f32) -> Vec<Cell> {
        let n = |e: &EntryRecord| e.info.name.strip_prefix("Cell")?.strip_suffix("_DataBlock")?.parse::<u32>().ok();
        let mid = |i: u32| (i as f32 - grid as f32 / 2.0 + 0.5) * size;
        self.entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK).filter_map(|e| Some((e, n(e).filter(|i| *i < grid * grid)?))).map(|(e, i)| Cell { name: e.info.name.clone(), x: mid(i % grid), y: mid(i / grid), n: 30 }).collect()
    }
    /// What a map of its own keeps of a place. The far versions of the ground are left out: they'd cover the near one.
    pub fn own_cell(&mut self, name: &str, land: Land) -> Result<Vec<Item>, String> {
        if land == Land::Sea {
            return Ok(vec![]);
        }
        let d = self.datafile(name)?;
        let tiles: BTreeMap<u64, ()> = self.entries.iter().filter(|e| e.info.type_hash == TERRAIN_CHUNK_MESH).map(|e| (e.file_id, ())).collect();
        let mut out = vec![];
        for r in d.records.iter().filter(|r| r.class == ENTITY_CLASS && newmap::ground(&r.name) && r.name.contains("LOD0")) {
            let Ok(Some(t)) = entity::parse_transform(&r.body[13..]) else { continue };
            let Some(mesh) = r.body.windows(8).map(|w| u64::from_le_bytes(w.try_into().unwrap())).find(|x| tiles.contains_key(x)) else { continue };
            let m = glam::Mat4::from_cols_array_2d(&t.matrix).to_cols_array();
            let part = Part { mesh: hex_id(mesh), m: glam::Mat4::IDENTITY.to_cols_array(), mats: vec![] };
            out.push(Item { id: hex_id(r.id), name: r.name.clone(), m, edit: false, copy: false, own: true, kind: "prop", route: vec![], stands: vec![], parts: vec![part] });
        }
        Ok(out)
    }
    pub fn props(&self) -> &[Prop] {
        &self.props
    }

    /// Whole buildings of this map.
    pub fn buildings(&self) -> Result<Vec<ac4map::stamps::Stamp>, String> {
        ac4map::stamps::find(&self.forge, &self.entries, &self.halves, 3)
    }

    /// What a map of the user's own can borrow from this one. Guards: only the ones the
    /// game uses all over the city ("Ingredient-..."), not those named after one street.
    pub fn guests(&self, map: &str) -> Vec<Prop> {
        let life = !ONLY_PROPS.contains(&map);
        // Walls nobody sees and stand-ins for far away or for shadows.
        let unseen = |n: &str| ["OutOfBound", "Out_of_Bound", "OOB", "ShadowProxy", "Occluder", "FAKE", "_COL", "PLACEHOLDER"].iter().any(|w| n.contains(w));
        self.props.iter().filter(|p| (life || p.ship.is_some() || p.kind == "prop") && !unseen(&p.name) && (p.ship.is_some() || matches!(p.kind, "prop" | "animal" | "people") || p.kind == "guard" && p.name.starts_with("Ingredient-")) && !p.own && (!p.tied || p.kind == "prop")).map(|p| Prop { from: Some(map.into()), ..p.clone() }).collect()
    }

    pub fn cell(&mut self, name: &str) -> Result<Vec<Item>, String> {
        let d = self.datafile(name)?;
        let s = scene::load_cell_with(&mut self.lib, self.install, name, None)?;
        let mut items: Vec<Item> = s.placed.into_iter().map(|p| {
            let (problem, own) = d.find(p.id).map_or((Some(""), false), |r| problem_of(&d, r, &self.halves));
            let edit = p.source == PlacementSource::GlobalMatrix;
            let inv = p.transform.inverse();
            Item {
                id: hex_id(p.id),
                name: p.name,
                m: p.transform.to_cols_array(),
                edit,
                copy: edit && problem.is_none(),
                own,
                kind: d.find(p.id).map_or("prop", kind_of),
                route: vec![],
                stands: vec![],
                parts: p.parts.iter().map(|q| Part { mesh: hex_id(q.mesh_id), m: (inv * q.transform).to_cols_array(), mats: if q.materials.is_empty() { mesh_mats(&q.mesh) } else { q.materials.iter().map(|m| hex_id(*m)).collect() } }).collect(),
            }
        }).collect();
        // Some plants' nearest model can't be read: show the nearest one that can.
        for r in d.records.iter().filter(|r| r.class == ENTITY_CLASS && has_visual(r) && life_kind(r).is_none()) {
            let id = hex_id(r.id);
            if items.iter().any(|i| i.id == id && !i.parts.is_empty()) {
                continue;
            }
            let (Some(Ok(info)), Ok(Some(t))) = (self.lib.get(r.id).map(decode_entity), entity::parse_transform(&r.body[13..])) else { continue };
            let mut parts = vec![];
            for (object, axis) in info.visuals.iter().filter(|v| v.active).map(|v| (v.object, v.mirror_axis)).collect::<Vec<_>>() {
                if self.lib.class_of(object) != Some(LOD_SELECTOR) {
                    continue;
                }
                let body = self.lib.get(object).map(|s| s.body.clone()).unwrap_or_default();
                for id in body.windows(8).map(|w| u64::from_le_bytes(w.try_into().unwrap())) {
                    if self.lib.class_of(id) == Some(MESH) {
                        if let Ok(m) = self.lib.mesh(id) {
                            parts.push(Part { mesh: hex_id(id), m: mirror_matrix(axis).to_cols_array(), mats: mesh_mats(&m) });
                            break;
                        }
                    }
                }
            }
            if parts.is_empty() || t.is_identity() {
                continue;
            }
            let (problem, own) = problem_of(&d, r, &self.halves);
            let m = glam::Mat4::from_cols_array_2d(&t.matrix).to_cols_array();
            items.retain(|i| i.id != id);
            items.push(Item { id, name: r.name.clone(), m, edit: true, copy: problem.is_none(), own, kind: kind_of(r), route: vec![], stands: vec![], parts });
        }
        // Spawners have no model: the page draws a marker for them.
        for item in d.records.iter().filter(|r| life_kind(r).is_some()).filter_map(|r| life_item(&d, r)) {
            if items.iter().any(|i| i.id == item.id && !i.parts.is_empty()) {
                continue;
            }
            items.retain(|i| i.id != item.id);
            items.push(item);
        }
        Ok(items)
    }

    /// The ground a map of its own starts with, for the brushes: `i32 x, y, u32 w, h` in 2 m steps, `f32` heights
    /// (NaN: none), a byte per square (0 none, 1 or 2 which way it is cut, 4: a tile is there), then two pixels a
    /// metre over the same area with a byte for each kind of ground.
    pub fn ground(&self) -> Result<Vec<u8>, String> {
        let files = self.entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK || e.info.name.contains("_Terrain_")).map(|e| Datafile::parse(&query::read_entry_bytes(&self.forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)).collect::<Result<Vec<_>, _>>()?;
        let g = ground::Ground::read(&files.iter().flat_map(|f| &f.records).find(|r| ground::is_solid(r)).ok_or("this map has no ground to shape")?.body)?;
        let tiles = ground::tiles(&files)?;
        let edge = |f: fn(&(i32, i32)) -> i32| (tiles.iter().map(f).min().unwrap() - 16, tiles.iter().map(f).max().unwrap() + 16);
        let ((x0, x1), (y0, y1)) = (edge(|t| t.0), edge(|t| t.1));
        let (w, h) = ((x1 - x0) / 2 + 1, (y1 - y0) / 2 + 1);
        let mut o = Vec::new();
        [x0 / 2, y0 / 2, w, h].iter().for_each(|v| o.extend(v.to_le_bytes()));
        let points = || (0..h).flat_map(move |y| (0..w).map(move |x| (x0 / 2 + x, y0 / 2 + y)));
        points().for_each(|p| o.extend(g.z.get(&p).copied().unwrap_or(f32::NAN).to_le_bytes()));
        points().for_each(|p| {
            let tile = tiles.iter().any(|t| (t.0 - 16..t.0 + 16).contains(&(p.0 * 2)) && (t.1 - 16..t.1 + 16).contains(&(p.1 * 2)));
            o.push(g.squares.get(&p).map_or(0, |q| 1 + q.rising as u8) + 4 * tile as u8);
        });
        o.extend(paint::weights(&files, (x0, y0), ((x1 - x0) as usize * 2, (y1 - y0) as usize * 2), 2)?);
        Ok(o)
    }

    /// Where characters can stand in one place: `f32x3` corners, three per triangle.
    pub fn walk(&self, name: &str) -> Result<Vec<u8>, String> {
        let d = self.datafile(name)?;
        let t = d.records.iter().filter(|r| r.name.starts_with("NavMeshManager")).flat_map(|r| ac4map::navmesh::walkable(&r.body));
        Ok(t.flatten().flatten().flat_map(f32::to_le_bytes).collect())
    }

    pub fn prop(&mut self, cell: &str, id: u64) -> Result<Item, String> {
        let id = hex_id(id);
        self.cell(cell)?.into_iter().find(|i| i.id == id).ok_or_else(|| format!("no {id} in {cell}"))
    }

    /// `u32 n, n x {u32 verts, u32 indices, f32x3 pos, f32x3 normal, f32x2 uv, u32 index}`.
    pub fn mesh(&mut self, id: u64) -> Result<Vec<u8>, String> {
        if let Some(e) = self.entries.iter().find(|e| e.file_id == id && e.info.type_hash == TERRAIN_CHUNK_MESH) {
            let d = Datafile::parse(&query::read_entry_bytes(&self.forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)?;
            let (p, t) = tile(&d.records[0].body)?;
            let p: Vec<glam::Vec3> = p.into_iter().map(glam::Vec3::from).collect();
            let mut normals = vec![glam::Vec3::ZERO; p.len()];
            for c in t.chunks(3) {
                let [a, b, c] = [c[0] as usize, c[1] as usize, c[2] as usize];
                let n = (p[b] - p[a]).cross(p[c] - p[a]);
                [a, b, c].iter().for_each(|&i| normals[i] += n);
            }
            let up = if normals.iter().map(|n| n.z).sum::<f32>() < 0.0 { -1.0 } else { 1.0 };
            let mut o = 1u32.to_le_bytes().to_vec();
            o.extend((p.len() as u32).to_le_bytes());
            o.extend((t.len() as u32).to_le_bytes());
            p.iter().flat_map(|v| v.to_array()).chain(normals.iter().flat_map(|n| (n.normalize_or_zero() * up).to_array())).for_each(|x| o.extend(x.to_le_bytes()));
            o.extend(vec![0u8; p.len() * 8]);
            t.iter().for_each(|i| o.extend(i.to_le_bytes()));
            return Ok(o);
        }
        let m = self.lib.mesh(id)?;
        let mut o = (m.submeshes.len() as u32).to_le_bytes().to_vec();
        for s in &m.submeshes {
            let n = s.positions.len();
            o.extend((n as u32).to_le_bytes());
            o.extend((s.indices.len() as u32).to_le_bytes());
            let mut f = |v: &[f32]| v.iter().for_each(|x| o.extend(x.to_le_bytes()));
            s.positions.iter().for_each(|p| f(p));
            (0..n).for_each(|i| f(&s.normals.get(i).copied().unwrap_or([0.0, 0.0, 1.0])));
            (0..n).for_each(|i| f(&s.uv0.get(i).copied().unwrap_or([0.0, 0.0])));
            s.indices.iter().for_each(|i| o.extend((*i).to_le_bytes()));
        }
        Ok(o)
    }

    /// A material's colour map, small enough to load a whole quarter.
    pub fn material_png(&mut self, id: u64) -> Result<Vec<u8>, String> {
        if let Some(b) = self.png.get(&id) {
            return Ok(b.clone());
        }
        // A kind of ground is asked for by its texture.
        let tex = if paint::KINDS.iter().any(|k| k.2 == id) { id } else { self.lib.material_maps(id)?.diffuse.ok_or("no colour map")? };
        let t = match (self.lib.texture(tex), paint::lender(tex)) {
            (Err(_), Some(m)) => {
                // Lent by another map: its own files have it.
                if !self.lenders.contains_key(m) {
                    let mut names = vec![format!("DataPC_{m}")];
                    names.extend(SHARED.iter().map(|s| s.to_string()));
                    let names: Vec<&str> = names.iter().map(|s| s.as_str()).collect();
                    let dir = self.forge.parent().ok_or("game folder")?;
                    let install: &'static Install = Box::leak(Box::new(Install::open(dir, &names)?));
                    self.lenders.insert(m, Library::new(install));
                }
                self.lenders.get_mut(m).unwrap().texture(tex)?
            }
            (t, _) => t?,
        };
        let l = (0..t.mips.len()).find(|&l| t.mips[l].width.max(t.mips[l].height) <= 256).unwrap_or(t.mips.len().saturating_sub(1));
        let (w, h, mut rgba) = texture::decode_rgba8(&t, l).ok_or("texture format")?;
        // Byte 69 of a Material says whether alpha cuts holes: set on every `_AT_` one (fences, leaves), not on walls,
        // whose alpha is something else (examples/matheads.rs, Havana).
        if tex != id && self.lib.get(id).is_some_and(|m| m.body.get(69) == Some(&0)) {
            rgba.iter_mut().skip(3).step_by(4).for_each(|a| *a = 255);
        }
        let mut out = Vec::new();
        let mut e = png::Encoder::new(&mut out, w, h);
        e.set_color(png::ColorType::Rgba);
        e.set_depth(png::BitDepth::Eight);
        e.set_compression(png::Compression::Fast);
        e.write_header().and_then(|mut wr| wr.write_image_data(&rgba)).map_err(|e| e.to_string())?;
        self.png.insert(id, out.clone());
        Ok(out)
    }
}
