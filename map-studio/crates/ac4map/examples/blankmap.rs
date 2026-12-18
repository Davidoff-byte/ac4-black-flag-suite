//! Build a blank map. args: name, sea|island, x, y, z, out
fn main() {
    let a: Vec<String> = std::env::args().skip(1).collect();
    let p = |i: usize| a[i].parse::<f32>().unwrap();
    let edits: ac4map::modmap::MapEdits = serde_json::from_value(serde_json::json!({"own": {"land": a[1], "start": [p(2), p(3), p(4)]}})).unwrap();
    let game = ac4map::paths::game_dir();
    let dict = ac4map::hashes::Dictionary::load(&ac4map::paths::hashes_hl()).unwrap();
    match ac4map::modmap::build(&game.join(ac4map::newmap::COZUMEL.forge), &edits, &a[0], std::path::Path::new(&a[5]), &dict, ac4map::modmap::Companions::Embed) {
        Ok(l) => l.iter().for_each(|l| println!("{l}")),
        Err(e) => { eprintln!("{e}"); std::process::exit(1) }
    }
}
