#!/bin/sh
# Shells and throwing knives in Black Flag's 28 stores (Rechargeables tab), data only. Needs FcWheel (knife item + UI).
# Tool: ac4map worktree ../../ac4map-stores (branch stores-carry), examples/stores.rs = shop edit + modmap::carry.
#   cargo build --release --example stores   (CARGO_TARGET_DIR=D:/Default Project/heavy/target-ac4map-stores)
# Usage: sh make_stores.sh <game folder> <out root>. Check: verstores.py (cells differ only by the added entries and
# renamed ids; renamed files equal retail after the id map).
G=$1; O=$2; X="D:/Default Project/heavy/target-ac4map-stores/release/examples/stores.exe"
export AC4MAP_GAME_DIR="$G"
"$X" "$G/DataPC_Havana.forge" FcStoresHavana "$O" 30FCBB1000 29816cce8 29816cce9 29816ccea 29816d974 29816d993 29816f508 29816f540 29816f544 29816f588 29816f5c3 29816f624
"$X" "$G/DataPC_Kingston.forge" FcStoresKingston "$O" 30FCBB2000 60b30944f 60b309450 60b309453 60b30a393 60b30a500 60b30a51a 60b30a5d8 60b30a5e0
"$X" "$G/DataPC_Nassau.forge" FcStoresNassau "$O" 30FCBB3000 5f1963b5a 5f1963b5b 5f7888df5 5f7888e6d
"$X" "$G/DataPC_CaribbeanSea.forge" FcStoresSea "$O" 30FCBB4000 373caaeee 6a8ed16d4 6a8ed1805 6a8ed1c2c
"$X" "$G/DataPC_Hideout.forge" FcStoresInagua "$O" 30FCBB5000 825b2d957
