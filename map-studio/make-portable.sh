#!/bin/bash
# Build the Map Studio folder that runs on any PC with the game: dist/Map Studio.
set -e
cd "$(dirname "$0")"
S=$'\x1f'  # the project's path has spaces, so the flags are separated with this
export CARGO_ENCODED_RUSTFLAGS="-Ctarget-feature=+crt-static${S}--remap-path-prefix=$(cygpath -w "$HOME")=home"
cargo build --release -p ac4map-studio --target-dir target/portable
D="dist/Map Studio"; mkdir -p "$D"
cp target/portable/release/ac4map-studio.exe "$D/Map Studio.exe"
cat > "$D/Read me.txt" <<'T'
MAP STUDIO - make and share maps for Assassin's Creed IV Black Flag

You need
- your own copy of the game on this PC (the PC version from 2013)
- the Community Patches mod, with its "ModPackages" module, in the game folder

Start
Double-click "Map Studio.exe". The editor opens in your browser. Keep the black window open while you use it.
If it can't find the game, make a text file called "game folder.txt" next to it with the game's folder in it.

Play a map someone sent you
Press "Add a map..." and pick the .ac4map file. Then press "Put in game" and start the game.

Share your own
Press "Share" and send the .ac4map file from your downloads. Don't send the files from the game's Mods folder:
those contain parts of the game.

Your maps are kept in "My maps". "Remove from game" takes a map out of the game again.
The game's own files are only read, never changed.

Made with three.js (MIT licence, (c) three.js authors). Name list from AC4Tweaker.
T
grep -acE "Users.Administrator" "$D/Map Studio.exe" || true
ls -la "$D"
