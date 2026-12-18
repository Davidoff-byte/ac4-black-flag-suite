//! Where the game and the app's own files are. In the project: as `paths` says. Anywhere else: the game is looked for, and
//! everything the app writes sits next to it.
use ac4map::paths;
use std::path::{Path, PathBuf};

const EXE: &str = "AC4BFSP.exe";
const FOLDER: &str = "Assassin's Creed IV Black Flag";
/// A text file next to the app with the game's folder in it, for when it isn't found.
const HINT: &str = "game folder.txt";

pub struct Setup {
    pub game: PathBuf,
    pub target: PathBuf,
    pub work: PathBuf,
}

/// Steam's list of libraries: lines of `"path"  "D:\\SteamLibrary"`.
fn libraries(vdf: &str) -> Vec<PathBuf> {
    vdf.lines().filter_map(|l| { let mut q = l.split('"').skip(1).step_by(2); (q.next()? == "path").then(|| q.next())? }).map(|p| p.replace("\\\\", "\\").into()).collect()
}

fn registry(key: &str, value: &str) -> Option<PathBuf> {
    let o = std::process::Command::new("reg").args(["query", key, "/v", value]).output().ok()?;
    let t = String::from_utf8_lossy(&o.stdout).into_owned();
    Some(t.lines().find_map(|l| l.split_once("REG_SZ"))?.1.trim().replace('/', "\\").into())
}

fn is_game(d: &Path) -> bool {
    d.join(EXE).exists() && d.join("DataPC.forge").exists()
}

fn find_game(home: &Path) -> Result<PathBuf, String> {
    let hint = home.join(HINT);
    if let Ok(t) = std::fs::read_to_string(&hint) {
        let d = PathBuf::from(t.trim().trim_start_matches('\u{feff}').trim_matches('"'));
        return if is_game(&d) { Ok(d) } else { Err(format!("“{}” says the game is in {}, but {EXE} isn’t there.", hint.display(), d.display())) };
    }
    let mut dirs = Vec::new();
    let steam = registry(r"HKCU\Software\Valve\Steam", "SteamPath").or_else(|| registry(r"HKLM\SOFTWARE\WOW6432Node\Valve\Steam", "InstallPath"));
    if let Some(s) = steam {
        let more = std::fs::read_to_string(s.join(r"steamapps\libraryfolders.vdf")).map(|t| libraries(&t)).unwrap_or_default();
        dirs.extend(std::iter::once(s).chain(more).map(|l| l.join(r"steamapps\common").join(FOLDER)));
    }
    dirs.extend([r"C:\Program Files (x86)\Ubisoft\Ubisoft Game Launcher\games", r"C:\Program Files\Ubisoft\Ubisoft Game Launcher\games"].map(|g| Path::new(g).join(FOLDER)));
    dirs.into_iter().find(|d| is_game(d)).ok_or_else(|| format!("I can’t find Black Flag. Make a text file called “{HINT}” next to Map Studio, with the game’s folder in it, and start again."))
}

pub fn find(game: Option<PathBuf>, target: Option<PathBuf>) -> Result<Setup, String> {
    let home = std::env::current_exe().ok().and_then(|e| e.parent().map(Path::to_path_buf)).ok_or("no folder")?;
    if home.starts_with(paths::project()) {
        return Ok(Setup { game: game.unwrap_or_else(paths::game_dir), target: target.unwrap_or_else(|| "D:/AC4-MAP/game".into()), work: paths::work() });
    }
    let game = match game {
        Some(g) => g,
        None => find_game(&home)?,
    };
    if home.starts_with(&game) {
        return Err("Put Map Studio in a folder of its own, not inside the game’s.".into());
    }
    Ok(Setup { target: target.unwrap_or_else(|| game.clone()), game, work: home.join("My maps") })
}

#[test]
fn reads_steams_list() {
    let t = "\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"C:\\\\Program Files (x86)\\\\Steam\"\n\t\t\"label\"\t\t\"\"\n\t}\n\t\"1\"\n\t{\n\t\t\"path\"\t\t\"D:\\\\SteamLibrary\"\n";
    assert_eq!(libraries(t), [PathBuf::from(r"C:\Program Files (x86)\Steam"), PathBuf::from(r"D:\SteamLibrary")]);
}
