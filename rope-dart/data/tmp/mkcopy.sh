#!/bin/bash
# New test copy D:\AC4-ROPE\game: big .forge files hardlinked from AC4-MOVESDK\game (never write to them), the rest real
# copies, then the retired ROPE copy's own files on top.
set -e
src=/d/AC4-MOVESDK/game; dst=/d/AC4-ROPE/game
[ -e "$dst" ] && { echo "exists"; exit 1; }
cd "$src"
find . -type f | while read -r f; do
  case "$f" in
    *.log|*_build_*|*crashctx*|./AC4Coop_save_backup/*) continue;;
  esac
  mkdir -p "$dst/$(dirname "$f")"
  case "$f" in
    *.forge) ln "$f" "$dst/$f";;
    *) cp "$f" "$dst/$f";;
  esac
done
cd "$dst"; unzip -o -q /d/AC4-RE/retired-copies/ROPE-game-own-files.zip -x 'plugins/phase1_log_*' 'plugins/*_build_*' 'plugins/AC4Hotswap.*.log'
echo done; ls "$dst" | wc -l; ls "$dst/plugins" | head -40
