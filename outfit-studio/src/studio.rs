//! The outfit studio core: read outfits, describe them for the viewer, and export a
//! project (recolours, material values, added / removed pieces) as a ModPackages forge.

use std::collections::{BTreeMap, HashMap, HashSet};
use std::path::{Path, PathBuf};

use bf_assets::entity::{self, Library, Model, UpgradePolicy};
use bf_assets::{hashes, material, mesh, texture, Install};
use serde::{Deserialize, Serialize};

use crate::datafile::{count_u64, replace_u64, Datafile};
use crate::forgeout::{write_forge, OutEntry};
#[allow(unused_imports)]
use bf_assets::material as _m;
use crate::recolor::{self, Layer};
use crate::tables;

pub const FORGES: &[&str] = &["DataPC_patch", "DataPC", "DataPC_extra_chr"];

const SKELETON: u32 = 0x24AE_CB7C;
const SKELETON_BONE: u32 = 0x9574_1049;
/// Composed bones per outfit: indices are bytes in the engine, 0xFF = no parent.
pub const MAX_BONES: usize = 255;
const BUILD_TABLE: u32 = 0x22EC_BE63;
const ENTITY_BUILDER: u32 = 0x971A_842E;
const MESH: u32 = mesh::MESH;
const LOD_SELECTOR: u32 = mesh::LOD_SELECTOR;

pub fn open_install(dir: &Path, extra_first: Option<&Path>) -> Result<Install, String> {
    let mut names: Vec<String> = Vec::new();
    if let Some(p) = extra_first {
        // Install::open joins `dir` with the name + ".forge"; an absolute path replaces `dir`.
        let s = p.to_string_lossy();
        names.push(s.strip_suffix(".forge").unwrap_or(&s).to_string());
    }
    names.extend(FORGES.iter().map(|s| s.to_string()));
    let refs: Vec<&str> = names.iter().map(String::as_str).collect();
    Install::open(dir, &refs)
}

// ------------------------------------------------------------------ project file

#[derive(Clone, Debug, Default, Serialize, Deserialize)]
pub struct MaterialEdit {
    #[serde(default)]
    pub layers: Vec<Layer>,
    /// Parameter key (hex crc32) -> new value (1..4 floats).
    #[serde(default)]
    pub params: BTreeMap<String, Vec<f32>>,
    /// Specular map RGB scale (1 = unchanged).
    #[serde(default = "one")]
    pub shine: f32,
}
fn one() -> f32 {
    1.0
}

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct AddPiece {
    pub outfit: String,
    /// Part key (hex): the LODSelector id, else the mesh id.
    pub key: String,
}

#[derive(Clone, Debug, Default, Serialize, Deserialize)]
pub struct Project {
    pub name: String,
    pub base_outfit: String,
    #[serde(default)]
    pub adds: Vec<AddPiece>,
    #[serde(default)]
    pub removes: Vec<String>,
    /// Material id (hex) -> edit.
    #[serde(default)]
    pub materials: BTreeMap<String, MaterialEdit>,
    /// Export as a new outfit slot (its own menu entry) instead of replacing the base outfit.
    #[serde(default)]
    pub new_slot: bool,
    /// New slot only: menu name and description (empty = the base outfit's).
    #[serde(default)]
    pub slot_title: String,
    #[serde(default)]
    pub slot_desc: String,
}

pub fn hex(id: u64) -> String {
    format!("{id:x}")
}
pub fn unhex(s: &str) -> Result<u64, String> {
    u64::from_str_radix(s.trim_start_matches("0x"), 16).map_err(|e| format!("{s}: {e}"))
}

// ------------------------------------------------------------------ viewer description

#[derive(Serialize)]
pub struct PartView {
    pub key: String,
    pub name: String,
    pub mesh: String,
    pub active: bool,
    pub transform: [f32; 16],
    pub materials: Vec<String>,
    pub path: String,
}

#[derive(Serialize, Clone)]
pub struct ParamView {
    pub key: String,
    pub name: String,
    /// 1 = float, 3 = vec3, 4 = vec4
    pub n: usize,
    pub value: Vec<f32>,
    pub color: bool,
}

#[derive(Serialize, Clone)]
pub struct MaterialView {
    pub id: String,
    pub name: String,
    pub template: String,
    pub diffuse: Option<String>,
    pub normal: Option<String>,
    pub specular: Option<String>,
    pub two_sided: bool,
    pub alpha_test: bool,
    pub blend: u32,
    pub params: Vec<ParamView>,
    /// Mean sRGB colour of the diffuse (the source of "whole texture" recolours).
    pub mean: Option<[f32; 3]>,
}

#[derive(Serialize)]
pub struct OutfitView {
    pub name: String,
    pub parts: Vec<PartView>,
    pub materials: BTreeMap<String, MaterialView>,
    pub warnings: Vec<String>,
}

pub fn compose(lib: &mut Library, outfit: &str) -> Result<Model, String> {
    entity::compose_with(lib, outfit, &UpgradePolicy::Max)
}

pub fn part_key(p: &entity::Part) -> u64 {
    p.lod_selector.unwrap_or(p.mesh_id)
}

pub fn describe(lib: &mut Library, outfit: &str, mean_cache: &mut HashMap<u64, [f32; 3]>) -> Result<OutfitView, String> {
    let m = compose(lib, outfit)?;
    let mut parts = Vec::new();
    let mut mats: BTreeMap<String, MaterialView> = BTreeMap::new();
    for p in &m.parts {
        parts.push(PartView {
            key: hex(part_key(p)),
            name: lib.name_of(part_key(p)),
            mesh: hex(p.drawn_mesh_id),
            active: p.active,
            transform: p.transform.to_cols_array(),
            materials: p.materials.iter().map(|&x| hex(x)).collect(),
            path: p.path.clone(),
        });
        for &mid in &p.materials {
            if mats.contains_key(&hex(mid)) {
                continue;
            }
            if let Ok(v) = material_view(lib, mid, mean_cache) {
                mats.insert(hex(mid), v);
            }
        }
    }
    Ok(OutfitView { name: outfit.into(), parts, materials: mats, warnings: m.warnings.clone() })
}

/// Numeric material parameters with their value offsets in the resource body.
/// Same signature scan as bf_assets `decode_material`.
pub fn material_params(body: &[u8]) -> Vec<(u32, usize, usize)> {
    let u32_le = |o: usize| body.get(o..o + 4).map(|s| u32::from_le_bytes(s.try_into().unwrap()));
    // Skip the fixed header like the decoder: 13 + 2 refs (20) + Mask (13) + 2 u32 + 20 flags.
    let mut o = 13 + 20 + 13 + 8 + 20;
    let mut out = Vec::new();
    while o + 20 <= body.len() {
        let (dt, ty, unk) = (u32_le(o + 4).unwrap(), u32_le(o + 8).unwrap(), u32_le(o + 12).unwrap());
        if dt == 0 && unk == 0 && matches!(ty, 0x000A_0000 | 0x000C_0000 | 0x000D_0000) {
            let key = u32_le(o).unwrap();
            let n = match ty {
                0x000A_0000 => 1,
                0x000C_0000 => 3,
                _ => 4,
            };
            if o + 16 + 4 * n <= body.len() {
                let ok = (0..n).all(|i| {
                    let v = f32::from_bits(u32_le(o + 16 + 4 * i).unwrap());
                    v.is_finite() && v.abs() < 1e5
                });
                if key != 0 && ok {
                    out.push((key, o + 16, n));
                    o += 16 + 4 * n;
                    continue;
                }
            }
        }
        o += 1;
    }
    out
}

fn mean_srgb(lib: &mut Library, tex: u64) -> Option<[f32; 3]> {
    let t = lib.texture(tex).ok()?;
    let lvl = (0..t.mips.len()).find(|&l| t.mips[l].width <= 64).unwrap_or(t.mips.len() - 1);
    let (_, _, rgba) = texture::decode_rgba8(&t, lvl)?;
    let mut s = [0f64; 3];
    let n = (rgba.len() / 4).max(1) as f64;
    for p in rgba.chunks_exact(4) {
        for i in 0..3 {
            s[i] += p[i] as f64 / 255.0;
        }
    }
    Some([(s[0] / n) as f32, (s[1] / n) as f32, (s[2] / n) as f32])
}

pub fn material_view(lib: &mut Library, id: u64, mean_cache: &mut HashMap<u64, [f32; 3]>) -> Result<MaterialView, String> {
    let m = lib.material(id)?;
    let maps = lib.material_maps(id)?;
    let body = lib.get(id).ok_or("material vanished")?.body.clone();
    let mut params = Vec::new();
    for (key, at, n) in material_params(&body) {
        let value: Vec<f32> = (0..n).map(|i| f32::from_le_bytes(body[at + 4 * i..at + 4 * i + 4].try_into().unwrap())).collect();
        let name = hashes::name(key);
        let lname = name.to_ascii_lowercase();
        params.push(ParamView { key: format!("{key:08x}"), color: n >= 3 && (lname.contains("color") || lname.contains("colour")), name, n, value });
    }
    let mean = match maps.diffuse {
        Some(d) => {
            if let Some(v) = mean_cache.get(&d) {
                Some(*v)
            } else {
                let v = mean_srgb(lib, d);
                if let Some(v) = v {
                    mean_cache.insert(d, v);
                }
                v
            }
        }
        None => None,
    };
    Ok(MaterialView {
        id: hex(id),
        name: m.name.clone(),
        template: m.template.map(|t| lib.name_of(t)).unwrap_or_default(),
        diffuse: maps.diffuse.map(hex),
        normal: maps.normal.map(hex),
        specular: maps.specular.map(hex),
        two_sided: m.two_sided,
        alpha_test: m.alpha_test,
        blend: m.blend_mode,
        params,
        mean,
    })
}

/// Mesh geometry for the viewer: `u32 submeshes`, then per submesh `u32 verts, u32 indices,
/// f32 pos[3v], f32 nrm[3v], f32 uv[2v], f32 tan[4v], u32 idx[i]`.
pub fn mesh_bin(lib: &mut Library, id: u64) -> Result<Vec<u8>, String> {
    let m = lib.mesh(id)?;
    let mut o = Vec::new();
    let w32 = |o: &mut Vec<u8>, v: u32| o.extend_from_slice(&v.to_le_bytes());
    let wf = |o: &mut Vec<u8>, v: f32| o.extend_from_slice(&v.to_le_bytes());
    w32(&mut o, m.submeshes.len() as u32);
    for s in &m.submeshes {
        let n = s.positions.len();
        w32(&mut o, n as u32);
        w32(&mut o, s.indices.len() as u32);
        for p in &s.positions {
            p.iter().for_each(|&v| wf(&mut o, v));
        }
        for i in 0..n {
            let v = s.normals.get(i).copied().unwrap_or([0.0, 0.0, 1.0]);
            v.iter().for_each(|&x| wf(&mut o, x));
        }
        for i in 0..n {
            let v = s.uv0.get(i).copied().unwrap_or([0.0, 0.0]);
            v.iter().for_each(|&x| wf(&mut o, x));
        }
        for i in 0..n {
            let v = s.tangents.get(i).copied().unwrap_or([1.0, 0.0, 0.0, 1.0]);
            v.iter().for_each(|&x| wf(&mut o, x));
        }
        for &i in &s.indices {
            w32(&mut o, i);
        }
    }
    Ok(o)
}

/// A texture as PNG (the largest mip not wider than `max`).
pub fn texture_png(lib: &mut Library, id: u64, max: u32) -> Result<Vec<u8>, String> {
    let t = lib.texture(id)?;
    let lvl = (0..t.mips.len()).find(|&l| t.mips[l].width <= max).unwrap_or(t.mips.len() - 1);
    let (w, h, rgba) = texture::decode_rgba8(&t, lvl).ok_or_else(|| format!("{}: format {:?} not decodable", t.name, t.format))?;
    png_rgba(w, h, &rgba)
}

pub fn png_rgba(w: u32, h: u32, rgba: &[u8]) -> Result<Vec<u8>, String> {
    let mut out = Vec::new();
    {
        let mut e = png::Encoder::new(&mut out, w, h);
        e.set_color(png::ColorType::Rgba);
        e.set_depth(png::BitDepth::Eight);
        e.set_compression(png::Compression::Fast);
        let mut wr = e.write_header().map_err(|e| e.to_string())?;
        wr.write_image_data(rgba).map_err(|e| e.to_string())?;
    }
    Ok(out)
}

// ------------------------------------------------------------------ export

#[derive(Serialize, Default, Debug)]
pub struct ExportReport {
    pub forge: String,
    pub bytes: u64,
    pub datafiles: Vec<String>,
    pub checks: Vec<(String, bool)>,
    pub notes: Vec<String>,
    pub ok: bool,
}

/// Where every resource the composed outfits touched lives (id -> datafile root).
struct Locator {
    of: HashMap<u64, u64>,
    files: HashMap<u64, Datafile>,
}

impl Locator {
    fn build(lib: &mut Library) -> Result<Self, String> {
        let mut roots = Vec::new();
        for f in &lib.install.forges {
            for e in &f.entries {
                if lib.is_loaded_root(e.file_id) {
                    roots.push(e.file_id);
                }
            }
        }
        let mut of = HashMap::new();
        let mut files = HashMap::new();
        for r in roots {
            if files.contains_key(&r) {
                continue;
            }
            let (f, e) = lib.install.entry_by_id(r).unwrap();
            let Ok(raw) = f.read_raw(e) else { continue };
            let Ok(df) = Datafile::parse(&raw) else { continue };
            for rec in &df.records {
                of.entry(rec.id).or_insert(r);
            }
            files.insert(r, df);
        }
        Ok(Self { of, files })
    }
}

struct Exporter<'a> {
    lib: Library<'a>,
    loc: Locator,
    db: Datafile,
    tag: String,
    used_ids: HashSet<u64>,
    /// Imported copies: original id -> id in `db`.
    memo: HashMap<u64, u64>,
    notes: Vec<String>,
}

fn fnv(s: &[u8]) -> u64 {
    let mut h: u64 = 0xcbf2_9ce4_8422_2325;
    for &b in s {
        h ^= b as u64;
        h = h.wrapping_mul(0x100_0000_01b3);
    }
    h
}

/// First id of the range new objects get; retail ids are below 2^40.
pub const NEW_ID_BASE: u64 = 0x0000_AC40_0000_0000;

impl<'a> Exporter<'a> {
    fn new_id(&mut self, old: u64, what: &str) -> u64 {
        let mut salt = 0u32;
        loop {
            let mut k = self.tag.as_bytes().to_vec();
            k.extend_from_slice(&old.to_le_bytes());
            k.extend_from_slice(what.as_bytes());
            k.extend_from_slice(&salt.to_le_bytes());
            let id = NEW_ID_BASE | (fnv(&k) & 0x0000_003F_FFFF_FFFF);
            if !self.used_ids.contains(&id) && self.lib.install.entry_by_id(id).is_none() && !self.loc.of.contains_key(&id) {
                self.used_ids.insert(id);
                return id;
            }
            salt += 1;
        }
    }

    /// The datafile root holding `id`. Datafiles the composer never loaded (e.g. a shared
    /// texture that is its own forge entry) are read on demand.
    fn locate(&mut self, id: u64) -> Result<u64, String> {
        if let Some(&r) = self.loc.of.get(&id) {
            return Ok(r);
        }
        if let Some((f, e)) = self.lib.install.entry_by_id(id) {
            let raw = f.read_raw(e).map_err(|e| format!("{}: {e}", self.lib.name_of(id)))?;
            let df = Datafile::parse(&raw).map_err(|e| format!("{}: {e}", self.lib.name_of(id)))?;
            for rec in &df.records {
                self.loc.of.entry(rec.id).or_insert(id);
            }
            self.loc.files.insert(id, df);
            if let Some(&r) = self.loc.of.get(&id) {
                return Ok(r);
            }
        }
        Err(format!("{}: not located (not in any loaded datafile, not a forge entry)", self.lib.name_of(id)))
    }

    fn in_db(&self, id: u64) -> bool {
        self.db.records.iter().any(|r| r.id == id)
    }

    fn is_root(&self, id: u64) -> bool {
        self.lib.install.entry_by_id(id).is_some()
    }

    /// Copy `id` into the builder datafile under a new id. Records of the same source
    /// datafile it references (other than that datafile's root) are copied too; other
    /// datafile roots stay references. `map` is applied to the copy's bytes.
    fn import(&mut self, id: u64, map: &[(u64, u64)]) -> Result<u64, String> {
        if map.is_empty() {
            if let Some(&n) = self.memo.get(&id) {
                return Ok(n);
            }
        }
        let root = self.locate(id)?;
        let (rec, deps) = {
            let df = &self.loc.files[&root];
            let rec = df.find(id).unwrap().clone();
            let ids: HashSet<u64> = df.records.iter().map(|r| r.id).filter(|&r| r != root && r != id).collect();
            let mut deps: Vec<u64> = Vec::new();
            for b in [&rec.prefix, &rec.body] {
                for w in b.windows(8) {
                    let v = u64::from_le_bytes(w.try_into().unwrap());
                    if ids.contains(&v) && !deps.contains(&v) {
                        deps.push(v);
                    }
                }
            }
            (rec, deps)
        };
        // Skeletons keep their id: retail embeds the same skeleton under the same id in
        // every outfit datafile that uses it (Addon_CHR_P_Edward_Kenway 0x632030679 is in
        // Default and Regular_1), and its bone objects keep theirs either way. A renamed
        // copy (new skeleton id, retail bone ids) crashed skeleton setup in game.
        let new = if rec.class == bf_assets::skeleton::SKELETON && map.is_empty() && !self.in_db(id) { id } else { self.new_id(id, "imp") };
        if map.is_empty() {
            self.memo.insert(id, new);
        }
        let mut full: Vec<(u64, u64)> = vec![(id, new)];
        for d in deps {
            if map.iter().any(|(a, _)| *a == d) {
                continue;
            }
            let nd = if self.in_db(d) { d } else { self.import(d, &[])? };
            full.push((d, nd));
        }
        full.extend_from_slice(map);
        let mut rec = rec;
        for (a, b) in &full {
            replace_u64(&mut rec.prefix, *a, *b);
            replace_u64(&mut rec.body, *a, *b);
        }
        rec.id = new;
        self.db.records.push(rec);
        Ok(new)
    }

    /// Make `id` usable from the builder datafile: itself when it is in it or is a
    /// datafile root, else an imported copy.
    fn reachable(&mut self, id: u64) -> Result<u64, String> {
        if self.in_db(id) || self.is_root(id) {
            Ok(id)
        } else {
            self.import(id, &[])
        }
    }

    /// Pin an added piece's bones that the outfit lacks to their nearest ancestor it has
    /// (rigid: the piece follows that bone, no sway), so no extra skeleton is needed.
    /// Works on copies in the builder datafile; returns the (possibly new) visual id.
    fn rebind_rigid(&mut self, obj: u64, ss: &bf_assets::skeleton::ComposedSkeleton, have: &HashSet<u32>, notes: &mut Vec<String>) -> Result<u64, String> {
        let obj = self.reachable(obj)?;
        let cls = self.db.find(obj).map(|r| r.class).or_else(|| self.lib.class_of(obj)).ok_or("visual unknown")?;
        if cls == LOD_SELECTOR {
            let r = self.db.find(obj).ok_or("selector not in builder datafile")?.clone();
            let levels = mesh::decode_lod_selector(&bf_assets::Resource { id: r.id, class: r.class, name: r.name.clone(), body: r.body.clone() })?;
            let mut map: Vec<(u64, u64)> = Vec::new();
            for l in levels {
                if let Some(m) = l.object {
                    let n = self.rebind_rigid(m, ss, have, notes)?;
                    if n != m && !map.contains(&(m, n)) {
                        map.push((m, n));
                    }
                }
            }
            let r = self.db.find_mut(obj).unwrap();
            for (a, b) in &map {
                replace_u64(&mut r.body, *a, *b);
            }
            return Ok(obj);
        }
        if cls != MESH {
            return Err(format!("{obj:#x}: class {cls:#x} is not a Mesh or LODSelector"));
        }
        // A copy of our own (the retail mesh may be shared by other pieces).
        let nid = if self.is_root(obj) { self.import(obj, &[(0, 0)])? } else { obj };
        let ri = self.db.records.iter().position(|r| r.id == nid).ok_or("mesh copy missing")?;
        let r = &self.db.records[ri];
        let res = bf_assets::Resource { id: r.id, class: r.class, name: r.name.clone(), body: r.body.clone() };
        let before = mesh::decode_mesh(&res)?;
        if before.bones.iter().all(|b| have.contains(&b.bone_id)) {
            return Ok(nid);
        }
        // Mesh body: bone count u32 at 22, then n x 48 bytes {MeshBone hdr 12, PackedOrthonormalMatrix
        // hdr 12, 20 packed bytes at +24, u32 BoneID at +44} (decode_mesh_body).
        let mut body = r.body.clone();
        let n = u32::from_le_bytes(body[22..26].try_into().unwrap()) as usize;
        if n != before.bones.len() {
            return Err(format!("{}: bone count at 22 is {n}, decoder says {}", r.name, before.bones.len()));
        }
        let mut target: Vec<Option<(u32, usize)>> = vec![None; n];
        for k in 0..n {
            let id = before.bones[k].bone_id;
            let o = 26 + 48 * k + 44;
            if u32::from_le_bytes(body[o..o + 4].try_into().unwrap()) != id {
                return Err(format!("{}: bone {k} id not at {o:#x}", r.name));
            }
            if have.contains(&id) {
                continue;
            }
            let mut i = ss.index_of(id).ok_or_else(|| format!("{}: bone {id:#x} not in its own outfit's skeleton", r.name))?;
            loop {
                i = ss.bones[i].parent.ok_or_else(|| format!("{}: bone {id:#x} has no ancestor the outfit has", r.name))?;
                if have.contains(&ss.bones[i].name) {
                    break;
                }
            }
            target[k] = Some((ss.bones[i].name, i));
        }
        let mut worst = 0f32;
        for k in 0..n {
            let Some((name, ti)) = target[k] else { continue };
            let o = 26 + 48 * k;
            // Inverse bind of the target: the palette's own entry for it when there is one, else
            // the inverse of its model-space bind, packed (inverse of unpack_packed_orthonormal).
            let packed: [u8; 20] = match before.bones.iter().position(|b| b.bone_id == name) {
                Some(j) => body[26 + 48 * j + 24..26 + 48 * j + 44].try_into().unwrap(),
                None => pack_orthonormal(&ss.model[ti].inverse()),
            };
            body[o + 24..o + 44].copy_from_slice(&packed);
            body[o + 44..o + 48].copy_from_slice(&name.to_le_bytes());
            let m = ss.model[ti] * mesh::unpack_packed_orthonormal(&packed);
            worst = worst.max((m - glam::Mat4::IDENTITY).to_cols_array().iter().fold(0f32, |a, x| a.max(x.abs())));
        }
        let after = mesh::decode_mesh(&bf_assets::Resource { id: res.id, class: res.class, name: res.name.clone(), body: body.clone() })?;
        // Oracle: geometry unchanged, every bone one the outfit has, and each pinned bone's
        // bind matches its target's model transform (rest pose unchanged for those vertices).
        let ok = after.submeshes.iter().zip(&before.submeshes).all(|(a, b)| a.positions == b.positions && a.indices == b.indices)
            && after.bones.iter().all(|b| have.contains(&b.bone_id));
        if !ok || worst > 0.02 {
            return Err(format!("{}: rigid rebind did not read back (bind error {worst:.4})", res.name));
        }
        let pinned = target.iter().flatten().count();
        notes.push(format!("{}: {pinned} of {n} bones pinned to bones the outfit has (rigid, no sway; bind error {worst:.4})", res.name));
        self.db.records[ri].body = body;
        Ok(nid)
    }

    /// A Mesh / LODSelector usable from the builder datafile with `mats` applied to its
    /// mesh material ids. Edits records already in the builder datafile in place.
    fn visual_with_map(&mut self, obj: u64, mats: &[(u64, u64)]) -> Result<u64, String> {
        let cls = self.lib.class_of(obj).ok_or_else(|| format!("{obj:#x} unknown"))?;
        match cls {
            MESH => {
                let body = self.lib.get(obj).ok_or("mesh missing")?.body.clone();
                let hits: usize = mats.iter().map(|(a, _)| count_u64(&body, *a)).sum();
                if hits == 0 {
                    return self.reachable(obj);
                }
                let before = self.lib.mesh(obj)?;
                let nid = if self.in_db(obj) {
                    let r = self.db.find_mut(obj).unwrap();
                    for (a, b) in mats {
                        replace_u64(&mut r.body, *a, *b);
                    }
                    obj
                } else {
                    self.import(obj, mats)?
                };
                // Oracle: the copy decodes to the same geometry.
                let r = self.db.find(nid).unwrap();
                let res = bf_assets::Resource { id: r.id, class: r.class, name: r.name.clone(), body: r.body.clone() };
                let after = mesh::decode_mesh(&res)?;
                for (a, b) in before.submeshes.iter().zip(&after.submeshes) {
                    if a.positions != b.positions || a.indices != b.indices {
                        return Err(format!("{}: material remap hit vertex data", before.name));
                    }
                }
                Ok(nid)
            }
            LOD_SELECTOR => {
                let r = self.lib.get(obj).ok_or("selector missing")?.clone();
                let levels = mesh::decode_lod_selector(&r)?;
                let mut map: Vec<(u64, u64)> = Vec::new();
                for l in levels {
                    if let Some(m) = l.object {
                        let n = self.visual_with_map(m, mats)?;
                        if n != m {
                            map.push((m, n));
                        }
                    }
                }
                if map.is_empty() {
                    return self.reachable(obj);
                }
                if self.in_db(obj) {
                    let r = self.db.find_mut(obj).unwrap();
                    for (a, b) in &map {
                        replace_u64(&mut r.body, *a, *b);
                    }
                    Ok(obj)
                } else {
                    self.import(obj, &map)
                }
            }
            c => Err(format!("{}: class {c:#x} is not a Mesh or LODSelector", self.lib.name_of(obj))),
        }
    }

    /// Transform a texture's pixels (every mip), in a builder-datafile record.
    fn edit_texture(&mut self, id_in_db: u64, f: &dyn Fn(&mut [u8])) -> Result<(), String> {
        let rec = self.db.find(id_in_db).ok_or("texture not in the builder datafile")?;
        let res = bf_assets::Resource { id: rec.id, class: rec.class, name: rec.name.clone(), body: rec.body.clone() };
        let t = texture::decode_texture(&res)?;
        let fmt = match t.format {
            texture::TexFormat::Bc1 => texpresso::Format::Bc1,
            texture::TexFormat::Bc3 => texpresso::Format::Bc3,
            texture::TexFormat::Bc2 => texpresso::Format::Bc2,
            other => return Err(format!("{}: {other:?} textures are not re-encoded yet", t.name)),
        };
        let mut data = t.data.clone();
        for (l, m) in t.mips.iter().enumerate() {
            let (w, h, mut rgba) = texture::decode_rgba8(&t, l).ok_or("decode")?;
            f(&mut rgba);
            let mut enc = vec![0u8; fmt.compressed_size(w as usize, h as usize)];
            let algorithm = texpresso::Algorithm::ClusterFit;
            fmt.compress(&rgba, w as usize, h as usize, texpresso::Params { algorithm, ..Default::default() }, &mut enc);
            if enc.len() != m.size {
                return Err(format!("{}: mip {l} encodes to {} bytes, stored {}", t.name, enc.len(), m.size));
            }
            data[m.offset..m.offset + m.size].copy_from_slice(&enc);
        }
        let rec = self.db.find_mut(id_in_db).unwrap();
        // Mip data ends the CompiledTextureMap: `u32 n` then n bytes, at the body end.
        let at = rec.body.len() - data.len();
        let n = u32::from_le_bytes(rec.body[at - 4..at].try_into().unwrap()) as usize;
        if n != data.len() {
            return Err(format!("{}: mip data is not at the body end", t.name));
        }
        rec.body[at..].copy_from_slice(&data);
        Ok(())
    }

    /// Ensure texture `tex` (referenced by material `mat_db`, already in the builder
    /// datafile) is an editable copy in the builder datafile; returns its id there.
    /// A copy of addon skeleton `addon` holding only the bones whose names are in `need`,
    /// their ancestors and any bone a kept bone's bytes reference (bone modifiers), with new
    /// object ids. The game indexes an outfit's composed bones with a byte (AC4BFSP.exe
    /// sub_4564C0 / sub_442290: u8 loop counter against the u16 bone count), so whole addons
    /// can push an outfit past 255 bones and hang/crash the game on load.
    /// Returns (skeleton id in the builder datafile, kept bone names).
    /// Rename bones of the skeleton record `id` (in the builder datafile) and give it and
    /// its bone objects new ids. Each name is changed only where the decoder reads it.
    fn rename_skeleton_bones(&mut self, id: u64, ren: &HashMap<u32, u32>) -> Result<u64, String> {
        let ri = self.db.records.iter().position(|r| r.id == id).ok_or("skeleton copy missing")?;
        let rec = self.db.records[ri].clone();
        let dec = |body: &[u8]| bf_assets::skeleton::decode_skeleton(&bf_assets::Resource { id: rec.id, class: rec.class, name: rec.name.clone(), body: body.to_vec() });
        let sk = dec(&rec.body)?;
        let mut body = rec.body.clone();
        for (bi, b) in sk.bones.iter().enumerate() {
            let Some(&nn) = ren.get(&b.name) else { continue };
            let pat = b.name.to_le_bytes();
            let mut done = false;
            let mut o = 0;
            while o + 4 <= body.len() {
                if body[o..o + 4] == pat {
                    let mut t = body.clone();
                    t[o..o + 4].copy_from_slice(&nn.to_le_bytes());
                    if let Ok(c) = dec(&t) {
                        if c.bones.iter().enumerate().all(|(k, x)| x.name == if k == bi { nn } else { dec(&body).unwrap().bones[k].name }) {
                            body = t;
                            done = true;
                            break;
                        }
                    }
                }
                o += 1;
            }
            if !done {
                return Err(format!("{}: name of bone {bi} not found", rec.name));
            }
        }
        let new = self.new_id(id, "ren");
        let mut map = vec![(id, new)];
        for b in &sk.bones {
            map.push((b.object_id, self.new_id(b.object_id, "renbone")));
        }
        let mut nr = rec.clone();
        nr.body = body;
        for (a, c) in &map {
            replace_u64(&mut nr.body, *a, *c);
            replace_u64(&mut nr.prefix, *a, *c);
        }
        nr.id = new;
        // Oracle: same bones, parents, locals and root transform; only the names in `ren` differ.
        let chk = bf_assets::skeleton::decode_skeleton(&bf_assets::Resource { id: new, class: nr.class, name: nr.name.clone(), body: nr.body.clone() })?;
        let same = chk.bones.len() == sk.bones.len()
            && chk.bones.iter().zip(&sk.bones).all(|(c, o)| c.name == *ren.get(&o.name).unwrap_or(&o.name) && c.parent == o.parent && (c.local_translation - o.local_translation).length() < 1e-6)
            && chk.root_default.abs_diff_eq(sk.root_default, 1e-6);
        if !same {
            return Err(format!("{}: renamed skeleton does not read back", rec.name));
        }
        self.db.records.push(nr);
        // The unrenamed copy stays only if something else still uses it.
        if !self.db.records.iter().any(|r| r.id != id && (count_u64(&r.body, id) > 0 || count_u64(&r.prefix, id) > 0)) {
            self.db.records.remove(ri);
        }
        Ok(new)
    }

    fn trimmed_addon(&mut self, addon: u64, need: &HashSet<u32>) -> Result<(u64, Vec<u32>), String> {
        let root = self.locate(addon)?;
        let rec = self.loc.files[&root].find(addon).ok_or("addon record missing")?.clone();
        let res = bf_assets::Resource { id: rec.id, class: rec.class, name: rec.name.clone(), body: rec.body.clone() };
        let sk = bf_assets::skeleton::decode_skeleton(&res)?;
        let b = &rec.body;
        let pat = SKELETON_BONE.to_le_bytes();
        let mut heads = Vec::new();
        let mut o = 21usize;
        while o + 4 <= b.len() {
            if b[o..o + 4] == pat && o >= 9 && b[o - 9] == 0 {
                heads.push(o);
            }
            o += 1;
        }
        if heads.len() != sk.bones.len() {
            return Err(format!("{}: {} bone headers, {} bones", rec.name, heads.len(), sk.bones.len()));
        }
        // End of the last bone = start of `ObjectPtr RootBone` (tag 2 + root bone id) followed
        // by a finite position and a unit quaternion (same rule as bf_assets find_root_default).
        let root_i = sk.bones.iter().position(|x| x.parent.is_none()).ok_or("addon has no root bone")?;
        let mut rp = [0u8; 9];
        rp[0] = 2;
        rp[1..].copy_from_slice(&sk.bones[root_i].object_id.to_le_bytes());
        let last = *heads.last().unwrap();
        let mut tail = None;
        let mut o = last + 4;
        while o + 9 + 32 <= b.len() {
            if b[o..o + 9] == rp {
                let f: Vec<f32> = (0..8).map(|i| f32::from_le_bytes(b[o + 9 + 4 * i..o + 13 + 4 * i].try_into().unwrap())).collect();
                let ql = (f[4] * f[4] + f[5] * f[5] + f[6] * f[6] + f[7] * f[7]).sqrt();
                if f.iter().all(|v| v.is_finite() && v.abs() < 1e4) && (ql - 1.0).abs() < 1e-3 {
                    tail = Some(o);
                    break;
                }
            }
            o += 1;
        }
        let tail = tail.ok_or_else(|| format!("{}: RootBone field not found", rec.name))?;
        if std::env::var_os("AC4OS_DEBUG").is_some() {
            eprintln!("[trim] {} bones {} tail {} bytes: {:02x?}", rec.name, sk.bones.len(), b.len() - tail, &b[tail..]);
            let (s0, s1) = (heads[0] - 9, heads[1] - 9);
            eprintln!("[trim] bone0 {} bytes: {:02x?}", s1 - s0, &b[s0..s1]);
        }
        let slice = |i: usize| -> (usize, usize) { (heads[i] - 9, if i + 1 < heads.len() { heads[i + 1] - 9 } else { tail }) };
        let obj_index: HashMap<u64, usize> = sk.bones.iter().enumerate().map(|(i, x)| (x.object_id, i)).collect();
        let mut keep = vec![false; sk.bones.len()];
        let mut stack: Vec<usize> = sk.bones.iter().enumerate().filter(|(_, x)| need.contains(&x.name)).map(|(i, _)| i).collect();
        stack.push(root_i);
        while let Some(i) = stack.pop() {
            if keep[i] {
                continue;
            }
            keep[i] = true;
            if let Some(p) = sk.bones[i].parent {
                stack.push(p);
            }
            let (s0, s1) = slice(i);
            for w in b[s0 + 9..s1].windows(8) {
                let v = u64::from_le_bytes(w.try_into().unwrap());
                if let Some(&j) = obj_index.get(&v) {
                    stack.push(j);
                }
            }
        }
        let kept: Vec<usize> = (0..sk.bones.len()).filter(|&i| keep[i]).collect();
        // Each bone ends with `u8 index, u8 descendants` (docs AC4-MODELS.md §4 calls the
        // last byte `children`; on bytes it is the whole subtree size). Check that
        // layout on the source before renumbering, so a wrong guess fails the export.
        // `children` counts all descendants (bone 0 of a 43-bone addon stores 42).
        let descendants = |set: &dyn Fn(usize) -> bool, i: usize| -> usize {
            (0..sk.bones.len())
                .filter(|&j| set(j) && j != i && {
                    let mut p = sk.bones[j].parent;
                    while let Some(q) = p {
                        if q == i {
                            break;
                        }
                        p = sk.bones[q].parent;
                    }
                    p == Some(i)
                })
                .count()
        };
        for i in 0..sk.bones.len() {
            let (_, s1) = slice(i);
            let kids = descendants(&|_| true, i);
            if b[s1 - 2] as usize != i || b[s1 - 1] as usize != kids {
                return Err(format!("{}: bone {i} trailer is ({}, {}), expected ({i}, {kids})", rec.name, b[s1 - 2], b[s1 - 1]));
            }
        }
        let mut body = b[..21].to_vec();
        body[17..21].copy_from_slice(&(kept.len() as u32).to_le_bytes());
        for (ni, &i) in kept.iter().enumerate() {
            let (s0, s1) = slice(i);
            body.extend_from_slice(&b[s0..s1]);
            let kids = descendants(&|j| keep[j], i);
            let l = body.len();
            body[l - 2] = ni as u8;
            body[l - 1] = kids as u8;
        }
        body.extend_from_slice(&b[tail..]);
        let new = self.new_id(addon, "trim");
        let mut map: Vec<(u64, u64)> = vec![(addon, new)];
        for &i in &kept {
            let bo = sk.bones[i].object_id;
            map.push((bo, self.new_id(bo, "bone")));
        }
        let mut nr = rec.clone();
        nr.body = body;
        for (a, c) in &map {
            replace_u64(&mut nr.body, *a, *c);
            replace_u64(&mut nr.prefix, *a, *c);
        }
        nr.id = new;
        // Oracle: the copy decodes, with exactly the kept bones (names, parents by name, locals).
        let chk = bf_assets::skeleton::decode_skeleton(&bf_assets::Resource { id: new, class: nr.class, name: nr.name.clone(), body: nr.body.clone() })?;
        let same = chk.bones.len() == kept.len()
            && chk.bones.iter().zip(&kept).all(|(c, &i)| {
                let o = &sk.bones[i];
                c.name == o.name
                    && c.parent.map(|p| chk.bones[p].name) == o.parent.map(|p| sk.bones[p].name)
                    && (c.local_translation - o.local_translation).length() < 1e-6
            })
            && chk.root_default.abs_diff_eq(sk.root_default, 1e-6);
        if !same {
            return Err(format!("{}: trimmed skeleton does not read back", rec.name));
        }
        self.db.records.push(nr);
        Ok((new, kept.iter().map(|&i| sk.bones[i].name).collect()))
    }

    fn own_texture(&mut self, mat_orig: u64, mat_db: u64, tex: u64) -> Result<u64, String> {
        let t = self.memo.get(&tex).copied().unwrap_or(tex);
        if self.in_db(t) && !self.is_root(t) {
            return Ok(t);
        }
        // A shared texture: copy it in and point the material (and its in-DB sets) at the copy.
        let n = self.import(tex, &[])?;
        let mut sets: Vec<u64> = Vec::new();
        if let Some(r) = self.db.find_mut(mat_db) {
            replace_u64(&mut r.body, tex, n);
            let body = r.body.clone();
            for w in body.windows(8) {
                sets.push(u64::from_le_bytes(w.try_into().unwrap()));
            }
        }
        for s in sets {
            if let Some(r) = self.db.records.iter_mut().find(|r| r.id == s && r.class == material::TEXTURE_SET) {
                replace_u64(&mut r.body, tex, n);
            }
        }
        // Texture sets that are datafile roots elsewhere and hold the texture: copy them in.
        let m = self.lib.material(mat_orig).ok();
        if let Some(m) = m {
            let mut ext: Vec<u64> = m.texture_set.into_iter().collect();
            ext.extend(m.selectors.iter().filter_map(|s| s.texture_set));
            for s in ext {
                if self.in_db(s) {
                    continue;
                }
                let body = self.lib.get(s).map(|r| r.body.clone()).unwrap_or_default();
                if count_u64(&body, tex) > 0 {
                    let ns = self.import(s, &[(tex, n)])?;
                    if let Some(r) = self.db.find_mut(mat_db) {
                        replace_u64(&mut r.body, s, ns);
                    }
                }
            }
        }
        Ok(n)
    }
}

/// Export `p` to `<out_root>/Mods/<name>/DataPC_<name>.forge`: one datafile, the base
/// outfit's builder, with every edit applied and borrowed objects copied in. Then verify by
/// composing the outfit again with the new forge mounted in front of retail.
pub fn export(game_dir: &Path, p: &Project, out_root: &Path) -> Result<ExportReport, String> {
    let name: String = p.name.chars().filter(|c| c.is_ascii_alphanumeric()).collect();
    if name.is_empty() {
        return Err("give the mod a name (letters and digits)".into());
    }
    // A failed export must not leave the previous forge behind for Install.
    let stale = out_root.join("Mods").join(&name);
    if stale.exists() {
        std::fs::remove_dir_all(&stale).map_err(|e| format!("{}: {e}", stale.display()))?;
    }
    let install = open_install(game_dir, None)?;
    let mut lib = Library::new(&install);
    let base = compose(&mut lib, &p.base_outfit)?;
    let mut src_models: HashMap<String, Model> = HashMap::new();
    for a in &p.adds {
        if !src_models.contains_key(&a.outfit) {
            src_models.insert(a.outfit.clone(), compose(&mut lib, &a.outfit)?);
        }
    }
    // Load every material / texture / set the edits name, so the locator sees their datafiles.
    for mid_s in p.materials.keys() {
        let mid = unhex(mid_s)?;
        let _ = lib.material_maps(mid);
    }
    let loc = Locator::build(&mut lib)?;
    let (builder_id, builder_name, builder_type) = {
        let (_, e) = install.entry_by_name(&p.base_outfit).ok_or("base outfit not found")?;
        (e.file_id, e.name.clone(), e.type_hash)
    };
    let db = loc.files.get(&builder_id).cloned().ok_or("builder datafile not read")?;
    let orig_db = db.clone();
    let mut ex = Exporter { lib, loc, db, tag: format!("AC4OS_{name}"), used_ids: HashSet::new(), memo: HashMap::new(), notes: Vec::new() };

    // ---- material edits ----
    // (original material, material in the builder datafile)
    let mut mat_map: Vec<(u64, u64)> = Vec::new();
    for (mid_s, edit) in &p.materials {
        let mid = unhex(mid_s)?;
        let has_params = !edit.params.is_empty();
        let has_layers = !edit.layers.is_empty();
        let has_shine = (edit.shine - 1.0).abs() > 1e-3;
        if !has_params && !has_layers && !has_shine {
            continue;
        }
        let maps = ex.lib.material_maps(mid)?;
        let mt = if ex.in_db(mid) && !ex.is_root(mid) { mid } else { ex.import(mid, &[])? };
        if mt != mid {
            ex.notes.push(format!("{}: shared material, copied into this outfit", ex.lib.name_of(mid)));
        }
        if has_layers {
            let d = maps.diffuse.ok_or("material has no diffuse map")?;
            let dt = ex.own_texture(mid, mt, d)?;
            let layers = edit.layers.clone();
            ex.edit_texture(dt, &move |rgba| recolor::apply_rgba(&layers, rgba))?;
        }
        if has_shine {
            let s = maps.specular.ok_or("material has no specular map")?;
            let st = ex.own_texture(mid, mt, s)?;
            let k = edit.shine;
            ex.edit_texture(st, &move |rgba| recolor::scale_rgba(k, rgba))?;
        }
        if has_params {
            let r = ex.db.find_mut(mt).unwrap();
            let found = material_params(&r.body);
            for (k, v) in &edit.params {
                let key = u32::from_str_radix(k, 16).map_err(|e| e.to_string())?;
                let (_, at, n) = found.iter().find(|x| x.0 == key).ok_or_else(|| format!("parameter {k} not in the material"))?;
                for i in 0..(*n).min(v.len()) {
                    r.body[at + 4 * i..at + 4 * i + 4].copy_from_slice(&v[i].to_le_bytes());
                }
            }
        }
        mat_map.push((mid, mt));
    }
    let mat_swaps: Vec<(u64, u64)> = mat_map.iter().copied().filter(|(a, b)| a != b).collect();

    // ---- base parts: visuals outside the builder whose own materials were copied ----
    let mut obj_swaps: Vec<(u64, u64)> = Vec::new();
    if !mat_swaps.is_empty() {
        for part in &base.parts {
            let key = part_key(part);
            if obj_swaps.iter().any(|(a, _)| *a == key) || ex.in_db(key) {
                continue;
            }
            let n = ex.visual_with_map(key, &mat_swaps)?;
            if n != key {
                obj_swaps.push((key, n));
            }
        }
    }
    // Apply material and visual swaps across the builder datafile (cells, solvers, meshes).
    let mut swaps = mat_swaps.clone();
    swaps.extend(obj_swaps.iter().copied());
    let protect: HashSet<u64> = swaps.iter().map(|x| x.1).collect();
    for r in &mut ex.db.records {
        if protect.contains(&r.id) {
            continue;
        }
        for (a, b) in &swaps {
            replace_u64(&mut r.body, *a, *b);
        }
    }

    // ---- removes ----
    let removes: Vec<u64> = p.removes.iter().map(|s| unhex(s)).collect::<Result<_, _>>()?;
    for key in &removes {
        let mut hits = 0;
        for r in &mut ex.db.records {
            if r.class != BUILD_TABLE && r.class != ENTITY_BUILDER {
                continue;
            }
            let Ok(s) = tables::spans(&r.body) else { continue };
            for row in &s.rows {
                for c in &row.cells {
                    if c.ref_id == *key {
                        tables::null_cell(&mut r.body, c);
                        hits += 1;
                    }
                }
            }
        }
        if hits == 0 {
            return Err(format!("{} is placed by the shared base entity, not by this outfit's tables, so it can't be removed", ex.lib.name_of(*key)));
        }
        ex.notes.push(format!("removed {} ({hits} cells)", ex.lib.name_of(*key)));
    }

    // ---- adds ----
    let mut skel_have: HashSet<u32> = base.skeleton.as_ref().map(|s| s.bones.iter().map(|b| b.name).collect()).unwrap_or_default();
    let mut add_cells: Vec<(u64, u32, String)> = Vec::new();
    let mut addon_need: BTreeMap<u64, (HashSet<u32>, Vec<String>)> = BTreeMap::new();
    for a in &p.adds {
        let sm = src_models[&a.outfit].clone();
        let key = unhex(&a.key)?;
        let part = sm.parts.iter().find(|q| part_key(q) == key).ok_or_else(|| format!("{} has no piece {}", a.outfit, a.key))?.clone();
        let mesh = ex.lib.mesh(part.drawn_mesh_id)?;
        // The mesh's own material ids -> the source outfit's resolved materials (edited copy
        // when edited), reachable from the builder datafile.
        let mut pm: Vec<(u64, u64)> = Vec::new();
        for (sub, &real) in mesh.submeshes.iter().zip(&part.materials) {
            let fin = match mat_map.iter().find(|(a, _)| *a == real) {
                Some(x) => x.1,
                None => ex.reachable(real)?,
            };
            if sub.material != fin && !pm.iter().any(|(a, _)| *a == sub.material) {
                pm.push((sub.material, fin));
            }
        }
        let mut obj = ex.visual_with_map(key, &pm)?;
        let cls = ex.lib.class_of(key).unwrap_or(MESH);
        // Bones the base lacks: pin them to the nearest bone it has (adding a skeleton crashes
        // the game, see below). AC4OS_KEEP_EXTRA_BONES=1 keeps the old add-a-skeleton path.
        let rigid = std::env::var_os("AC4OS_KEEP_EXTRA_BONES").is_none();
        if rigid && mesh.bones.iter().any(|b| !skel_have.contains(&b.bone_id)) {
            let ss = sm.skeleton.as_ref().ok_or("source outfit has no skeleton")?;
            let mut nn = Vec::new();
            obj = ex.rebind_rigid(obj, ss, &skel_have, &mut nn)?;
            ex.notes.extend(nn);
            add_cells.push((obj, cls, mesh.name.clone()));
            continue;
        }
        add_cells.push((obj, cls, mesh.name.clone()));
        if let Some(ss) = &sm.skeleton {
            for b in &mesh.bones {
                if skel_have.contains(&b.bone_id) {
                    continue;
                }
                if let Some(i) = ss.index_of(b.bone_id) {
                    let src = ss.source[i];
                    if src > 0 {
                        let e = addon_need.entry(ss.addons[src - 1]).or_insert_with(|| (HashSet::new(), Vec::new()));
                        e.0.insert(b.bone_id);
                        if !e.1.contains(&mesh.name) {
                            e.1.push(mesh.name.clone());
                        }
                    }
                }
            }
        }
    }
    // Pieces that bring a skeleton the outfit lacks crash the game on load (seven in-game
    // runs on 2026-12-14, every fix tried still crashed under sub_442290 / sub_4564C0;
    // cause not found). Refuse them unless AC4OS_ALLOW_NEW_SKELETON is set for testing.
    if !addon_need.is_empty() && std::env::var_os("AC4OS_ALLOW_NEW_SKELETON").is_none() {
        let mut who: Vec<String> = Vec::new();
        for (addon, (_, users)) in &addon_need {
            who.push(format!("{} (needs {})", users.join(", ").replace("CHR_P_EdwardKenway_", ""), ex.lib.name_of(*addon).replace("Addon_CHR_P_Edward_", "")));
        }
        return Err(format!(
            "these pieces need bones this outfit doesn't have, and outfits with extra bones added crash the game for now: {}. Pick pieces from outfits that share this outfit's bones, or use the other outfit as the base.",
            who.join("; ")
        ));
    }
    let base_bones = skel_have.len();
    let mut bone_bill: Vec<String> = Vec::new();
    // Only the bones the added pieces use (see trimmed_addon: the game's 255-bone limit).
    // Whole retail addons unless AC4OS_TRIM is set: trimmed addons read back in our decoder
    // but froze the game on world load (2026-12-14, crash in the allocator under
    // sub_442290); the cause is not found yet, so they stay experimental.
    let trim = std::env::var_os("AC4OS_TRIM").is_some();
    let mut added_addons: Vec<(u64, u64)> = Vec::new();
    for (addon, (need, users)) in addon_need {
        let (n, names) = if trim {
            ex.trimmed_addon(addon, &need)?
        } else {
            let names: Vec<u32> = ex.lib.skeleton(addon)?.bones.iter().map(|b| b.name).collect();
            (ex.reachable(addon)?, names)
        };
        let fresh = names.iter().filter(|x| !skel_have.contains(x)).count();
        skel_have.extend(names);
        ex.notes.push(format!("{}: {} bones of skeleton {} ({} new)", users.join(", "), need.len(), ex.lib.name_of(addon), fresh));
        bone_bill.push(format!("{} +{fresh}", users.join(" + ")));
        add_cells.push((n, SKELETON, ex.lib.name_of(addon)));
        added_addons.push((addon, n));
    }
    // No bone name twice. sub_449E80 merges an addon bone only under a composed parent
    // that has a child of the same name; otherwise it inserts the bone with its subtree,
    // even when the name exists elsewhere. Templar's coat bones 0xb9411422 / 0x84ec0b66
    // hang under 0x630b6a55, the Kenway body's under Hips, so Default + Templar body
    // composed both twice. Retail outfits never do (Default 215, Templar 231: 0 repeats);
    // the game's per-bone tables are keyed by name (sub_4564C0: S+56[i] =
    // sub_43AF00(name)), and that outfit crashed in sub_759250 at the intro (2026-12-14).
    // The added addon's copies get new names, in it and in the added meshes.
    if !trim && !added_addons.is_empty() {
        if let Some(bsk) = base.skeleton.clone() {
            let base_sk = ex.lib.skeleton(bsk.base)?;
            let mut order = Vec::new();
            for &a in &bsk.addons {
                order.push(ex.lib.skeleton(a)?);
            }
            for &(orig, _) in &added_addons {
                order.push(ex.lib.skeleton(orig)?);
            }
            let names = engine_compose(&base_sk, &order);
            let mut seen: HashMap<u32, usize> = HashMap::new();
            for n in &names {
                *seen.entry(*n).or_default() += 1;
            }
            let dup: HashSet<u32> = seen.iter().filter(|(_, c)| **c > 1).map(|(n, _)| *n).collect();
            if !dup.is_empty() {
                let mut taken: HashSet<u32> = names.iter().copied().collect();
                let mut ren: HashMap<u32, u32> = HashMap::new();
                for &(orig, in_db) in added_addons.clone().iter() {
                    let sk = ex.lib.skeleton(orig)?;
                    let mine: Vec<u32> = sk.bones.iter().map(|b| b.name).filter(|n| dup.contains(n)).collect();
                    if mine.is_empty() {
                        continue;
                    }
                    for &n in &mine {
                        if !ren.contains_key(&n) {
                            let mut salt = 0u32;
                            let nn = loop {
                                let mut k = b"AC4OS_bone".to_vec();
                                k.extend_from_slice(&n.to_le_bytes());
                                k.extend_from_slice(&salt.to_le_bytes());
                                let c = fnv(&k) as u32;
                                if c != 0 && !taken.contains(&c) {
                                    break c;
                                }
                                salt += 1;
                            };
                            taken.insert(nn);
                            ren.insert(n, nn);
                        }
                    }
                    let new_sk = ex.rename_skeleton_bones(in_db, &ren)?;
                    for c in add_cells.iter_mut() {
                        if c.0 == in_db {
                            c.0 = new_sk;
                        }
                    }
                    ex.notes.push(format!(
                        "{}: renamed {} bone(s) that the outfit already has under another parent ({})",
                        ex.lib.name_of(orig),
                        mine.len(),
                        mine.iter().map(|n| hashes::name(*n)).collect::<Vec<_>>().join(", ")
                    ));
                }
                // Added meshes bind by name: point them at the renamed bones.
                let orig_ids: HashSet<u64> = orig_db.records.iter().map(|r| r.id).collect();
                let mut patched = 0;
                for ri in 0..ex.db.records.len() {
                    if ex.db.records[ri].class != MESH || orig_ids.contains(&ex.db.records[ri].id) {
                        continue;
                    }
                    let r = &ex.db.records[ri];
                    let res = bf_assets::Resource { id: r.id, class: r.class, name: r.name.clone(), body: r.body.clone() };
                    let before = mesh::decode_mesh(&res)?;
                    if !before.bones.iter().any(|b| ren.contains_key(&b.bone_id)) {
                        continue;
                    }
                    // Mesh body: u32 Category, u8 Generated, u32 0 SubMeshes, u32 n Bones at 26,
                    // then n x 48 bytes {MeshBone u64+u32, PackedOrthonormalMatrix u64+u32, 20 bytes, u32 BoneID}.
                    let mut body = r.body.clone();
                    let n = u32::from_le_bytes(body[22..26].try_into().unwrap()) as usize;
                    if n != before.bones.len() {
                        return Err(format!("{}: bone count at 22 is {n}, decoder says {}", r.name, before.bones.len()));
                    }
                    for k in 0..n {
                        let o = 26 + 48 * k + 44;
                        let v = u32::from_le_bytes(body[o..o + 4].try_into().unwrap());
                        if v != before.bones[k].bone_id {
                            return Err(format!("{}: bone {k} id not at {o:#x}", r.name));
                        }
                        if let Some(&nn) = ren.get(&v) {
                            body[o..o + 4].copy_from_slice(&nn.to_le_bytes());
                        }
                    }
                    let after = mesh::decode_mesh(&bf_assets::Resource { id: r.id, class: r.class, name: r.name.clone(), body: body.clone() })?;
                    let ok = after.submeshes.iter().zip(&before.submeshes).all(|(a, b)| a.positions == b.positions && a.indices == b.indices)
                        && after.bones.iter().zip(&before.bones).all(|(a, b)| a.bone_id == *ren.get(&b.bone_id).unwrap_or(&b.bone_id));
                    if !ok {
                        return Err(format!("{}: bone rename did not read back", r.name));
                    }
                    ex.db.records[ri].body = body;
                    patched += 1;
                }
                // A renamed bone used by an added mesh that is not a copy here would bind
                // to the wrong bone: refuse rather than export it.
                for a in &p.adds {
                    let key = unhex(&a.key)?;
                    let m = ex.lib.mesh(src_models[&a.outfit].parts.iter().find(|q| part_key(q) == key).unwrap().drawn_mesh_id)?;
                    if m.bones.iter().any(|b| ren.contains_key(&b.bone_id)) && patched == 0 {
                        return Err(format!("{} uses renamed bones but no copy of it was made", m.name));
                    }
                }
                ex.notes.push(format!("{patched} added mesh(es) re-pointed to the renamed bones"));
            }
        }
    }
    if skel_have.len() > MAX_BONES {
        return Err(format!(
            "this outfit would have {} bones; the game allows {MAX_BONES} (more freezes it on load). Base outfit {base_bones}; added pieces: {}. Leave out one of those pieces.",
            skel_have.len(),
            bone_bill.join("; ").replace("CHR_P_EdwardKenway_", "")
        ));
    }
    if !add_cells.is_empty() {
        // The outfit's piece table: the BuildTable in the builder datafile with the most
        // plain Mesh / LODSelector / Skeleton reference cells.
        let mut best: Option<(usize, usize)> = None;
        for (ri, r) in ex.db.records.iter().enumerate() {
            if r.class != BUILD_TABLE {
                continue;
            }
            let Ok(s) = tables::spans(&r.body) else { continue };
            let plain: HashSet<u32> = s.columns.iter().filter(|c| c.nodes == 0).map(|c| c.index).collect();
            let score = s.rows.iter().flat_map(|row| &row.cells).filter(|c| plain.contains(&c.index) && matches!(c.data_type, MESH | LOD_SELECTOR | SKELETON) && c.ref_id != 0 && (c.ty >> 16) & 0xFF == 0x1C).count();
            if score > 0 && best.is_none_or(|b| score > b.1) {
                best = Some((ri, score));
            }
        }
        let (ri, _) = best.ok_or("this outfit has no piece table to add to")?;
        ex.notes.push(format!("pieces added to table {}", ex.db.records[ri].name));
        for (obj, cls, _) in &add_cells {
            let body = ex.db.records[ri].body.clone();
            let s = tables::spans(&body)?;
            let plain: HashSet<u32> = s.columns.iter().filter(|c| c.nodes == 0).map(|c| c.index).collect();
            let col_t = s.columns.iter().find(|c| c.nodes == 0).ok_or("no plain column")?.clone();
            let cell_t = s.rows.iter().flat_map(|r| &r.cells).find(|c| plain.contains(&c.index) && (c.ty >> 16) & 0xFF == 0x1C && c.ref_id != 0).ok_or("no reference cell to copy")?.clone();
            let index = s.columns.iter().map(|c| c.index).max().unwrap_or(0) + 1;
            let col_id = ex.new_id(*obj, "col");
            let path_id = ex.new_id(*obj, "path");
            // Prefer a retail column + cell of the same class (any table of this outfit): a
            // column carries its value class (Skeleton 0x24aecb7c vs LODSelector 0xec6ac357
            // at +68) and skeleton cells use policy byte 0, mesh cells 1. A Skeleton cell
            // under a LODSelector column (copied from a mesh column) crashed the game.
            let table_id = ex.db.records[ri].id;
            let mut exact: Option<(Vec<u8>, Vec<u8>)> = None;
            for r in &ex.db.records {
                if r.class != BUILD_TABLE || exact.is_some() {
                    continue;
                }
                let Ok(ts) = tables::spans(&r.body) else { continue };
                for row in &ts.rows {
                    for c in &row.cells {
                        if c.data_type == *cls && (c.ty >> 16) & 0xFF == 0x1C && c.ref_id != 0 {
                            if let Some(col) = ts.columns.iter().find(|k| k.index == c.index && k.nodes == 0) {
                                if exact.is_none() {
                                    // The column names its table (Reference at +50): point it at ours.
                                    let mut cb = r.body[col.span.clone()].to_vec();
                                    replace_u64(&mut cb, r.id, table_id);
                                    exact = Some((cb, r.body[c.span.clone()].to_vec()));
                                }
                            }
                        }
                    }
                }
            }
            let mut nb = match &exact {
                Some((cb, ce)) => tables::add_piece_with(&body, &s, &col_t, cb, ce, col_id, index, *obj, *cls, true)?,
                None => tables::add_piece(&body, &s, &col_t, &body[cell_t.span.clone()], col_id, index, *obj, *cls)?,
            };
            let col_at = s.columns_end;
            nb[col_at + 16..col_at + 24].copy_from_slice(&path_id.to_le_bytes());
            ex.db.records[ri].body = nb;
        }
    }

    // ---- write: the one overridden builder datafile ----
    // The prefetch block lists other datafile roots to load first: `u16 0, u16 n,
    // n x {u64 id, 01 00 00}`, ids ascending. Retail lists nearly every external root it
    // references (Default 71/71; TemplarArmor 44 of 45, not its Holster). Keep the retail
    // list, add the roots this export newly references, drop the ones no longer referenced.
    {
        let externals = |d: &Datafile, lib: &Library| -> std::collections::BTreeSet<u64> {
            let own: HashSet<u64> = d.records.iter().map(|r| r.id).collect();
            let mut ext = std::collections::BTreeSet::new();
            for r in &d.records {
                for b in [&r.prefix, &r.body] {
                    for w in b.windows(8) {
                        let v = u64::from_le_bytes(w.try_into().unwrap());
                        if v > 0xFFFF && !own.contains(&v) && lib.install.entry_by_id(v).is_some() {
                            ext.insert(v);
                        }
                    }
                }
            }
            ext
        };
        let before = externals(&orig_db, &ex.lib);
        let now = externals(&ex.db, &ex.lib);
        let old = ex.db.prefetch.clone();
        let n_old = if old.len() >= 4 { u16::from_le_bytes([old[2], old[3]]) as usize } else { 0 };
        let mut list: std::collections::BTreeSet<u64> = (0..n_old).filter_map(|i| old.get(4 + 11 * i..12 + 11 * i)).map(|b| u64::from_le_bytes(b.try_into().unwrap())).collect();
        let dropped: Vec<u64> = list.iter().copied().filter(|v| before.contains(v) && !now.contains(v)).collect();
        for v in &dropped {
            list.remove(v);
        }
        let added: Vec<u64> = now.difference(&before).copied().collect();
        list.extend(added.iter().copied());
        if !added.is_empty() || !dropped.is_empty() {
            let mut pf = vec![0u8, 0];
            pf.extend_from_slice(&(list.len() as u16).to_le_bytes());
            for v in &list {
                pf.extend_from_slice(&v.to_le_bytes());
                pf.extend_from_slice(&[1, 0, 0]);
            }
            ex.notes.push(format!("prefetch list: +{} -{} ({} -> {})", added.len(), dropped.len(), n_old, list.len()));
            ex.db.prefetch = pf;
        }
    }
    let stored = ex.db.serialize();
    // Round-trip oracle: the retail reader parses what we wrote, record for record.
    let back = bf_assets::container::read_datafile(&stored)?;
    if back.len() != ex.db.records.len() || back.iter().zip(&ex.db.records).any(|(a, b)| a.id != b.id || a.body != b.body) {
        return Err("datafile round trip mismatch".into());
    }
    let dir = out_root.join("Mods").join(&name);
    let forge = dir.join(format!("DataPC_{name}.forge"));
    let stored_copy = stored.clone();
    let bytes = write_forge(&forge, game_dir, &[OutEntry { file_id: builder_id, type_hash: builder_type, name: builder_name.clone(), stored }])?;
    std::fs::write(dir.join(format!("{name}.ac4outfit.json")), serde_json::to_vec_pretty(p).unwrap()).map_err(|e| e.to_string())?;
    let mut rep = ExportReport {
        forge: forge.display().to_string(),
        bytes,
        datafiles: vec![format!("{builder_id:#x} {builder_name} ({} records)", ex.db.records.len())],
        notes: std::mem::take(&mut ex.notes),
        ..Default::default()
    };
    drop(ex);
    verify(game_dir, p, &forge, &mat_map, &add_cells, &mut rep)?;
    rep.ok = rep.checks.iter().all(|c| c.1);
    if rep.ok && p.new_slot {
        // The checks ran on the override build; now wrap the same builder as a new slot.
        let r = new_slot(game_dir, &name, &forge, &stored_copy, builder_id, builder_type, &builder_name, &p.slot_title, &p.slot_desc, &mut rep);
        rep.checks.push(("new outfit slot: package, add-on and menu entry written and read back".into(), r.is_ok()));
        if let Err(e) = r {
            rep.notes.push(format!("new slot failed: {e}"));
        }
        rep.ok = rep.checks.iter().all(|c| c.1);
    }
    if !rep.ok {
        // Never leave a forge that failed its checks where Install would pick it up.
        let _ = std::fs::rename(&forge, forge.with_extension("forge.failed"));
        rep.notes.push("checks failed: the forge was renamed to .forge.failed and will not be installed".into());
    }
    Ok(rep)
}

#[allow(clippy::too_many_arguments)]
fn new_slot(game_dir: &Path, name: &str, forge: &Path, stored: &[u8], builder_id: u64, builder_type: u32, builder_name: &str, title: &str, desc: &str, rep: &mut ExportReport) -> Result<(), String> {
    let inst = open_install(game_dir, None)?;
    let (f, e) = inst.entry_by_id(crate::slot::BOOTSTRAP).ok_or("GameBootstrap not found")?;
    let boot = Datafile::parse(&f.read_raw(e)?)?;
    let dlc = bf_assets::Forge::open(&game_dir.join("dlc_8").join("DataPC_8_dlc.forge"))?;
    let me = dlc.entries.iter().find(|e| e.file_id == 16).ok_or("dlc_8 has no GlobalMetaFile")?;
    let dlc_meta = dlc.read_raw(me)?;
    let builder = Datafile::parse(stored)?;
    let mut used: HashSet<u64> = builder.records.iter().map(|r| r.id).collect();
    let mut fresh = |old: u64| -> u64 {
        let mut salt = 0u32;
        loop {
            let mut k = format!("slot-{name}").into_bytes();
            k.extend_from_slice(&old.to_le_bytes());
            k.extend_from_slice(&salt.to_le_bytes());
            let id = NEW_ID_BASE | (fnv(&k) & 0x0000_003F_FFFF_FFFF);
            if used.insert(id) && inst.entry_by_id(id).is_none() && boot.find(id).is_none() {
                return id;
            }
            salt += 1;
        }
    };
    let slot = crate::slot::build(name, &boot, &builder, builder_id, builder_type, builder_name, &dlc_meta, title, desc, &mut fresh)?;
    let bytes = crate::forgeout::write_forge_meta(forge, game_dir, &slot.entries, Some(&slot.meta))?;
    rep.bytes = bytes;
    // AC4Outfits.asi reads this list and clears the item's runtime lock (see slot.rs).
    let list = forge.with_file_name("AC4Outfit.txt");
    let mut txt = format!("# AC4 Outfit Studio: outfit items AC4Outfits.asi unlocks and registers (item name builder template-builder)\n{:#x} {name} {:#x} {builder_id:#x}\n", slot.item_id, slot.builder_id);
    if !slot.texts.is_empty() {
        txt.push_str("# menu texts AC4Outfits.asi serves: text <localization id> <UTF-8 text, \\n = new line>\n");
        for (id, t) in &slot.texts {
            txt.push_str(&format!("text {id:#x} {}\n", t.replace('\r', "").replace('\n', "\\n")));
        }
    }
    std::fs::write(&list, txt).map_err(|e| format!("{}: {e}", list.display()))?;
    rep.notes.push(format!("unlock list: {}", list.display()));
    rep.datafiles = slot.entries.iter().map(|e| format!("{:#x} {}", e.file_id, e.name)).collect();
    rep.notes.extend(slot.notes);
    // read back: the forge lists the three datafiles and its meta names the package
    let back = bf_assets::Forge::open(forge)?;
    for e in &slot.entries {
        let be = back.entries.iter().find(|x| x.file_id == e.file_id).ok_or("entry missing after write")?;
        if back.read_raw(be)? != e.stored {
            return Err(format!("{}: bytes differ after write", e.name));
        }
    }
    Ok(())
}

fn verify(game_dir: &Path, p: &Project, forge: &Path, mat_map: &[(u64, u64)], adds: &[(u64, u32, String)], rep: &mut ExportReport) -> Result<(), String> {
    let inst = open_install(game_dir, Some(forge))?;
    let mut lib = Library::new(&inst);
    let m = compose(&mut lib, &p.base_outfit)?;
    let mats: HashSet<u64> = m.parts.iter().filter(|q| q.active).flat_map(|q| q.materials.iter().copied()).collect();
    rep.checks.push((format!("outfit composes from the mod forge: {} parts", m.parts.len()), !m.parts.is_empty()));
    // Bone count and repeated names the way the game merges (sub_449E80), not bf_assets compose.
    let mut nb = 0;
    let mut repeats: Vec<String> = Vec::new();
    if let Some(sk) = &m.skeleton {
        let base = lib.skeleton(sk.base)?;
        let mut adds = Vec::new();
        for &a in &sk.addons {
            adds.push(lib.skeleton(a)?);
        }
        let names = engine_compose(&base, &adds);
        nb = names.len();
        let mut seen = HashSet::new();
        for n in &names {
            if !seen.insert(*n) {
                repeats.push(hashes::name(*n));
            }
        }
    }
    rep.checks.push((format!("skeleton: {nb} bones (game limit {MAX_BONES})"), nb > 0 && nb <= MAX_BONES));
    rep.checks.push((
        if repeats.is_empty() { "no bone name appears twice in the skeleton".into() } else { format!("bone names appear twice: {}", repeats.join(", ")) },
        repeats.is_empty(),
    ));
    // Every bone a drawn mesh binds to exists in the composed skeleton.
    if let Some(sk) = &m.skeleton {
        let mut missing: Vec<String> = Vec::new();
        // Added pieces only: retail outfits already lack some tag bones (P_Sword_Tag on Default).
        let added: HashSet<u64> = p.adds.iter().filter_map(|a| unhex(&a.key).ok()).collect();
        for q in m.parts.iter().filter(|q| q.active && added.contains(&part_key(q))) {
            if let Some(me) = m.meshes.get(&q.drawn_mesh_id) {
                for b in &me.bones {
                    if sk.index_of(b.bone_id).is_none() && !missing.iter().any(|x| x.starts_with(&me.name)) {
                        missing.push(format!("{} bone {}", me.name, hashes::name(b.bone_id)));
                    }
                }
            }
        }
        rep.checks.push((if missing.is_empty() { "every added piece's bones are in the skeleton".into() } else { format!("bones missing: {}", missing.join(", ")) }, missing.is_empty()));
    }
    for (old, new) in mat_map {
        let name = lib.name_of(*old);
        let ok = if old == new { mats.contains(new) } else { mats.contains(new) && !mats.contains(old) };
        rep.checks.push((format!("{name}: outfit uses the edited material"), ok));
    }
    for k in &p.removes {
        let key = unhex(k)?;
        let name = lib.name_of(key);
        rep.checks.push((format!("{name}: removed"), !m.parts.iter().any(|q| part_key(q) == key)));
    }
    for (obj, cls, name) in adds {
        let ok = if *cls == SKELETON {
            m.addon_skeletons.contains(obj)
        } else {
            m.parts.iter().any(|q| q.active && (part_key(q) == *obj || m.meshes.get(&q.drawn_mesh_id).map(|x| x.name == *name).unwrap_or(false)))
        };
        rep.checks.push((format!("{name}: added"), ok));
    }
    // Recoloured textures differ from retail, and parameter values read back.
    let retail = open_install(game_dir, None)?;
    let mut rlib = Library::new(&retail);
    compose(&mut rlib, &p.base_outfit)?;
    for a in &p.adds {
        let _ = compose(&mut rlib, &a.outfit);
    }
    for (mid_s, edit) in &p.materials {
        let mid = unhex(mid_s)?;
        let Some(&(_, new)) = mat_map.iter().find(|x| x.0 == mid) else { continue };
        let body = lib.get(new).map(|r| r.body.clone()).unwrap_or_default();
        let found = material_params(&body);
        for (k, v) in &edit.params {
            let key = u32::from_str_radix(k, 16).unwrap_or(0);
            let ok = found.iter().find(|x| x.0 == key).map(|(_, at, n)| (0..*n).all(|i| f32::from_le_bytes(body[at + 4 * i..at + 4 * i + 4].try_into().unwrap()) == v[i])).unwrap_or(false);
            rep.checks.push((format!("{}: {} = {:?}", lib.name_of(new), hashes::name(key), v), ok));
        }
        if !edit.layers.is_empty() {
            let a = lib.material_maps(new)?.diffuse.and_then(|d| lib.texture(d).ok());
            let b = rlib.material_maps(mid)?.diffuse.and_then(|d| rlib.texture(d).ok());
            let ok = matches!((&a, &b), (Some(x), Some(y)) if x.data.len() == y.data.len() && x.data != y.data);
            rep.checks.push((format!("{}: diffuse recoloured (same size, new pixels)", lib.name_of(new)), ok));
        }
        if (edit.shine - 1.0).abs() > 1e-3 {
            let a = lib.material_maps(new)?.specular.and_then(|d| lib.texture(d).ok());
            let b = rlib.material_maps(mid)?.specular.and_then(|d| rlib.texture(d).ok());
            let ok = matches!((&a, &b), (Some(x), Some(y)) if x.data.len() == y.data.len() && x.data != y.data);
            rep.checks.push((format!("{}: specular scaled x{:.2} (same size, new pixels)", lib.name_of(new), edit.shine), ok));
        }
    }
    Ok(())
}

pub fn default_out_root() -> PathBuf {
    PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("out")
}

/// Bone count after the game merges `addons` into `base` the way AC4BFSP.exe sub_449E80
/// does (decompiled 2026-12-14): an addon is skipped when its root's name is not already
/// in the skeleton; otherwise its bones are walked in order, and a bone is merged only
/// when its parent was merged and that composed parent has a direct child with the same
/// name. Any other bone is inserted with its whole subtree as new bones, even when the
/// name exists elsewhere. (bf_assets `compose` dedupes by name everywhere and undercounts.)
pub fn engine_bone_count(base: &bf_assets::skeleton::Skeleton, addons: &[bf_assets::skeleton::Skeleton]) -> usize {
    engine_compose(base, addons).len()
}

/// Bone names of the composed skeleton, in the game's order (see engine_bone_count).
pub fn engine_compose(base: &bf_assets::skeleton::Skeleton, addons: &[bf_assets::skeleton::Skeleton]) -> Vec<u32> {
    // Composed skeleton kept in the game's order: pre-order, an inserted subtree goes at
    // the end of its parent's subtree (sub_449E80: insert at parent + descendants + 1),
    // and an addon root is looked up by name at its first occurrence.
    let mut names: Vec<u32> = base.bones.iter().map(|b| b.name).collect();
    let mut parent: Vec<Option<usize>> = base.bones.iter().map(|b| b.parent).collect();
    let under = |parent: &Vec<Option<usize>>, j: usize, i: usize| -> bool {
        let mut p = parent[j];
        while let Some(q) = p {
            if q == i {
                return true;
            }
            p = parent[q];
        }
        false
    };
    for a in addons {
        if a.bones.is_empty() {
            continue;
        }
        let Some(root_c) = names.iter().position(|&n| n == a.bones[0].name) else {
            if std::env::var_os("AC4OS_DEBUG").is_some() {
                eprintln!("[merge] {}: root {} not in skeleton, addon skipped", a.name, hashes::name(a.bones[0].name));
            }
            continue;
        };
        let n0 = names.len();
        let mut map: Vec<Option<usize>> = vec![None; a.bones.len()];
        map[0] = Some(root_c);
        let mut i = 1;
        while i < a.bones.len() {
            let b = &a.bones[i];
            let mut sub_end = i + 1;
            while sub_end < a.bones.len() && under(&a.bones.iter().map(|x| x.parent).collect(), sub_end, i) {
                sub_end += 1;
            }
            let Some(pc) = b.parent.and_then(|p| map[p]) else {
                i = sub_end;
                continue;
            };
            // direct children of pc, in order
            let mut c = pc + 1;
            let mut found = None;
            while c < names.len() && under(&parent, c, pc) {
                if parent[c] == Some(pc) && names[c] == b.name {
                    found = Some(c);
                    break;
                }
                c += 1;
            }
            if let Some(c) = found {
                map[i] = Some(c);
                i += 1;
                continue;
            }
            // insert addon subtree i..sub_end at the end of pc's subtree
            let mut pos = pc + 1;
            while pos < names.len() && under(&parent, pos, pc) {
                pos += 1;
            }
            let k = sub_end - i;
            for p in parent.iter_mut().flatten() {
                if *p >= pos {
                    *p += k;
                }
            }
            for m in map.iter_mut().flatten() {
                if *m >= pos {
                    *m += k;
                }
            }
            for t in 0..k {
                let ai = i + t;
                let par = if t == 0 { Some(pc) } else { a.bones[ai].parent.map(|p| pos + (p - i)) };
                names.insert(pos + t, a.bones[ai].name);
                parent.insert(pos + t, par);
            }
            i = sub_end;
        }
        if std::env::var_os("AC4OS_DEBUG").is_some() {
            eprintln!("[merge] {}: {} bones, root {} at {}, +{} -> {}", a.name, a.bones.len(), hashes::name(a.bones[0].name), root_c, names.len() - n0, names.len());
        }
    }
    names
}

/// Inverse of `mesh::unpack_packed_orthonormal`: j and k axes as i16 / 32767, translation as
/// three 21-bit fixed-point values / 8192 over two u32.
fn pack_orthonormal(m: &glam::Mat4) -> [u8; 20] {
    let mut p = [0u8; 20];
    let q = |v: f32| ((v.clamp(-1.0, 1.0) * 32767.0).round() as i16).to_le_bytes();
    let (j, k, t) = (m.y_axis, m.z_axis, m.w_axis);
    for (o, v) in [(0, j.x), (2, j.y), (4, j.z), (6, k.x), (8, k.y), (10, k.z)] {
        p[o..o + 2].copy_from_slice(&q(v));
    }
    let f = |v: f32| ((v * 8192.0).round() as i32 as u32) & 0x1F_FFFF;
    let (x, y, z) = (f(t.x), f(t.y), f(t.z));
    let a = x | (y << 21);
    let b = (y >> 11) | (z << 10);
    p[12..16].copy_from_slice(&a.to_le_bytes());
    p[16..20].copy_from_slice(&b.to_le_bytes());
    p
}
