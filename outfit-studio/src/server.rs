//! Local web UI server (127.0.0.1 only). Everything the page needs is embedded in the exe.

use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::Mutex;

use bf_assets::entity::Library;
use bf_assets::Install;
use tiny_http::{Header, Method, Response, Server};

use crate::studio::{self, Project};

const INDEX: &str = include_str!("../web/index.html");
const APP: &str = include_str!("../web/app.js");
const CSS: &str = include_str!("../web/style.css");
const THREE: &str = include_str!("../web/vendor/three.module.min.js");
const THREE_CORE: &str = include_str!("../web/vendor/three.core.min.js");
const ORBIT: &str = include_str!("../web/vendor/OrbitControls.js");

pub struct Config {
    pub game_dir: PathBuf,
    pub out_root: PathBuf,
    /// Game folder with Kamzik's Community Patches (ModPackages) to install mods into.
    pub install_target: PathBuf,
}

struct State {
    lib: Library<'static>,
    means: HashMap<u64, [f32; 3]>,
    tex: HashMap<(u64, u32), Vec<u8>>,
    outfits: Vec<String>,
}

/// Embedded web file, or the copy on disk when AC4OS_WEB_DIR is set (UI development).
fn asset(rel: &str, embedded: &str) -> Vec<u8> {
    if let Some(d) = std::env::var_os("AC4OS_WEB_DIR") {
        if let Ok(b) = std::fs::read(Path::new(&d).join(rel)) {
            return b;
        }
    }
    embedded.as_bytes().to_vec()
}

fn header(k: &str, v: &str) -> Header {
    Header::from_bytes(k.as_bytes(), v.as_bytes()).unwrap()
}

fn query(url: &str) -> HashMap<String, String> {
    let mut m = HashMap::new();
    if let Some((_, q)) = url.split_once('?') {
        for kv in q.split('&') {
            let (k, v) = kv.split_once('=').unwrap_or((kv, ""));
            m.insert(k.to_string(), urldecode(v));
        }
    }
    m
}

fn urldecode(s: &str) -> String {
    let b = s.as_bytes();
    let mut out = Vec::new();
    let mut i = 0;
    while i < b.len() {
        match b[i] {
            b'%' if i + 2 < b.len() => {
                if let Ok(v) = u8::from_str_radix(std::str::from_utf8(&b[i + 1..i + 3]).unwrap_or("zz"), 16) {
                    out.push(v);
                    i += 3;
                    continue;
                }
                out.push(b'%');
            }
            b'+' => out.push(b' '),
            c => out.push(c),
        }
        i += 1;
    }
    String::from_utf8_lossy(&out).into_owned()
}

pub fn game_running() -> bool {
    std::process::Command::new("tasklist")
        .args(["/FI", "IMAGENAME eq AC4BFSP.exe", "/NH"])
        .output()
        .map(|o| String::from_utf8_lossy(&o.stdout).contains("AC4BFSP.exe"))
        .unwrap_or(false)
}

fn safe_name(s: &str) -> String {
    s.chars().filter(|c| c.is_ascii_alphanumeric()).collect()
}

fn copy_dir(a: &Path, b: &Path) -> std::io::Result<()> {
    std::fs::create_dir_all(b)?;
    for e in std::fs::read_dir(a)? {
        let e = e?;
        let p = e.path();
        if p.is_dir() {
            copy_dir(&p, &b.join(e.file_name()))?;
        } else {
            std::fs::copy(&p, b.join(e.file_name()))?;
        }
    }
    Ok(())
}

pub fn serve(cfg: Config, port: u16) -> Result<(), String> {
    let install: &'static Install = Box::leak(Box::new(studio::open_install(&cfg.game_dir, None)?));
    let outfits = bf_assets::outfit::outfits(install)?.into_iter().map(|o| o.name).collect();
    let state = Mutex::new(State { lib: Library::new(install), means: HashMap::new(), tex: HashMap::new(), outfits });
    let server = Server::http(("127.0.0.1", port)).map_err(|e| e.to_string())?;
    let url = format!("http://127.0.0.1:{port}/");
    println!("AC4 Outfit Studio: {url}");
    println!("game data: {}", cfg.game_dir.display());
    println!("exports:   {}", cfg.out_root.join("Mods").display());
    if std::env::var_os("AC4OS_NO_BROWSER").is_none() {
        let _ = std::process::Command::new("cmd").args(["/C", "start", "", &url]).spawn();
    }
    for mut req in server.incoming_requests() {
        let url = req.url().to_string();
        let path = url.split('?').next().unwrap_or("").to_string();
        let q = query(&url);
        let mut body = Vec::new();
        if *req.method() == Method::Post {
            let _ = req.as_reader().read_to_end(&mut body);
        }
        let resp: Result<(Vec<u8>, &str), String> = (|| {
            let mut st = state.lock().unwrap();
            let st = &mut *st;
            Ok(match path.as_str() {
                "/" | "/index.html" => (asset("index.html", INDEX), "text/html; charset=utf-8"),
                "/app.js" => (asset("app.js", APP), "text/javascript"),
                "/style.css" => (asset("style.css", CSS), "text/css"),
                "/vendor/three.module.min.js" => (THREE.as_bytes().to_vec(), "text/javascript"),
                "/vendor/three.core.min.js" => (THREE_CORE.as_bytes().to_vec(), "text/javascript"),
                "/vendor/OrbitControls.js" => (ORBIT.as_bytes().to_vec(), "text/javascript"),
                "/api/outfits" => (serde_json::to_vec(&st.outfits).unwrap(), "application/json"),
                "/api/outfit" => {
                    let name = q.get("name").ok_or("name?")?;
                    let v = studio::describe(&mut st.lib, name, &mut st.means)?;
                    (serde_json::to_vec(&v).unwrap(), "application/json")
                }
                "/api/mesh" => {
                    let id = studio::unhex(q.get("id").ok_or("id?")?)?;
                    (studio::mesh_bin(&mut st.lib, id)?, "application/octet-stream")
                }
                "/api/tex" => {
                    let id = studio::unhex(q.get("id").ok_or("id?")?)?;
                    let max: u32 = q.get("max").and_then(|s| s.parse().ok()).unwrap_or(1024);
                    if let Some(b) = st.tex.get(&(id, max)) {
                        (b.clone(), "image/png")
                    } else {
                        let b = studio::texture_png(&mut st.lib, id, max)?;
                        st.tex.insert((id, max), b.clone());
                        (b, "image/png")
                    }
                }
                "/api/status" => {
                    let v = serde_json::json!({
                        "game_running": game_running(),
                        "out": cfg.out_root.join("Mods").display().to_string(),
                        "install_target": cfg.install_target.display().to_string(),
                        "modpackages": cfg.install_target.join("CommunityPatches").join("modules").join("ModPackages.dll").exists(),
                    });
                    (serde_json::to_vec(&v).unwrap(), "application/json")
                }
                "/api/export" => {
                    let p: Project = serde_json::from_slice(&body).map_err(|e| e.to_string())?;
                    let r = studio::export(&cfg.game_dir, &p, &cfg.out_root)?;
                    (serde_json::to_vec(&r).unwrap(), "application/json")
                }
                "/api/save" => {
                    let p: Project = serde_json::from_slice(&body).map_err(|e| e.to_string())?;
                    let n = safe_name(&p.name);
                    if n.is_empty() {
                        return Err("name the mod first".into());
                    }
                    let d = cfg.out_root.join("projects");
                    std::fs::create_dir_all(&d).map_err(|e| e.to_string())?;
                    let f = d.join(format!("{n}.ac4outfit.json"));
                    std::fs::write(&f, serde_json::to_vec_pretty(&p).unwrap()).map_err(|e| e.to_string())?;
                    (serde_json::to_vec(&serde_json::json!({"saved": f.display().to_string()})).unwrap(), "application/json")
                }
                "/api/projects" => {
                    let d = cfg.out_root.join("projects");
                    let mut v: Vec<String> = std::fs::read_dir(&d)
                        .map(|rd| rd.filter_map(|e| e.ok()).filter_map(|e| e.file_name().to_str().and_then(|s| s.strip_suffix(".ac4outfit.json")).map(String::from)).collect())
                        .unwrap_or_default();
                    v.sort();
                    (serde_json::to_vec(&v).unwrap(), "application/json")
                }
                "/api/project" => {
                    let n = safe_name(q.get("name").ok_or("name?")?);
                    let f = cfg.out_root.join("projects").join(format!("{n}.ac4outfit.json"));
                    (std::fs::read(&f).map_err(|e| format!("{}: {e}", f.display()))?, "application/json")
                }
                "/api/install" => {
                    // Copies an exported mod folder into <install_target>\Mods. Refused while the game runs.
                    let v: serde_json::Value = serde_json::from_slice(&body).map_err(|e| e.to_string())?;
                    let n = safe_name(v["name"].as_str().unwrap_or(""));
                    if n.is_empty() {
                        return Err("name?".into());
                    }
                    if game_running() {
                        return Err("AC4 is running: close it first, mods are only installed while the game is closed".into());
                    }
                    let src = cfg.out_root.join("Mods").join(&n);
                    if !src.join(format!("DataPC_{n}.forge")).exists() {
                        return Err("export it first".into());
                    }
                    let dst = cfg.install_target.join("Mods").join(&n);
                    let mut backup = None;
                    if dst.exists() {
                        let stamp = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_secs();
                        let b = cfg.out_root.join("backups").join(format!("{n}-{stamp}"));
                        copy_dir(&dst, &b).map_err(|e| e.to_string())?;
                        std::fs::remove_dir_all(&dst).map_err(|e| e.to_string())?;
                        backup = Some(b.display().to_string());
                    }
                    copy_dir(&src, &dst).map_err(|e| e.to_string())?;
                    (serde_json::to_vec(&serde_json::json!({"installed": dst.display().to_string(), "backup": backup})).unwrap(), "application/json")
                }
                _ => return Err(format!("404 {path}")),
            })
        })();
        let r = match resp {
            Ok((b, ct)) => Response::from_data(b).with_header(header("Content-Type", ct)).with_header(header("Cache-Control", "no-store")),
            Err(e) => Response::from_data(serde_json::to_vec(&serde_json::json!({"error": e})).unwrap()).with_status_code(400).with_header(header("Content-Type", "application/json")),
        };
        let _ = req.respond(r);
    }
    Ok(())
}
