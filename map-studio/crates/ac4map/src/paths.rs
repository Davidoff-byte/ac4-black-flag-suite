//! Single source of every filesystem path (`docs/DECISIONS.md` D-008).
//!
//! Mirrors `tools/paths.py`. No other module in this workspace may contain an absolute path.
//!
//! **The game install is read-only. Always.** Use [`is_game_path`] at every write boundary — do not
//! rely on care.

use std::path::{Path, PathBuf};

/// Read an override from the environment, or compute the default.
fn env_path(key: &str, default: impl FnOnce() -> PathBuf) -> PathBuf {
    match std::env::var_os(key) {
        Some(v) if !v.is_empty() => PathBuf::from(v),
        _ => default(),
    }
}

/// The project root — the directory holding this workspace.
///
/// Derived from `CARGO_MANIFEST_DIR` (`<root>/crates/ac4map`) so the tree stays relocatable and no
/// absolute path is hardcoded.
pub fn project() -> PathBuf {
    env_path("AC4MAP_PROJECT", || {
        Path::new(env!("CARGO_MANIFEST_DIR"))
            .parent()
            .and_then(Path::parent)
            .expect("crates/ac4map has a grandparent")
            .to_path_buf()
    })
}

/// `docs/`.
pub fn docs() -> PathBuf {
    project().join("docs")
}

/// Scratch space for extracts, dumps and samples. Gitignored; all writes go here (D-005).
pub fn work() -> PathBuf {
    env_path("AC4MAP_WORK", || project().join("work"))
}

// --- Game -------------------------------------------------------------------------------------

/// The retail install. Read-only.
pub fn game_dir() -> PathBuf {
    env_path("AC4MAP_GAME_DIR", || {
        PathBuf::from(r"D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag")
    })
}

/// The target executable — the **2013 original**, 45,056,040 bytes (`docs/CLAIMS.md` C38).
pub fn game_exe() -> PathBuf {
    game_dir().join("AC4BFSP.exe")
}

/// True if `p` is inside the game install. **Every write path must check this.**
pub fn is_game_path(p: &Path) -> bool {
    let game = game_dir();
    // Compare canonically when we can, so `..` and short names cannot slip past.
    let canon = |x: &Path| std::fs::canonicalize(x).unwrap_or_else(|_| x.to_path_buf());
    let (p, game) = (canon(p), canon(&game));
    p == game || p.starts_with(&game)
}

// --- Reverse-engineering assets ---------------------------------------------------------------

/// `D:\AC4-RE` — IDBs, dumps, the AC4Tweaker document set, symbol lists.
pub fn ac4_re() -> PathBuf {
    env_path("AC4MAP_AC4_RE", || PathBuf::from(r"D:\AC4-RE"))
}

/// The primary IDB for the singleplayer build (D-009: SP only).
pub fn idb_sp() -> PathBuf {
    env_path("AC4MAP_IDB_SP", || ac4_re().join("ida").join("AC4BFSP.exe.i64"))
}

/// The name dictionary. **Uncompressed record list, not LZMA** — see `docs/FORMATS.md` §1.9.
pub fn hashes_hl() -> PathBuf {
    env_path("AC4MAP_HASHES", || {
        ac4_re().join("ac4tweaker").join("hashes").join("Hashes.hl")
    })
}

/// `AC4-FORGE.md` — the authoritative forge container spec.
pub fn forge_doc() -> PathBuf {
    ac4_re().join("ac4tweaker").join("related").join("AC4-FORGE.md")
}

// --- Prior art --------------------------------------------------------------------------------

/// The BF-RW project: a Rust/Bevy AC4 rewrite, and the home of the retail-install reader we depend
/// on (`docs/PRIOR-ART.md` §3.7). Read-only to us.
///
/// **Not** under `D:\AC4-RE` — a search that stops there will not find it (AGENTS rule 10).
pub fn bf_rw() -> PathBuf {
    env_path("AC4MAP_BF_RW", || {
        PathBuf::from(r"C:\Users\Administrator\Documents\BF-RW")
    })
}

/// The `bf_assets` crate we consume as a path dependency (D-013).
pub fn bf_assets_crate() -> PathBuf {
    bf_rw().join("crates").join("bf_assets")
}

/// The Python LZO1X **decompressor** — a reference to validate our compressor against (C47).
pub fn bf_rw_lzo1x() -> PathBuf {
    bf_rw().join("tools").join("lzo1x.py")
}

/// The Python forge reader/prober — the other reference implementation.
pub fn bf_rw_forge_probe() -> PathBuf {
    bf_rw().join("tools").join("forge_probe.py")
}

// --- Required paths ---------------------------------------------------------------------------

/// Paths that must exist for the tool to do anything. Empty means ready.
pub fn missing_required() -> Vec<(&'static str, PathBuf)> {
    [
        ("GAME_DIR", game_dir()),
        ("GAME_EXE", game_exe()),
        ("IDB_SP", idb_sp()),
        ("HASHES_HL", hashes_hl()),
        ("BF_ASSETS", bf_assets_crate()),
    ]
    .into_iter()
    .filter(|(_, p)| !p.exists())
    .collect()
}

/// Every named path, for printing and evidence headers.
pub fn all() -> Vec<(&'static str, PathBuf)> {
    vec![
        ("PROJECT", project()),
        ("DOCS", docs()),
        ("WORK", work()),
        ("GAME_DIR", game_dir()),
        ("GAME_EXE", game_exe()),
        ("AC4_RE", ac4_re()),
        ("IDB_SP", idb_sp()),
        ("HASHES_HL", hashes_hl()),
        ("FORGE_DOC", forge_doc()),
        ("BF_RW", bf_rw()),
        ("BF_ASSETS", bf_assets_crate()),
        ("BF_RW_LZO1X", bf_rw_lzo1x()),
        ("BF_RW_FORGE_PROBE", bf_rw_forge_probe()),
    ]
}

/// Create the writable directories. **Never touches the game install.**
pub fn ensure_writable_dirs() -> std::io::Result<()> {
    std::fs::create_dir_all(work())?;
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn game_install_is_detected_as_protected() {
        assert!(is_game_path(&game_exe()));
        assert!(is_game_path(&game_dir().join("DataPC.forge")));
    }

    #[test]
    fn work_directory_is_not_protected() {
        assert!(!is_game_path(&work().join("copy.forge")));
    }

    #[test]
    fn project_root_is_the_workspace_root() {
        assert!(project().join("Cargo.toml").is_file());
    }
}
