#!/bin/bash
# D:\AC4-ROPE\mainmirror = AC4-MAIN\game as it is now (files over 20 MB and all .forge hardlinked, never written; the rest
# copied), then: AC4Rope + AC4Hotswap out, Mods\RopeAim in, pilot plugin (AC4Coop.asi) in for automated boot.
set -e
src=/d/AC4-MAIN/game; dst=/d/AC4-ROPE/mainmirror
[ -e "$dst" ] && { echo exists; exit 1; }
cd "$src"
find . -type f ! -name "*.log" ! -name "*.dmp" | while read -r f; do
  mkdir -p "$dst/$(dirname "$f")"
  sz=$(stat -c %s "$f")
  if [[ "$f" == *.forge || $sz -gt 20000000 ]]; then ln "$f" "$dst/$f"; else cp -p "$f" "$dst/$f"; fi
done
cd "$dst/plugins"; mkdir -p ../removed; mv AC4Rope.asi AC4Rope.ini AC4Hotswap.asi AC4Hotswap.ini ../removed/
cp /d/AC4-ROPE/game/plugins/AC4Coop.asi /d/AC4-ROPE/game/plugins/AC4Coop.ini .
mkdir -p "$dst/Mods/RopeAim"; cp /d/AC4-ROPE/game/Mods/RopeAim/DataPC_RopeAim.forge "$dst/Mods/RopeAim/"
echo done; du -sh --apparent-size "$dst" 2>/dev/null | tail -1
