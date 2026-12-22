//! AC4 Map Studio: a local web app (127.0.0.1 only) to edit existing places and install the result as a
//! Community Patches mod. Reads the retail forges, never writes them.
//!
//! `ac4map-studio [--game DIR] [--target DIR] [--port N] [--no-browser]`
//! `--game` is where the forges are read from, `--target` the game folder whose `Mods` gets the map.

mod setup;
mod share;
mod world;

use std::collections::HashMap;
use std::path::{Path, PathBuf};

use ac4map::modmap::{self, MapEdits};
use ac4map::{hashes::Dictionary, newmap};
use serde::{Deserialize, Serialize};
use serde_json::{json, Value};
use tiny_http::{Header, Method, Response, Server};
use world::World;

const INDEX: &str = include_str!("../web/index.html");
const APP: &str = include_str!("../web/app.js");
const LAND: &str = include_str!("../web/land.js");
const QUESTS: &str = include_str!("../web/quests.js");
const CSS: &str = include_str!("../web/style.css");
const THREE: &str = include_str!("../../../../outfit-studio/web/vendor/three.module.min.js");
const THREE_CORE: &str = include_str!("../../../../outfit-studio/web/vendor/three.core.min.js");
const ORBIT: &str = include_str!("../../../../outfit-studio/web/vendor/OrbitControls.js");

/// Hashes of every name known to the AC4Tweaker word list (`examples/knownhashes.rs`).
const KNOWN: &[u8] = include_bytes!("../data/known-hashes.bin");

/// What the page saves: the shareable edit list. Holds no game data.
#[derive(Serialize, Deserialize)]
struct Project {
    name: String,
    map: String,
    edits: MapEdits,
}

/// Page files come from the exe, or from AC4MAP_WEB_DIR while working on the page.
fn asset(rel: &str, embedded: &str) -> Vec<u8> {
    std::env::var_os("AC4MAP_WEB_DIR").and_then(|d| std::fs::read(Path::new(&d).join(rel)).ok()).unwrap_or_else(|| embedded.as_bytes().to_vec())
}

fn header(k: &str, v: &str) -> Header {
    Header::from_bytes(k.as_bytes(), v.as_bytes()).unwrap()
}

/// Query values here are only names and hex ids, so no percent-decoding is needed.
fn query(url: &str) -> HashMap<String, String> {
    url.split_once('?').map(|(_, q)| q.split('&').filter_map(|kv| kv.split_once('=')).map(|(k, v)| (k.into(), v.into())).collect()).unwrap_or_default()
}

/// Is the copy we install into running? (Another copy of the game elsewhere doesn't matter.) Windows
/// refuses to open a running program for writing; nothing is written.
fn game_running(target: &std::path::Path) -> bool {
    let exe = target.join("AC4BFSP.exe");
    exe.exists() && std::fs::OpenOptions::new().append(true).open(&exe).is_err()
}

/// Mod folder names: letters and digits, and our own prefix so that removing can never touch another mod.
fn mod_name(s: &str) -> Result<String, String> {
    let n: String = s.chars().filter(|c| c.is_ascii_alphanumeric()).collect();
    if n.is_empty() {
        return Err("Give your map a name first (letters and digits).".into());
    }
    // The in-game Map Creator and Map Editor install under these names.
    if [CREATOR, EDITOR].iter().any(|m| m[3..].eq_ignore_ascii_case(&n)) {
        return Err(format!("“{}” is a name the in-game editor uses. Give this map another name.", s.trim()));
    }
    Ok(format!("Map{n}"))
}
/// The mods of the in-game editor (`asi/`). `CREATOR` holds the map of its own, in the same place in the game as ours.
const CREATOR: &str = "MapCreatorMap";
const EDITOR: &str = "MapEditorWorld";

/// Write beside the old file, then swap: a full disk or a crash never leaves half a file.
fn put(file: &Path, bytes: &[u8]) -> Result<(), String> {
    let new = file.with_extension("new");
    std::fs::write(&new, bytes).and_then(|_| std::fs::rename(&new, file)).map_err(|e| {
        let _ = std::fs::remove_file(&new);
        format!("{}: {e}", file.display())
    })
}

fn forge_of(mods: &Path, n: &str) -> PathBuf {
    mods.join(n).join(format!("DataPC_{n}.forge"))
}

/// Put a finished build in the game. Only once it lies there whole do the maps in its place go: another map of ours is
/// removed (it stays saved in the studio), the in-game editor's is set aside as `.forge.off`.
fn swap_in(mods: &Path, n: &str, built: &Path, take_out: &[String]) -> Result<PathBuf, String> {
    let (file, dst) = (forge_of(mods, n), mods.join(n));
    let new = file.with_extension("forge.new");
    let clean = |e: std::io::Error| {
        let _ = std::fs::remove_file(&new);
        let _ = std::fs::remove_dir(&dst); // only goes when empty
        format!("{}: {e}", dst.display())
    };
    std::fs::create_dir_all(&dst).map_err(|e| e.to_string())?;
    std::fs::copy(built, &new).map_err(clean)?;
    for o in take_out {
        let old = forge_of(mods, o);
        if o == CREATOR {
            std::fs::rename(&old, old.with_extension("forge.off")).map_err(clean)?;
        } else {
            std::fs::remove_file(&old).map_err(clean)?;
            let _ = std::fs::remove_dir(mods.join(o));
        }
    }
    std::fs::rename(&new, &file).map_err(clean)?;
    Ok(dst)
}

/// Take a map out of the game. True: the in-game editor's map, set aside for it, is back.
fn take_out(mods: &Path, n: &str, room: bool) -> Result<bool, String> {
    let file = forge_of(mods, n);
    if !file.exists() {
        return Err("That map is not in the game.".into());
    }
    std::fs::remove_file(&file).map_err(|e| e.to_string())?;
    let _ = std::fs::remove_dir(mods.join(n)); // only goes when empty
    let mine = forge_of(mods, CREATOR);
    let off = mine.with_extension("forge.off");
    Ok(room && off.exists() && !mine.exists() && std::fs::rename(&off, &mine).is_ok())
}

fn closed_game(target: &std::path::Path) -> Result<(), String> {
    if game_running(target) {
        return Err("Black Flag is running. Close it first, then try again.".into());
    }
    Ok(())
}

/// A build for "Put in game" runs on a thread of its own, so the page keeps getting meshes and pictures meanwhile;
/// the page asks `/api/build` how it is going.
#[derive(Default, Clone, Serialize)]
struct Build {
    running: bool,
    /// map name, when it started (seconds since 1970), when it ended
    name: String,
    started: u64,
    ended: u64,
    ok: Option<bool>,
    error: String,
    log: Vec<String>,
    installed: String,
    away: Vec<String>,
}
fn now_s() -> u64 { std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map(|d| d.as_secs()).unwrap_or(0) }

struct App {
    game: PathBuf,
    target: PathBuf,
    out: PathBuf,
    worlds: HashMap<String, World>,
    build: std::sync::Arc<std::sync::Mutex<Build>>,
    quit: bool,
}

impl App {
    fn world(&mut self, q: &HashMap<String, String>) -> Result<&mut World, String> {
        let map = q.get("map").ok_or("map?")?;
        if !world::MAPS.iter().any(|m| m.0 == map) && !world::LENDERS.contains(&map.as_str()) {
            return Err(format!("unknown map {map}"));
        }
        if !self.worlds.contains_key(map) {
            self.worlds.insert(map.clone(), World::open(&self.game, map)?);
        }
        Ok(self.worlds.get_mut(map).unwrap())
    }

    /// What another map lends to a map of the user's own. Reading a whole map takes seconds, so the list is kept.
    fn lent(&mut self, map: &str) -> Result<Value, String> {
        /// Raise when `World::guests` or `World::buildings` change.
        const VERSION: u32 = 2;
        let size = std::fs::metadata(self.game.join(format!("DataPC_{map}.forge"))).map_err(|e| format!("DataPC_{map}.forge: {e}"))?.len();
        let file = self.out.join("lists").join(format!("{map}-{size}-{VERSION}.json"));
        if let Some(v) = std::fs::read(&file).ok().and_then(|b| serde_json::from_slice(&b).ok()) {
            return Ok(v);
        }
        let w = self.world(&HashMap::from([("map".to_string(), map.to_string())]))?;
        let props = w.guests(map);
        let buildings: Vec<Value> = w.buildings()?.into_iter().map(|b| json!({"from": map, "name": b.name, "size": b.size, "pieces": b.pieces})).collect();
        let v = json!({"props": props, "buildings": buildings});
        std::fs::create_dir_all(self.out.join("lists")).and_then(|_| std::fs::write(&file, v.to_string())).map_err(|e| e.to_string())?;
        Ok(v)
    }

    fn handle(&mut self, path: &str, q: &HashMap<String, String>, body: &[u8]) -> Result<(Vec<u8>, &'static str), String> {
        const JSON: &str = "application/json";
        let js = |v: Value| Ok((serde_json::to_vec(&v).unwrap(), JSON));
        let id = || q.get("id").and_then(|s| ac4map::edit::parse_hex_id(s)).ok_or("id?".to_string());
        let own = || q.get("land").map(|l| serde_json::from_value::<newmap::Land>(json!(l)).map_err(|_| format!("unknown land {l}"))).transpose();
        let project = || serde_json::from_slice::<Project>(body).map_err(|e| e.to_string());
        match path {
            "/" => Ok((asset("index.html", INDEX), "text/html; charset=utf-8")),
            "/app.js" => Ok((asset("app.js", APP), "text/javascript")),
            "/quests.js" => Ok((asset("quests.js", QUESTS), "text/javascript")),
            "/land.js" => Ok((asset("land.js", LAND), "text/javascript")),
            "/style.css" => Ok((asset("style.css", CSS), "text/css")),
            "/vendor/three.module.min.js" => Ok((THREE.into(), "text/javascript")),
            "/vendor/three.core.min.js" => Ok((THREE_CORE.into(), "text/javascript")),
            "/vendor/OrbitControls.js" => Ok((ORBIT.into(), "text/javascript")),
            "/api/maps" => js(json!(world::MAPS.iter().map(|m| json!({"id": m.0, "title": m.1, "grid": m.2, "size": m.3})).collect::<Vec<_>>())),
            "/api/cells" if own()?.is_some() => {
                let m = world::MAPS.iter().find(|m| Some(m.0) == q.get("map").map(|s| s.as_str())).ok_or("map?")?;
                js(json!(self.world(q)?.own_cells(m.2, m.3)))
            }
            "/api/cells" => js(json!(self.world(q)?.cells())),
            "/api/props" => js(json!(self.world(q)?.props())),
            "/api/guests" => {
                let mut v: Vec<Value> = Vec::new();
                for m in world::LENDERS {
                    let more = self.lent(m)?;
                    let new: Vec<Value> = more["props"].as_array().into_iter().flatten().filter(|p| !v.iter().any(|o| o["name"] == p["name"])).cloned().collect();
                    v.extend(new);
                }
                js(json!(v))
            }
            "/api/buildings" => {
                let mut v: Vec<Value> = Vec::new();
                for m in world::LENDERS {
                    v.extend(self.lent(m)?["buildings"].as_array().into_iter().flatten().cloned());
                }
                js(json!(v))
            }
            "/api/ships" => js(json!(self.world(q)?.ships())),
            "/api/quests" => js(json!(self.world(q)?.quests())),
            "/api/look" => js(json!(self.world(q)?.look(id()?)?)),
            "/api/cell" if own()?.is_some() => js(json!(self.world(q)?.own_cell(q.get("name").ok_or("name?")?, own()?.unwrap())?)),
            "/api/cell" => js(json!(self.world(q)?.cell(q.get("name").ok_or("name?")?)?)),
            "/api/walk" => Ok((self.world(q)?.walk(q.get("name").ok_or("name?")?)?, "application/octet-stream")),
            "/api/ground" => Ok((self.world(q)?.ground()?, "application/octet-stream")),
            "/api/kinds" => js(json!(ac4map::paint::KINDS.iter().map(|k| json!({"key": k.0, "tex": format!("{:x}", k.2)})).collect::<Vec<_>>())),
            "/api/prop" => js(json!(self.world(q)?.prop(q.get("cell").ok_or("cell?")?, id()?)?)),
            "/api/mesh" => Ok((self.world(q)?.mesh(id()?)?, "application/octet-stream")),
            "/api/mat" => Ok((self.world(q)?.material_png(id()?)?, "image/png")),
            "/api/status" => js(json!({
                "game_running": game_running(&self.target),
                "target": self.target.display().to_string(),
                "ready": self.target.join("CommunityPatches/modules/ModPackages.dll").exists(),
                "installed": self.installed(),
            })),
            "/api/save" => {
                let p = project()?;
                let d = self.out.join("maps");
                std::fs::create_dir_all(&d).map_err(|e| e.to_string())?;
                let f = d.join(format!("{}.ac4map.json", mod_name(&p.name)?));
                // "My Map" and "MyMap" are one file: never replace a different map without asking.
                if q.get("replace").is_none_or(|v| v != "1") {
                    if let Some(old) = std::fs::read(&f).ok().and_then(|b| serde_json::from_slice::<Project>(&b).ok()).filter(|o| o.name.trim() != p.name.trim()) {
                        return Err(format!("conflict:{}", old.name));
                    }
                }
                put(&f, &serde_json::to_vec_pretty(&p).unwrap())?;
                js(json!({"saved": f.display().to_string()}))
            }
            "/api/share" => js(json!(share::pack(&self.out.join("maps"), q.get("name").ok_or("name?")?.trim_start_matches("Map"))?)),
            "/api/import" => js(json!(share::unpack(&self.out.join("maps"), body)?)),
            "/api/projects" => {
                // the file's key and the name the user gave it
                let mut v: Vec<(String, String)> = std::fs::read_dir(self.out.join("maps")).map(|d| d.flatten().filter_map(|e| {
                    let key = e.file_name().to_str()?.strip_suffix(".ac4map.json")?.to_string();
                    let name = std::fs::read(e.path()).ok().and_then(|b| serde_json::from_slice::<Project>(&b).ok()).map(|p| p.name).unwrap_or_else(|| key.trim_start_matches("Map").to_string());
                    Some((key, name))
                }).collect()).unwrap_or_default();
                v.sort_by(|a, b| a.1.to_lowercase().cmp(&b.1.to_lowercase()));
                js(json!(v.into_iter().map(|(key, name)| json!({"key": key, "name": name})).collect::<Vec<_>>()))
            }
            "/api/build" => js(json!(*self.build.lock().unwrap())),
            "/api/quit" => {
                if self.build.lock().unwrap().running {
                    return Err("A map is being built. Wait until it is in the game, then quit.".into());
                }
                self.quit = true;
                js(json!({"bye": true}))
            }
            // Where a boat can go: the user's own maps, then the game's.
            "/api/arrivals" => {
                let mut v: Vec<Value> = self.own_maps().into_iter().map(|(n, name)| json!({"key": format!("own:{n}"), "name": name, "own": true})).collect();
                v.extend(ac4map::travel::places().into_iter().map(|(key, name)| json!({"key": key, "name": name, "own": false})));
                js(json!(v))
            }
            "/api/project" => {
                let n: String = q.get("name").ok_or("name?")?.chars().filter(|c| c.is_ascii_alphanumeric()).collect();
                Ok((std::fs::read(self.out.join("maps").join(format!("{n}.ac4map.json"))).map_err(|e| e.to_string())?, JSON))
            }
            "/api/install" => {
                let p = project()?;
                let n = mod_name(&p.name)?;
                closed_game(&self.target)?;
                if !world::MAPS.iter().any(|m| m.0 == p.map) {
                    return Err("unknown map".into());
                }
                if self.build.lock().unwrap().running {
                    return Err("A map is being built already.".into());
                }
                // The game has room for one own map. The page asks first ("replace=1": the one in the game makes way,
                // once this one is built).
                let mut out_of: Vec<String> = Vec::new();
                if p.edits.own.is_some() {
                    let (own, asked) = (self.own_maps(), q.get("replace").is_some_and(|v| v == "1"));
                    out_of = self.installed().into_iter().filter(|i| *i != n && own.iter().any(|o| o.0 == *i)).collect();
                    if let (Some(o), false) = (out_of.first(), asked) {
                        let shown = own.iter().find(|x| x.0 == *o).map(|x| x.1.clone()).unwrap_or_default();
                        return Err(format!("room:{shown}"));
                    }
                    if forge_of(&self.target.join("Mods"), CREATOR).exists() {
                        if !asked {
                            return Err("ingame:".into());
                        }
                        out_of.push(CREATOR.into());
                    }
                }
                let away: Vec<String> = p.edits.adds.iter().filter_map(|a| a.travel.as_deref()?.strip_prefix("own:").map(String::from)).filter(|m| *m != n && !self.installed().contains(m)).collect();
                let forge = self.game.join(format!("DataPC_{}.forge", p.map));
                let (out, target, edits, state) = (self.out.clone(), self.target.clone(), p.edits.clone(), self.build.clone());
                *state.lock().unwrap() = Build { running: true, name: n.clone(), started: now_s(), ..Default::default() };
                std::thread::spawn(move || {
                    let dict = Dictionary::from_hashes(KNOWN);
                    let r = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| -> Result<(Vec<String>, String), String> {
                        let log = modmap::build(&forge, &edits, &n, &out, &dict, modmap::Companions::Embed)?;
                        // Build first, then swap: a failed build leaves the installed map alone.
                        closed_game(&target)?;
                        let dst = swap_in(&target.join("Mods"), &n, &forge_of(&out.join("Mods"), &n), &out_of)?;
                        Ok((log, dst.display().to_string()))
                    })).unwrap_or_else(|_| Err("the map builder stopped on an error of its own (a bug): nothing was put in the game".into()));
                    let mut b = state.lock().unwrap();
                    b.running = false;
                    b.ended = now_s();
                    match r {
                        Ok((log, dst)) => { b.ok = Some(true); b.log = log; b.installed = dst; b.away = away; }
                        Err(e) => { b.ok = Some(false); b.error = e; }
                    }
                });
                js(json!({"started": true}))
            }
            "/api/uninstall" => {
                let v: Value = serde_json::from_slice(body).map_err(|e| e.to_string())?;
                let n = mod_name(v["name"].as_str().unwrap_or(""))?;
                closed_game(&self.target)?;
                let own = self.own_maps();
                let room = own.iter().any(|o| o.0 == n) && !self.installed().iter().any(|i| *i != n && own.iter().any(|o| o.0 == *i));
                let back = take_out(&self.target.join("Mods"), &n, room)?;
                js(json!({"removed": n, "back": back}))
            }
            _ => Err(format!("404 {path}")),
        }
    }

    /// The saved maps that are a place of their own, by mod name and the name the user gave.
    fn own_maps(&self) -> Vec<(String, String)> {
        let mut v: Vec<(String, String)> = std::fs::read_dir(self.out.join("maps")).map(|d| d.flatten().filter_map(|e| {
            let n = e.file_name().to_str()?.strip_suffix(".ac4map.json")?.to_string();
            let p: Project = serde_json::from_slice(&std::fs::read(e.path()).ok()?).ok()?;
            p.edits.own.is_some().then_some((n, p.name))
        }).collect()).unwrap_or_default();
        v.sort();
        v
    }

    fn installed(&self) -> Vec<String> {
        let mods = self.target.join("Mods");
        std::fs::read_dir(&mods).map(|d| d.flatten().filter_map(|e| e.file_name().into_string().ok()).filter(|n| n.starts_with("Map") && n != CREATOR && n != EDITOR && forge_of(&mods, n).exists()).collect()).unwrap_or_default()
    }
}

fn main() {
    if let Err(e) = run() {
        eprintln!("Map Studio: {e}");
        // Started with a double click, the window would be gone before anyone could read that.
        if std::io::IsTerminal::is_terminal(&std::io::stdin()) {
            eprintln!("Press Enter to close.");
            let _ = std::io::stdin().read_line(&mut String::new());
        }
        std::process::exit(1);
    }
}

/// Whether the program on that port is this one.
fn already_running(port: u16) -> bool {
    use std::io::{Read, Write};
    let Ok(mut s) = std::net::TcpStream::connect(("127.0.0.1", port)) else { return false };
    let _ = s.set_read_timeout(Some(std::time::Duration::from_secs(5)));
    let _ = write!(s, "GET / HTTP/1.0\r\nHost: 127.0.0.1:{port}\r\n\r\n");
    let mut b = Vec::new();
    let _ = s.read_to_end(&mut b);
    String::from_utf8_lossy(&b).contains("<title>AC4 Map Studio</title>")
}

fn run() -> Result<(), String> {
    let (mut game, mut target, mut port, mut browser) = (None, None, 8748u16, true);
    let mut a = std::env::args().skip(1);
    while let Some(x) = a.next() {
        let mut val = || a.next().ok_or(format!("{x} needs a value"));
        match x.as_str() {
            "--game" => game = Some(PathBuf::from(val()?)),
            "--target" => target = Some(PathBuf::from(val()?)),
            "--port" => port = val()?.parse().map_err(|_| "bad port")?,
            "--no-browser" => browser = false,
            _ => return Err(format!("unknown option {x}")),
        }
    }
    let setup::Setup { game, target, work } = setup::find(game, target)?;
    // The builder asks `paths` for the game.
    std::env::set_var("AC4MAP_GAME_DIR", &game);
    let mut app = App { game, target, out: work.join("studio"), worlds: HashMap::new(), build: Default::default(), quit: false };
    let url = format!("http://127.0.0.1:{port}/");
    let open = || { let _ = std::process::Command::new("cmd").args(["/C", "start", "", &url]).spawn(); };
    let server = match Server::http(("127.0.0.1", port)) {
        Ok(s) => s,
        Err(_) if already_running(port) => {
            println!("Map Studio is already running: {url}");
            if browser {
                open();
            }
            return Ok(());
        }
        Err(e) => return Err(e.to_string()),
    };
    println!("AC4 Map Studio: {url}\nreads {}\ninstalls into {}", app.game.display(), app.target.display());
    if browser {
        open();
    }
    let hosts = [format!("127.0.0.1:{port}"), format!("localhost:{port}")];
    for mut req in server.incoming_requests() {
        let get = |n: &'static str| req.headers().iter().find(|h| h.field.equiv(n)).map(|h| h.value.as_str().to_string());
        // Another web page must not be able to drive the app: own host only, and posts only from our own page.
        let host_ok = get("Host").is_some_and(|h| hosts.contains(&h));
        let origin_ok = get("Origin").is_none_or(|o| hosts.iter().any(|h| o == format!("http://{h}")));
        let url = req.url().to_string();
        let path = url.split('?').next().unwrap_or("").to_string();
        let changes = matches!(path.as_str(), "/api/save" | "/api/import" | "/api/install" | "/api/uninstall" | "/api/quit");
        let mut body = Vec::new();
        let _ = req.as_reader().read_to_end(&mut body);
        // A bug in one request must not take the app down: it answers that request with the error and goes on.
        let r = if !host_ok || !origin_ok || (changes && *req.method() != Method::Post) { Err("not allowed".into()) } else {
            std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| app.handle(&path, &query(&url), &body))).unwrap_or_else(|_| Err(format!("Map Studio hit a bug answering {path}. Try again; if it stays, restart Map Studio.")))
        };
        let cache = if matches!(path.as_str(), "/api/mesh" | "/api/mat") { "max-age=86400" } else { "no-store" };
        let _ = req.respond(match r {
            Ok((b, ct)) => Response::from_data(b).with_header(header("Content-Type", ct)).with_header(header("Cache-Control", cache)),
            Err(e) => Response::from_data(serde_json::to_vec(&json!({"error": e})).unwrap()).with_status_code(400).with_header(header("Content-Type", "application/json")).with_header(header("Cache-Control", "no-store")),
        });
        if app.quit {
            println!("Map Studio closed from the page.");
            return Ok(());
        }
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn mods(n: &str, has: &[&str]) -> PathBuf {
        let d = std::env::temp_dir().join(format!("ac4map-mods-{}-{n}", std::process::id()));
        let _ = std::fs::remove_dir_all(&d);
        for m in has {
            std::fs::create_dir_all(d.join(m)).unwrap();
            std::fs::write(forge_of(&d, m), m).unwrap();
        }
        std::fs::create_dir_all(&d).unwrap();
        std::fs::write(d.join("built"), "new").unwrap();
        d
    }

    #[test]
    fn the_editors_names_are_taken() {
        assert!(mod_name("Creator Map").is_err() && mod_name("editorworld").is_err());
        assert_eq!(mod_name("My Creator Map").unwrap(), "MapMyCreatorMap");
    }

    #[test]
    fn the_new_map_takes_the_place_of_both_others() {
        let d = mods("swap", &["MapOld", CREATOR]);
        swap_in(&d, "MapNew", &d.join("built"), &["MapOld".into(), CREATOR.into()]).unwrap();
        assert_eq!(std::fs::read(forge_of(&d, "MapNew")).unwrap(), b"new");
        assert!(!d.join("MapOld").exists() && !forge_of(&d, CREATOR).exists());
        assert!(take_out(&d, "MapNew", true).unwrap());
        assert!(!d.join("MapNew").exists());
        assert_eq!(std::fs::read(forge_of(&d, CREATOR)).unwrap(), CREATOR.as_bytes());
    }

    #[test]
    fn a_build_that_is_not_there_changes_nothing() {
        let d = mods("fail", &["MapOld", "MapNew"]);
        assert!(swap_in(&d, "MapNew", &d.join("none"), &["MapOld".into()]).is_err());
        assert!(forge_of(&d, "MapOld").exists());
        assert_eq!(std::fs::read(forge_of(&d, "MapNew")).unwrap(), b"MapNew");
    }

    #[test]
    fn saving_replaces_the_whole_file() {
        let d = mods("put", &[]);
        let f = d.join("MapA.ac4map.json");
        put(&f, b"a longer first one").unwrap();
        put(&f, b"two").unwrap();
        assert_eq!(std::fs::read(&f).unwrap(), b"two");
        assert_eq!(std::fs::read_dir(&d).unwrap().count(), 2);
    }
}
