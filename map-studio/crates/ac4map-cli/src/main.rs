//! `ac4map` — the headless CLI.
//!
//! Phase 0 is **read-only**. `verify` opens retail forges to *read* them, which is the whole point;
//! the install is only protected against **writes** (`docs/DECISIONS.md` D-003).

use std::path::PathBuf;
use std::process::ExitCode;

use ac4map::hashes::Dictionary;
use ac4map::layout::EntryRecord;
use ac4map::{oracle, paths, query, verify};

const USAGE: &str = "\
ac4map — offline map editor for Assassin's Creed IV Black Flag (retail 2013, PC)

USAGE:
    ac4map <COMMAND>

COMMANDS:
    oracles [phase]        Print the phase gates and the signal that constitutes PASS
    paths [--check]        Print resolved paths; --check exits 1 if a required path is missing
    verify <path>...       Run the phase-0 container oracles against forges
    entries <forge>        List a forge's entries (tables only; no resource data is read)
    overlap <a> <b>...     Report file_id collisions between forges
    diff <a> <b>           Decode the same file_id in two forges and compare content
    repack <src> <out>     Rebuild a forge, changing nothing (write-path smoke test)
    verify-repack <src> <out>
                           Repack, then compare the result against the source (D-010's oracle)
    entities <forge>       List Entity resources and their authored transforms
    move <src> <out> NAME  Move one entity and write a repacked forge
    export <forge> <csv>   Dump every entity's name, id and position to CSV
    view <forge> <html>    Write an interactive top-down map editor to a single HTML file
    apply <forge> <json> <out>
                           Apply an edit list from the editor and write a repacked forge
    build-mod <forge> <edits.json> <name> <out root>
                           Write moves and added copies as a Community Patches mod folder
    ground-looks <game> <out>
                           Write every ground material's own textures as <kind>_n/_d/_s.dds
    sibling-check <forge> <datafile>
                           Oracle for copies: same-size props placed twice must differ only in ids,
                           position and bounds
    version                Print the version

VIEW OPTIONS:
    --datafile NAME        Only include this datafile (faster, and useful per-island)
    --max N                Cap the number of entities in the page

MOVE OPTIONS:
    --to X,Y,Z             Absolute world position (metres)
    --delta DX,DY,DZ       Relative offset
    --datafile NAME        Only search this datafile (faster)
    --exact                Require the entity name to match exactly

ENTITIES OPTIONS:
    --datafile NAME        Only read this datafile (exact entry name)
    --grep TEXT            Only entities whose name contains TEXT
    --limit N              How many entities to print (default 25)
    --all                  Read every datafile, not just the first 40 entries
    --stats                Print only the summary counts

DIFF OPTIONS:
    --grep TEXT            Only ids whose name contains TEXT (case-insensitive)
    --limit N              How many ids to print detail for (default 10)
    --compare N            How many ids to actually decode and compare (default: all matching)
    --examples N           How many differing resources to detail per id (default 5)

ENTRIES OPTIONS:
    --grep TEXT            Only entries whose name contains TEXT (case-insensitive)
    --limit N              Cap the number of rows printed

OVERLAP OPTIONS:
    --limit N              Cap the number of collision examples printed (default 20)

VERIFY OPTIONS:
    --limit N              Walk only the first N entries per forge (fast smoke test)
    --no-names             Skip Hashes.hl name resolution (P0.5)
    --markdown             Emit a markdown report, suitable for docs/evidence/
    --quiet                Print only forges that failed an oracle

A <path> may be a forge file or a directory (scanned for *.forge, non-recursively).
The default target is the retail install; reading it is safe and intended.
Nothing in this tool writes to a game file.
";

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    match args.first().map(String::as_str) {
        Some("oracles") => {
            print_oracles(args.get(1).map(String::as_str));
            ExitCode::SUCCESS
        }
        Some("paths") => {
            let check = args.iter().skip(1).any(|a| a == "--check");
            cmd_paths(check)
        }
        Some("verify") => cmd_verify(&args[1..]),
        Some("entries") => cmd_entries(&args[1..]),
        Some("overlap") => cmd_overlap(&args[1..]),
        Some("diff") => cmd_diff(&args[1..]),
        Some("repack") => cmd_repack(&args[1..]),
        Some("verify-repack") => cmd_verify_repack(&args[1..]),
        Some("entities") => cmd_entities(&args[1..]),
        Some("move") => cmd_move(&args[1..]),
        Some("export") => cmd_export(&args[1..]),
        Some("view") => cmd_view(&args[1..]),
        Some("apply") => cmd_apply(&args[1..]),
        Some("build-mod") => cmd_build_mod(&args[1..]),
        Some("live-tiles") => match (args.get(1), args.get(2)) {
            (Some(f), Some(o)) => match ac4map::ground::live_tiles(std::path::Path::new(f)).and_then(|t| std::fs::write(o, t).map_err(|e| e.to_string())) {
                Ok(()) => ExitCode::SUCCESS,
                Err(e) => { eprintln!("live-tiles: {e}"); ExitCode::FAILURE }
            },
            _ => { eprintln!("usage: ac4map live-tiles <forge> <out.txt>"); ExitCode::from(64) }
        },
        Some("ground-looks") => match (args.get(1), args.get(2)) {
            (Some(g), Some(o)) => match ac4map::paint::looks(std::path::Path::new(g), std::path::Path::new(o)) {
                Ok(log) => { log.iter().for_each(|l| println!("{l}")); ExitCode::SUCCESS }
                Err(e) => { eprintln!("ground-looks: {e}"); ExitCode::FAILURE }
            },
            _ => { eprintln!("usage: ac4map ground-looks <game folder> <out folder>"); ExitCode::from(64) }
        },
        Some("sibling-check") => cmd_sibling_check(&args[1..]),
        Some("version") | Some("--version") | Some("-V") => {
            println!("ac4map {} (AC4BFSP.exe target)", ac4map::VERSION);
            ExitCode::SUCCESS
        }
        Some("help") | Some("--help") | Some("-h") | None => {
            print!("{USAGE}");
            ExitCode::SUCCESS
        }
        Some(other) => {
            eprintln!("ac4map: unknown command `{other}`\n\n{USAGE}");
            ExitCode::from(64)
        }
    }
}

/// Print the oracle contract, optionally filtered to one phase.
fn print_oracles(filter: Option<&str>) {
    println!("Phase gates — each must be able to FAIL (docs/ROADMAP.md)\n");
    for phase in oracle::PHASES {
        let want = match filter {
            Some(f) => phase.label().starts_with(f),
            None => true,
        };
        if !want {
            continue;
        }
        println!("Phase {}", phase.label());
        for o in oracle::for_phase(*phase) {
            let mode = if o.read_only { "read-only" } else { "writes" };
            println!("  {}  [{}]  {}", o.id, mode, o.what);
            println!("        PASS when: {}", o.passes_when);
        }
        println!();
    }
    println!("Note: the phase-0 set has ALREADY been run and passed by the prior art (CLAIMS.md C40),");
    println!("so re-running it here is an INDEPENDENT CHECK, not a first derivation.");
}

/// Print resolved paths; `--check` exits non-zero if a required one is missing.
fn cmd_paths(check: bool) -> ExitCode {
    for (name, p) in paths::all() {
        let mark = if p.exists() { "" } else { "  (missing)" };
        println!("{:<22} {}{}", name, p.display(), mark);
    }

    let missing = paths::missing_required();
    if missing.is_empty() {
        if check {
            println!("\nall required paths present");
        }
        return ExitCode::SUCCESS;
    }

    println!();
    for (name, p) in &missing {
        println!("MISSING  {name}: {}", p.display());
    }
    println!(
        "\n{} required path(s) missing. Set the matching AC4MAP_* env var.",
        missing.len()
    );
    if check {
        ExitCode::from(1)
    } else {
        ExitCode::SUCCESS
    }
}

/// Phase 0's verifier.
fn cmd_verify(args: &[String]) -> ExitCode {
    let mut targets: Vec<PathBuf> = Vec::new();
    let mut limit: Option<usize> = None;
    let mut names = true;
    let mut markdown = false;
    let mut quiet = false;

    let mut i = 0;
    while i < args.len() {
        let a = args[i].as_str();
        match a {
            "--limit" => {
                i += 1;
                match args.get(i).and_then(|v| v.parse::<usize>().ok()) {
                    Some(n) => limit = Some(n),
                    None => {
                        eprintln!("ac4map verify: --limit needs a number");
                        return ExitCode::from(64);
                    }
                }
            }
            "--no-names" => names = false,
            "--markdown" => markdown = true,
            "--quiet" => quiet = true,
            "-h" | "--help" => {
                print!("{USAGE}");
                return ExitCode::SUCCESS;
            }
            other if other.starts_with("--") => {
                eprintln!("ac4map verify: unknown option `{other}`");
                return ExitCode::from(64);
            }
            other => targets.push(PathBuf::from(other)),
        }
        i += 1;
    }

    // Default to the retail install, which is the target and is only ever read.
    let used_default = targets.is_empty();
    if used_default {
        targets.push(paths::game_dir());
    }

    // Expand directories into forge files.
    let mut files: Vec<PathBuf> = Vec::new();
    for t in &targets {
        if t.is_dir() {
            match verify::forges_in(t) {
                Ok(mut v) => {
                    files.append(&mut v);
                }
                Err(e) => {
                    eprintln!("ac4map verify: {e}");
                    return ExitCode::from(2);
                }
            }
        } else if t.is_file() {
            files.push(t.clone());
        } else {
            eprintln!("ac4map verify: no such file or directory: {}", t.display());
            return ExitCode::from(2);
        }
    }

    if files.is_empty() {
        eprintln!("ac4map verify: no .forge files found in {}", targets[0].display());
        return ExitCode::from(2);
    }

    if !markdown {
        println!(
            "Reading {} forge(s){}{}",
            files.len(),
            if used_default {
                " from the retail install"
            } else {
                ""
            },
            if limit.is_some() {
                format!(" (limit {} entries each)", limit.unwrap())
            } else {
                String::new()
            }
        );
        println!("Read-only: no game file is opened for writing.\n");
    }

    let dict = if names {
        let p = paths::hashes_hl();
        match Dictionary::load(&p) {
            Ok(d) => {
                if !markdown {
                    println!(
                        "Names: {} hashes from {}\n",
                        d.len(),
                        p.file_name().unwrap_or_default().to_string_lossy()
                    );
                }
                Some(d)
            }
            Err(e) => {
                eprintln!("ac4map verify: could not load the dictionary ({e}); continuing without names");
                None
            }
        }
    } else {
        None
    };

    let summary = match verify::Summary::run(&files, dict.as_ref(), limit) {
        Ok(s) => s,
        Err(e) => {
            eprintln!("ac4map verify: {e}");
            return ExitCode::from(2);
        }
    };

    if markdown {
        print!("{}", summary.to_markdown());
        return if summary.passing() == summary.reports.len() {
            ExitCode::SUCCESS
        } else {
            ExitCode::from(1)
        };
    }

    for r in &summary.reports {
        let name = r
            .path
            .file_name()
            .map(|n| n.to_string_lossy().into_owned())
            .unwrap_or_default();
        let ok = r.passed();

        if quiet && ok {
            continue;
        }

        println!("{}", name);
        if let Some(f) = &r.fatal {
            println!("  FATAL  {f}");
            continue;
        }
        for o in r.oracles() {
            let status = if !o.evaluated {
                "SKIP"
            } else if o.passed {
                "PASS"
            } else {
                "FAIL"
            };
            println!("  {:<5} {}  {}", o.id, status, o.detail);
        }
        if let Some((id, nm, size)) = &r.global_meta_file {
            println!("  note   slot 0 is GlobalMetaFile: file_id={id} name={nm:?} size={size}");
        }
        for f in &r.entry_failures {
            println!(
                "  entry  file_id={} name={:?} off=0x{:X}  {}",
                f.file_id, f.name, f.offset, f.reason
            );
        }
        for c in &r.checksum_examples {
            println!(
                "  block  file_id={} {}.{} stored=0x{:08X} computed=0x{:08X}",
                c.file_id, c.container, c.block, c.stored, c.computed
            );
        }
        for (h, nm) in &r.unresolved_examples {
            println!("  name   unresolved type_hash=0x{h:08X} (entry {:?})", nm);
        }
        println!();
    }

    let total = summary.reports.len();
    let passing = summary.passing();
    println!(
        "{passing}/{total} forge(s) passed every phase-0 oracle; \
         {} entries walked, {} blocks checksummed, {} mismatches",
        summary.total_entries(),
        summary.total_blocks(),
        summary.total_mismatches()
    );

    if passing == total {
        ExitCode::SUCCESS
    } else {
        ExitCode::from(1)
    }
}

/// `diff <a> <b> --grep TEXT` — decode the same `file_id` in two forges and compare the content.
///
/// Answers the question `overlap` cannot: when two forges carry the same `file_id` at different
/// stored sizes (`CLAIMS.md` C62), are they the *same resource* packed differently, or genuinely
/// different content? If the former, the engine's resolution order is a performance detail and a mod
/// forge is safe regardless of precedence; if the latter, order is everything.
fn cmd_diff(args: &[String]) -> ExitCode {
    let mut paths: Vec<PathBuf> = Vec::new();
    let mut grep: Option<String> = None;
    let mut limit: usize = 10;
    let mut examples: usize = 5;
    let mut compare_limit: Option<usize> = None;

    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--grep" => {
                i += 1;
                grep = args.get(i).cloned();
            }
            "--limit" => {
                i += 1;
                limit = args.get(i).and_then(|v| v.parse().ok()).unwrap_or(10);
            }
            "--compare" => {
                i += 1;
                compare_limit = args.get(i).and_then(|v| v.parse().ok());
            }
            "--examples" => {
                i += 1;
                examples = args.get(i).and_then(|v| v.parse().ok()).unwrap_or(5);
            }
            "-h" | "--help" => {
                print!("{USAGE}");
                return ExitCode::SUCCESS;
            }
            other if other.starts_with("--") => {
                eprintln!("ac4map diff: unknown option `{other}`");
                return ExitCode::from(64);
            }
            other => paths.push(PathBuf::from(other)),
        }
        i += 1;
    }

    if paths.len() != 2 {
        eprintln!("ac4map diff: expected exactly two forges\n\n{USAGE}");
        return ExitCode::from(64);
    }

    let label = |p: &PathBuf| {
        p.file_name()
            .map(|n| n.to_string_lossy().into_owned())
            .unwrap_or_default()
    };

    let a = match query::load_entries(&paths[0]) {
        Ok(x) => x,
        Err(e) => {
            eprintln!("ac4map diff: {}: {e}", paths[0].display());
            return ExitCode::from(2);
        }
    };
    let b = match query::load_entries(&paths[1]) {
        Ok(x) => x,
        Err(e) => {
            eprintln!("ac4map diff: {}: {e}", paths[1].display());
            return ExitCode::from(2);
        }
    };

    let mut b_by_id: std::collections::HashMap<u64, &EntryRecord> = std::collections::HashMap::new();
    for e in &b.entries {
        b_by_id.entry(e.file_id).or_insert(e);
    }

    let needle = grep.map(|g| g.to_ascii_lowercase());
    let mut compared = 0usize;
    let mut same = 0usize;
    let mut different = 0usize;
    let mut listed = 0usize;

    println!(
        "{} vs {}\n",
        label(&paths[0]),
        label(&paths[1])
    );

    for ea in &a.entries {
        if ea.file_id == ac4map::layout::GLOBAL_META_FILE_ID || ea.is_placeholder() {
            continue;
        }
        let Some(eb) = b_by_id.get(&ea.file_id) else {
            continue;
        };
        if let Some(n) = &needle {
            if !ea.info.name.to_ascii_lowercase().contains(n) {
                continue;
            }
        }
        // `--compare` bounds how many ids we actually decode: some are 44 MB and the whole set is
        // 903 ids, so a sample is the practical way to get a proportion.
        if let Some(cap) = compare_limit {
            if compared >= cap {
                break;
            }
        }

        match query::diff_datafiles(&paths[0], ea, &paths[1], eb, examples) {
            Ok(d) => {
                compared += 1;
                if d.identical_content() {
                    same += 1;
                } else {
                    different += 1;
                }

                if listed < limit {
                    listed += 1;
                    println!(
                        "{:?}  0x{:016X}  stored {} B vs {} B",
                        ea.info.name, ea.file_id, ea.size_on_disk, eb.size_on_disk
                    );
                    println!(
                        "    {} — {} resources vs {}",
                        d.verdict(),
                        d.a_resources,
                        d.b_resources
                    );
                    for x in &d.examples {
                        println!(
                            "      res 0x{:016X} {:?} (class 0x{:08X})  {:?}  {} B vs {} B, \
                             first diff at {}",
                            x.id,
                            x.name,
                            x.class,
                            x.delta,
                            x.a_len,
                            x.b_len,
                            x.first_diff
                                .map(|o| o.to_string())
                                .unwrap_or_else(|| "n/a".into())
                        );
                    }
                    println!();
                }
            }
            Err(e) => {
                eprintln!("  (0x{:016X} {:?}) {e}", ea.file_id, ea.info.name);
            }
        }
    }

    println!(
        "{compared} shared id(s) compared: {same} identical (same resources, same bytes), \
         {different} different"
    );

    if different == 0 {
        ExitCode::SUCCESS
    } else {
        ExitCode::from(1)
    }
}
/// `view <forge> <html>` — write the interactive editor.
fn cmd_view(args: &[String]) -> ExitCode {
    let mut positional: Vec<PathBuf> = Vec::new();
    let mut datafile: Option<String> = None;
    let mut max: Option<usize> = None;

    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--datafile" => {
                i += 1;
                datafile = args.get(i).cloned();
            }
            "--max" => {
                i += 1;
                max = args.get(i).and_then(|v| v.parse().ok());
            }
            "-h" | "--help" => {
                print!("{USAGE}");
                return ExitCode::SUCCESS;
            }
            other if other.starts_with("--") => {
                eprintln!("ac4map view: unknown option `{other}`");
                return ExitCode::from(64);
            }
            other => positional.push(PathBuf::from(other)),
        }
        i += 1;
    }

    if positional.len() != 2 {
        eprintln!("ac4map view: expected <forge> <html>\n\n{USAGE}");
        return ExitCode::from(64);
    }
    let (src, out) = (&positional[0], &positional[1]);

    println!("reading scene from {}…", src.display());
    let entities = match ac4map::edit::build_scene(src, datafile.as_deref(), max) {
        Ok(e) => e,
        Err(e) => {
            eprintln!("ac4map view: {e}");
            return ExitCode::from(2);
        }
    };
    if entities.is_empty() {
        eprintln!("ac4map view: no placed entities found");
        return ExitCode::from(3);
    }

    let label = src
        .file_name()
        .map(|n| n.to_string_lossy().into_owned())
        .unwrap_or_default();
    let html = ac4map::edit::render_html(&label, &entities);

    if let Some(parent) = out.parent() {
        if !parent.as_os_str().is_empty() {
            let _ = std::fs::create_dir_all(parent);
        }
    }
    if let Err(e) = std::fs::write(out, html) {
        eprintln!("ac4map view: {e}");
        return ExitCode::from(2);
    }

    println!(
        "wrote {} — {} placed entities in a single self-contained page.\n\
         Open it, drag objects, then copy or download the edit list and run:\n\
         \x20 ac4map apply {} <edits.json> <out.forge>",
        out.display(),
        entities.len(),
        src.display()
    );
    ExitCode::SUCCESS
}

/// `apply <forge> <edits.json> <out>` — apply an edit list and write a repacked forge.
fn cmd_apply(args: &[String]) -> ExitCode {
    let positional: Vec<PathBuf> = args
        .iter()
        .filter(|a| !a.starts_with("--"))
        .map(PathBuf::from)
        .collect();
    if positional.len() != 3 {
        eprintln!("ac4map apply: expected <forge> <edits.json> <out>\n\n{USAGE}");
        return ExitCode::from(64);
    }
    let (src, json, out) = (&positional[0], &positional[1], &positional[2]);

    let text = match std::fs::read_to_string(json) {
        Ok(t) => t,
        Err(e) => {
            eprintln!("ac4map apply: reading {} failed: {e}", json.display());
            return ExitCode::from(2);
        }
    };
    let list = match ac4map::edit::parse_edit_list(&text) {
        Ok(l) => l,
        Err(e) => {
            eprintln!("ac4map apply: {e}");
            return ExitCode::from(2);
        }
    };
    if list.moves.is_empty() {
        eprintln!("ac4map apply: the edit list has no moves");
        return ExitCode::from(3);
    }

    println!("applying {} move(s):", list.moves.len());
    for m in &list.moves {
        println!("  {:?}  →  ({:.2}, {:.2}, {:.2})", m.name, m.x, m.y, m.z);
    }

    let (report, write) = match ac4map::edit::apply_edits(src, &list, out) {
        Ok(x) => x,
        Err(e) => {
            eprintln!("ac4map apply: {e}");
            return ExitCode::from(2);
        }
    };

    println!();
    println!("moves applied:      {}", report.moves_applied);
    println!("datafiles touched:  {}", report.datafiles_touched);
    println!("unchanged (skipped):{}", report.unchanged);
    for nf in &report.not_found {
        println!("not found:          {nf}");
    }
    println!(
        "wrote {} — {} bytes (source {}, {:+.0}), {} entries, {} replaced ({} in place), \
         strategy {}",
        write.out.display(),
        write.bytes,
        write.source_bytes,
        write.bytes as i64 - write.source_bytes as i64,
        write.entries,
        write.replaced,
        write.in_place,
        write.strategy
    );

    match ac4map::write::compare_forges(src, out) {
        Ok(c) => println!("verify            {}", c.verdict()),
        Err(e) => println!("verify failed: {e}"),
    }

    let valid = match ac4map::verify::verify_forge(out, None, None) {
        Ok(v) => v,
        Err(e) => {
            eprintln!("ac4map apply: verifying the output failed: {e}");
            return ExitCode::from(2);
        }
    };
    let ok = valid.passed() && report.not_found.is_empty();
    println!(
        "container oracles {}",
        if valid.passed() { "PASS" } else { "FAIL" }
    );
    if ok {
        ExitCode::SUCCESS
    } else {
        ExitCode::from(1)
    }
}

/// `repack <src> <out>` — rebuild a forge with no changes. The write path's smoke test.
fn cmd_repack(args: &[String]) -> ExitCode {
    let Some((src, out)) = two_paths(args) else {
        eprintln!("ac4map repack: expected <src> <out>\n\n{USAGE}");
        return ExitCode::from(64);
    };
    match run_repack(&src, &out) {
        Ok(r) => {
            println!(
                "wrote {} — {} bytes (source {}), {} entries, {} replaced, first blob 0x{:X}, \
                 in_place={} appended={} padded={}",
                r.out.display(),
                r.bytes,
                r.source_bytes,
                r.entries,
                r.replaced,
                r.first_blob,
                r.in_place,
                r.appended,
                r.padded
            );
            ExitCode::SUCCESS
        }
        Err(e) => {
            eprintln!("ac4map repack: {e}");
            ExitCode::from(2)
        }
    }
}

/// `verify-repack <src> <out>` — repack, then compare content against the source.
///
/// This is `DECISIONS.md` D-010's gate: until a no-change repack reproduces the source, no semantic
/// edit is attempted and no claim about writing forges is recorded.
fn cmd_verify_repack(args: &[String]) -> ExitCode {
    let Some((src, out)) = two_paths(args) else {
        eprintln!("ac4map verify-repack: expected <src> <out>\n\n{USAGE}");
        return ExitCode::from(64);
    };

    match run_repack(&src, &out) {
        Ok(r) => println!(
            "repacked {} → {} bytes (from {}), {} entries\n",
            src.display(),
            r.bytes,
            r.source_bytes,
            r.entries
        ),
        Err(e) => {
            eprintln!("ac4map verify-repack: {e}");
            return ExitCode::from(2);
        }
    }

    let cmp = match ac4map::write::compare_forges(&src, &out) {
        Ok(c) => c,
        Err(e) => {
            eprintln!("ac4map verify-repack: compare failed: {e}");
            return ExitCode::from(2);
        }
    };

    println!("{}", cmp.verdict());
    for p in &cmp.identity_problems {
        println!("  identity  {p}");
    }
    for e in &cmp.byte_examples {
        println!("  bytes     {e}");
    }

    // The output must also satisfy the container oracles, names included.
    let dict = ac4map::hashes::Dictionary::load(&ac4map::paths::hashes_hl()).ok();
    let report = match ac4map::verify::verify_forge(&out, dict.as_ref(), None) {
        Ok(r) => r,
        Err(e) => {
            eprintln!("ac4map verify-repack: verifying the output failed: {e}");
            return ExitCode::from(2);
        }
    };
    for o in report.oracles() {
        let status = if !o.evaluated {
            "SKIP"
        } else if o.passed {
            "PASS"
        } else {
            "FAIL"
        };
        println!("  {} {} {}", o.id, status, o.detail);
    }

    let ok = cmp.equivalent() && report.passed();
    if ok {
        println!("\nREPACK ORACLE: PASS");
        ExitCode::SUCCESS
    } else {
        println!("\nREPACK ORACLE: FAIL");
        ExitCode::from(1)
    }
}

fn two_paths(args: &[String]) -> Option<(PathBuf, PathBuf)> {
    let paths: Vec<PathBuf> = args
        .iter()
        .filter(|a| !a.starts_with("--"))
        .map(PathBuf::from)
        .collect();
    if paths.len() != 2 {
        return None;
    }
    Some((paths[0].clone(), paths[1].clone()))
}

fn run_repack(src: &PathBuf, out: &PathBuf) -> Result<ac4map::write::WriteReport, String> {
    let writer = ac4map::write::ForgeWriter::open(src).map_err(|e| e.to_string())?;
    writer.write_to(out).map_err(|e| e.to_string())
}

/// Parse `X,Y,Z`.
fn parse_xyz(s: &str) -> Option<[f32; 3]> {
    let parts: Vec<&str> = s.split(',').map(|p| p.trim()).collect();
    if parts.len() != 3 {
        return None;
    }
    Some([
        parts[0].parse().ok()?,
        parts[1].parse().ok()?,
        parts[2].parse().ok()?,
    ])
}

/// `move <src> <out> NAME --to X,Y,Z` — the first real map edit.
///
/// Finds an entity, replaces its authored translation, rebuilds that one datafile and writes a
/// repacked forge. Everything else is copied verbatim, so the resulting diff is local to the edited
/// entry (`docs/ARCHITECTURE.md`, the writer's design).
fn cmd_move(args: &[String]) -> ExitCode {
    let mut positional: Vec<String> = Vec::new();
    let mut to: Option<[f32; 3]> = None;
    let mut delta: Option<[f32; 3]> = None;
    let mut datafile: Option<String> = None;
    let mut exact = false;

    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--to" => {
                i += 1;
                to = args.get(i).and_then(|v| parse_xyz(v));
                if to.is_none() {
                    eprintln!("ac4map move: --to needs X,Y,Z");
                    return ExitCode::from(64);
                }
            }
            "--delta" => {
                i += 1;
                delta = args.get(i).and_then(|v| parse_xyz(v));
                if delta.is_none() {
                    eprintln!("ac4map move: --delta needs DX,DY,DZ");
                    return ExitCode::from(64);
                }
            }
            "--datafile" => {
                i += 1;
                datafile = args.get(i).cloned();
            }
            "--exact" => exact = true,
            "-h" | "--help" => {
                print!("{USAGE}");
                return ExitCode::SUCCESS;
            }
            other if other.starts_with("--") => {
                eprintln!("ac4map move: unknown option `{other}`");
                return ExitCode::from(64);
            }
            other => positional.push(other.to_string()),
        }
        i += 1;
    }

    if positional.len() != 3 || (to.is_none() && delta.is_none()) {
        eprintln!("ac4map move: expected <src> <out> NAME and --to or --delta\n\n{USAGE}");
        return ExitCode::from(64);
    }

    let src = PathBuf::from(&positional[0]);
    let out = PathBuf::from(&positional[1]);
    let name = positional[2].clone();

    let entries = match query::load_entries(&src) {
        Ok(x) => x.entries,
        Err(e) => {
            eprintln!("ac4map move: {e}");
            return ExitCode::from(2);
        }
    };

    let selected: Vec<&EntryRecord> = match &datafile {
        Some(df) => entries.iter().filter(|e| &e.info.name == df).collect(),
        None => entries.iter().collect(),
    };

    // Find the entity: decode datafiles until a resource name matches.
    let mut found: Option<(usize, u64, String, ac4map::entity::EntityTransform)> = None;
    let mut scanned = 0usize;
    for e in &selected {
        scanned += 1;
        let resources = match query::read_entry_resources(&src, e) {
            Ok(r) => r,
            Err(_) => continue,
        };
        for r in &resources {
            if r.class != ac4map::entity::ENTITY_CLASS {
                continue;
            }
            let hit = if exact {
                r.name == name
            } else {
                r.name.contains(&name)
            };
            if !hit {
                continue;
            }
            if let Ok(Some(t)) = ac4map::entity::parse_transform(r.data()) {
                found = Some((e.global_index as usize, r.id, r.name.clone(), t));
                break;
            }
        }
        if found.is_some() {
            break;
        }
    }

    let Some((global_index, resource_id, entity_name, transform)) = found else {
        eprintln!(
            "ac4map move: no entity matching {name:?} found in {scanned} datafile(s)"
        );
        return ExitCode::from(3);
    };

    let before = transform.translation();
    let after = match (to, delta) {
        (Some(t), _) => t,
        (None, Some(d)) => [before[0] + d[0], before[1] + d[1], before[2] + d[2]],
        (None, None) => unreachable!(),
    };

    println!("entity   {entity_name:?} (0x{resource_id:016X})");
    println!("entry    global index {global_index}, datafile {:?}", entries.iter().find(|e| e.global_index as usize == global_index).map(|e| e.info.name.clone()).unwrap_or_default());
    println!("matrix   at data offset {}, tag {}, {:?}", transform.offset_in_data, transform.hierarchy_tag, transform.located);
    println!(
        "position {:.2}, {:.2}, {:.2}  →  {:.2}, {:.2}, {:.2}",
        before[0], before[1], before[2], after[0], after[1], after[2]
    );

    // Rebuild the resource data, replacing exactly the 64 matrix bytes at the located offset and
    // preserving everything else — including the hierarchy tag byte that precedes the matrix.
    // Dropping that byte would make the replacement one byte short and quietly force the writer down
    // its full-rebuild path.
    let resources_original = match query::read_entry_resources(&src, entries.iter().find(|e| e.global_index as usize == global_index).unwrap()) {
        Ok(r) => r,
        Err(e) => {
            eprintln!("ac4map move: re-reading the entry failed: {e}");
            return ExitCode::from(2);
        }
    };
    let original = resources_original.iter().find(|r| r.id == resource_id).unwrap();
    let d = original.data();
    let mut new_data = Vec::with_capacity(d.len());
    new_data.extend_from_slice(&d[..transform.offset_in_data]);
    new_data.extend_from_slice(&transform.with_translation(after).to_bytes());
    new_data.extend_from_slice(&d[transform.offset_in_data + 64..]);
    debug_assert_eq!(
        new_data.len(),
        d.len(),
        "a transform edit must preserve the serialized length"
    );

    let mut writer = match ac4map::write::ForgeWriter::open(&src) {
        Ok(w) => w,
        Err(e) => {
            eprintln!("ac4map move: {e}");
            return ExitCode::from(2);
        }
    };
    if let Err(e) = writer.replace_resource_data(global_index, resource_id, &new_data) {
        eprintln!("ac4map move: {e}");
        return ExitCode::from(2);
    }
    let (surgical, rebuilt) = writer.paths_taken();
    println!("path     {surgical} surgical (block-level), {rebuilt} full datafile rebuild");
    if let Some(why) = writer.last_fallback() {
        println!("         fell back because: {why}");
    }
    match writer.write_to(&out) {
        Ok(r) => println!(
            "wrote {} — {} bytes (source {}, {:+.0}), {} entries, {} replaced \
             ({} in place, {} appended, +{} bytes)",
            r.out.display(),
            r.bytes,
            r.source_bytes,
            r.bytes as i64 - r.source_bytes as i64,
            r.entries,
            r.replaced,
            r.in_place,
            r.appended,
            r.appended_bytes
        ),
        Err(e) => {
            eprintln!("ac4map move: {e}");
            return ExitCode::from(2);
        }
    }

    // Prove the edit landed and nothing else moved.
    match ac4map::write::compare_forges(&src, &out) {
        Ok(c) => println!("verify   {}", c.verdict()),
        Err(e) => eprintln!("ac4map move: comparison failed: {e}"),
    }
    ExitCode::SUCCESS
}

/// `export <forge> <csv>` — dump every entity's name, id and position.
fn cmd_export(args: &[String]) -> ExitCode {
    let positional: Vec<PathBuf> = args
        .iter()
        .filter(|a| !a.starts_with("--"))
        .map(PathBuf::from)
        .collect();
    if positional.len() != 2 {
        eprintln!("ac4map export: expected <forge> <csv>\n\n{USAGE}");
        return ExitCode::from(64);
    }
    let (src, csv) = (&positional[0], &positional[1]);

    let entries = match query::load_entries(src) {
        Ok(x) => x.entries,
        Err(e) => {
            eprintln!("ac4map export: {e}");
            return ExitCode::from(2);
        }
    };

    let mut out = String::from("datafile,resource_id,entity_name,x,y,z,tag,check\n");
    let mut n = 0usize;
    for e in &entries {
        // v26 zero-size placeholder slot: no datafile.
        if e.is_placeholder() {
            continue;
        }
        let resources = match query::read_entry_resources(src, e) {
            Ok(r) => r,
            Err(_) => continue,
        };
        for r in &resources {
            if r.class != ac4map::entity::ENTITY_CLASS {
                continue;
            }
            if let Ok(Some(t)) = ac4map::entity::parse_transform(r.data()) {
                let p = t.translation();
                out.push_str(&format!(
                    "{},{:#018X},{},{:.3},{:.3},{:.3},{},{:?}\n",
                    e.info.name, r.id, r.name, p[0], p[1], p[2], t.hierarchy_tag, t.check
                ));
                n += 1;
            }
        }
    }

    if let Some(parent) = csv.parent() {
        if !parent.as_os_str().is_empty() {
            let _ = std::fs::create_dir_all(parent);
        }
    }
    if let Err(e) = std::fs::write(csv, out) {
        eprintln!("ac4map export: {e}");
        return ExitCode::from(2);
    }
    println!("wrote {} entities to {}", n, csv.display());
    ExitCode::SUCCESS
}

/// `entries <forge>` — list a forge's table contents. Reads no resource data.
///
/// This is the empirical check on the entity layout (`docs/FORMATS.md` §2.1): if the GlobalMatrix
/// offset or the translation element were wrong, the matrices would fail the structural test or the
/// positions would be nonsense. Both are reported, so the assumption is visible either way.
fn cmd_entities(args: &[String]) -> ExitCode {
    let mut forge: Option<PathBuf> = None;
    let mut datafile: Option<String> = None;
    let mut grep: Option<String> = None;
    let mut limit: usize = 25;
    let mut all = false;
    let mut stats_only = false;

    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--datafile" => {
                i += 1;
                datafile = args.get(i).cloned();
            }
            "--grep" => {
                i += 1;
                grep = args.get(i).cloned();
            }
            "--limit" => {
                i += 1;
                limit = args.get(i).and_then(|v| v.parse().ok()).unwrap_or(25);
            }
            "--all" => all = true,
            "--stats" => stats_only = true,
            "-h" | "--help" => {
                print!("{USAGE}");
                return ExitCode::SUCCESS;
            }
            other if other.starts_with("--") => {
                eprintln!("ac4map entities: unknown option `{other}`");
                return ExitCode::from(64);
            }
            other => forge = Some(PathBuf::from(other)),
        }
        i += 1;
    }

    let Some(path) = forge else {
        eprintln!("ac4map entities: expected a forge path\n\n{USAGE}");
        return ExitCode::from(64);
    };

    let entries = match query::load_entries(&path) {
        Ok(x) => x.entries,
        Err(e) => {
            eprintln!("ac4map entities: {e}");
            return ExitCode::from(2);
        }
    };

    let selected: Vec<&EntryRecord> = match &datafile {
        Some(name) => entries.iter().filter(|e| &e.info.name == name).collect(),
        None if all => entries.iter().collect(),
        None => entries.iter().take(40).collect(),
    };

    if selected.is_empty() {
        eprintln!("ac4map entities: no datafile matched");
        return ExitCode::from(2);
    }

    let needle = grep.map(|g| g.to_ascii_lowercase());

    // Summary counters.
    let mut datafiles = 0usize;
    let mut entities = 0usize;
    let mut placed = 0usize;
    let mut identity = 0usize;
    let mut unparsed = 0usize;
    let mut valid = 0usize;
    let mut suspect = 0usize;
    let mut tags: std::collections::BTreeMap<u8, usize> = std::collections::BTreeMap::new();
    let mut examples: Vec<[f32; 3]> = Vec::new();
    let mut printed = 0usize;

    for e in &selected {
        // v26 zero-size placeholder slot: no datafile, not an error.
        if e.is_placeholder() {
            continue;
        }
        let resources = match query::read_entry_resources(&path, e) {
            Ok(r) => r,
            Err(err) => {
                eprintln!("  ({}: {err})", e.info.name);
                continue;
            }
        };
        datafiles += 1;

        for r in &resources {
            if r.class != ac4map::entity::ENTITY_CLASS {
                continue;
            }
            let d = r.data();
            match ac4map::entity::parse_transform(d) {
                Ok(Some(t)) => {
                    entities += 1;
                    *tags.entry(t.hierarchy_tag).or_default() += 1;
                    match t.check {
                        ac4map::entity::MatrixCheck::Valid => valid += 1,
                        ac4map::entity::MatrixCheck::OrthogonalitySuspect => suspect += 1,
                        ac4map::entity::MatrixCheck::NotAMatrix => {}
                    }
                    if t.is_identity() {
                        identity += 1;
                    } else {
                        placed += 1;
                        if examples.len() < 12 {
                            examples.push(t.translation());
                        }
                    }

                    if stats_only {
                        continue;
                    }
                    if let Some(n) = &needle {
                        if !r.name.to_ascii_lowercase().contains(n) {
                            continue;
                        }
                    }
                    if printed < limit {
                        printed += 1;
                        let p = t.translation();
                        println!(
                            "  0x{:016X} {:<44} {:>10.1},{:>10.1},{:>10.1}  tag={} {:?} {:?}",
                            r.id, r.name, p[0], p[1], p[2], t.hierarchy_tag, t.located, t.check
                        );
                    }
                }
                Ok(None) => unparsed += 1,
                Err(_) => unparsed += 1,
            }
        }
    }

    println!();
    println!("datafiles read:        {datafiles}");
    println!("Entity resources:      {entities}");
    println!("  placed (non-identity): {placed}");
    println!("  identity matrix:      {identity}");
    println!("  matrix not found:     {unparsed}");
    println!("  matrix check:         {valid} valid, {suspect} orthogonality-suspect");
    print!("  hierarchy tags:       ");
    for (k, v) in &tags {
        print!("{k}={v} ");
    }
    println!();
    if !examples.is_empty() {
        println!("  sample translations:");
        for p in &examples {
            println!("    {:>10.1}, {:>10.1}, {:>10.1}", p[0], p[1], p[2]);
        }
    }
    ExitCode::SUCCESS
}

fn cmd_entries(args: &[String]) -> ExitCode {
    let mut forge: Option<PathBuf> = None;
    let mut grep: Option<String> = None;
    let mut limit: usize = 200;

    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--grep" => {
                i += 1;
                grep = args.get(i).cloned();
            }
            "--limit" => {
                i += 1;
                limit = args.get(i).and_then(|v| v.parse().ok()).unwrap_or(200);
            }
            "-h" | "--help" => {
                print!("{USAGE}");
                return ExitCode::SUCCESS;
            }
            other if other.starts_with("--") => {
                eprintln!("ac4map entries: unknown option `{other}`");
                return ExitCode::from(64);
            }
            other => forge = Some(PathBuf::from(other)),
        }
        i += 1;
    }

    let Some(path) = forge else {
        eprintln!("ac4map entries: expected a forge path\n\n{USAGE}");
        return ExitCode::from(64);
    };

    let fe = match query::load_entries(&path) {
        Ok(x) => x,
        Err(e) => {
            eprintln!("ac4map entries: {e}");
            return ExitCode::from(2);
        }
    };

    let label = path
        .file_name()
        .map(|n| n.to_string_lossy().into_owned())
        .unwrap_or_default();
    println!(
        "{label}: {} entries, {} distinct file_ids, DataHeader1 claims {}",
        fe.entries.len(),
        fe.distinct_ids(),
        fe.header.entry_count
    );

    let rows: Vec<&EntryRecord> = match &grep {
        Some(g) => fe.grep(g, limit),
        None => fe.entries.iter().take(limit).collect(),
    };

    println!(
        "{:>6}  {:<18} {:<12} {:>14}  {}",
        "idx", "file_id", "type_hash", "size", "name"
    );
    for e in rows {
        println!(
            "{:>6}  0x{:016X}   0x{:08X} {:>14}  {}",
            e.global_index, e.file_id, e.info.type_hash, e.size_on_disk, e.info.name
        );
    }
    ExitCode::SUCCESS
}

/// `overlap <a> <b>...` — is one forge's content addressed by the same `file_id`s as another's?
///
/// This is the empirical test behind `CLAIMS.md` C41 / `DECISIONS.md` D-012: a `file_id`-keyed
/// override layer needs collisions, and additional content needs none.
fn cmd_overlap(args: &[String]) -> ExitCode {
    let mut paths: Vec<PathBuf> = Vec::new();
    let mut limit: usize = 20;

    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--limit" => {
                i += 1;
                limit = args.get(i).and_then(|v| v.parse().ok()).unwrap_or(20);
            }
            "-h" | "--help" => {
                print!("{USAGE}");
                return ExitCode::SUCCESS;
            }
            other if other.starts_with("--") => {
                eprintln!("ac4map overlap: unknown option `{other}`");
                return ExitCode::from(64);
            }
            other => paths.push(PathBuf::from(other)),
        }
        i += 1;
    }

    if paths.len() < 2 {
        eprintln!("ac4map overlap: expected a base forge and at least one other\n\n{USAGE}");
        return ExitCode::from(64);
    }

    let label = |p: &PathBuf| {
        p.file_name()
            .map(|n| n.to_string_lossy().into_owned())
            .unwrap_or_default()
    };

    let a = match query::load_entries(&paths[0]) {
        Ok(x) => x,
        Err(e) => {
            eprintln!("ac4map overlap: {}: {e}", paths[0].display());
            return ExitCode::from(2);
        }
    };

    println!(
        "base: {} — {} entries, {} distinct file_ids\n",
        label(&paths[0]),
        a.entries.len(),
        a.distinct_ids()
    );

    for b_path in &paths[1..] {
        let b = match query::load_entries(b_path) {
            Ok(x) => x,
            Err(e) => {
                eprintln!("ac4map overlap: {}: {e}", b_path.display());
                return ExitCode::from(2);
            }
        };

        let o = query::overlap(&label(&paths[0]), &a, &label(b_path), &b, limit);

        println!(
            "{} — {} entries, {} distinct file_ids",
            label(b_path),
            o.b_entries,
            o.b_ids
        );
        println!("  {}", o.verdict());
        for x in &o.examples {
            println!(
                "    0x{:016X}  base={:?} (0x{:08X}, {} B)  other={:?} (0x{:08X}, {} B)  \
                 same_class={} size_differs={}",
                x.file_id,
                x.a_name,
                x.a_type,
                x.a_size,
                x.b_name,
                x.b_type,
                x.b_size,
                x.same_type(),
                x.sizes_differ()
            );
        }
        println!();
    }

    ExitCode::SUCCESS
}

const KNOWN_HASHES: &[u8] = include_bytes!("../../ac4map-studio/data/known-hashes.bin");

/// `build-mod <forge> <edits.json> <name> <out root>`.
fn cmd_build_mod(args: &[String]) -> ExitCode {
    use ac4map::modmap::Companions;
    let (args, mode) = match args {
        [a @ .., m] if m == "--no-companions" => (a, Companions::Keep),
        _ => (args, Companions::Embed),
    };
    let [src, json, name, out] = args else {
        eprintln!("ac4map build-mod: expected <forge> <edits.json> <name> <out root> [--no-companions]");
        return ExitCode::from(64);
    };
    let run = || -> Result<Vec<String>, String> {
        let text = std::fs::read_to_string(json).map_err(|e| format!("{json}: {e}"))?;
        let edits: ac4map::modmap::MapEdits = serde_json::from_str(&text).map_err(|e| format!("the edit list {json} is damaged ({e})"))?;
        // Everything else the build reads (the game's own data, other maps, DLC) comes from the base forge's folder.
        if std::env::var_os("AC4MAP_GAME_DIR").is_none() {
            if let Some(dir) = std::path::Path::new(src.as_str()).parent().filter(|d| !d.as_os_str().is_empty()) {
                std::env::set_var("AC4MAP_GAME_DIR", dir);
            }
        }
        // The name list: the full one when this PC has it (AC4MAP_HASHES), else the one built into this program.
        let dict = if std::env::var_os("AC4MAP_HASHES").is_some() { Dictionary::load(&paths::hashes_hl()).map_err(|e| e.to_string())? } else { Dictionary::from_hashes(KNOWN_HASHES) };
        ac4map::modmap::build(src.as_ref(), &edits, name, out.as_ref(), &dict, mode)
    };
    match run() {
        Ok(log) => {
            log.iter().for_each(|l| println!("{l}"));
            ExitCode::SUCCESS
        }
        Err(e) => {
            eprintln!("ac4map build-mod: {e}");
            ExitCode::from(2)
        }
    }
}

/// `sibling-check <forge> <datafile>`.
fn cmd_sibling_check(args: &[String]) -> ExitCode {
    let [src, df] = args else {
        eprintln!("ac4map sibling-check: expected <forge> <datafile>");
        return ExitCode::from(64);
    };
    let run = || -> Result<(usize, usize), String> {
        let dict = Dictionary::load(&paths::hashes_hl()).map_err(|e| e.to_string())?;
        let fe = query::load_entries(src.as_ref()).map_err(|e| e.to_string())?;
        if fe.header.is_v26() {
            return Err("forge v26 is read-only: sibling-check is not supported on v26 (v27 datafile parser only)".into());
        }
        let entries = fe.entries;
        let e = entries.iter().find(|e| &e.info.name == df).ok_or("no such datafile")?;
        let raw = query::read_entry_bytes(src.as_ref(), e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?;
        let d = ac4map::datafile::Datafile::parse(&raw)?;
        let mut ext: std::collections::HashSet<u64> = entries.iter().map(|e| e.file_id).collect();
        ext.extend(d.records.iter().map(|r| r.id));
        let ents: Vec<_> = d.records.iter().filter(|r| r.class == ac4map::entity::ENTITY_CLASS).collect();
        let stem = |n: &str| n.trim_end_matches(|c: char| c.is_ascii_digit()).to_string();
        let (mut pairs, mut bad) = (0, 0);
        for (i, a) in ents.iter().enumerate() {
            for b in &ents[i + 1..] {
                if stem(&a.name) != stem(&b.name) || a.body.len() != b.body.len() {
                    continue;
                }
                let (shared, left) = ac4map::modmap::sibling_check(a, b, &ext, &dict)?;
                pairs += 1;
                if shared + left > 0 {
                    bad += 1;
                }
                println!("{} / {}: ids shared {shared}, unexplained bytes {left}", a.name, b.name);
            }
        }
        Ok((pairs, bad))
    };
    match run() {
        Ok((pairs, bad)) => {
            println!("{pairs} pairs, {bad} not fully explained");
            if bad == 0 && pairs > 0 { ExitCode::SUCCESS } else { ExitCode::from(1) }
        }
        Err(e) => {
            eprintln!("ac4map sibling-check: {e}");
            ExitCode::from(2)
        }
    }
}
