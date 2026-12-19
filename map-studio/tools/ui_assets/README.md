# AC4 UI assets for the in-game editor (MapCreator\ui)

Taken from the player's own game files; nothing from the game is committed.

1. `py -3.14 uitexall.py` - every Scaleform TextureMap (class 0xA2B7E917) in DataPC_patch/extra as PNG. Stored bottom-up:
   flip vertically before use.
2. `py -3.14 swfrender.py OUT Buttons_PC` - the swf with each GFx external image (tag 246: id, declared w/h, "0x<MapDesc id>")
   replaced by DefineBitsLossless2 of the whole (flipped) atlas, plus OUT/Buttons_PC.dims.json.
3. ffdec `-swf2xml`, `py -3.14 swffix.py in.xml dims.json out.xml` (fill matrices from declared size to atlas size:
   scaleX/rotateSkew0 x dw/aw, scaleY/rotateSkew1 x dh/ah), ffdec `-xml2swf`, then `-zoom 3 -export sprite`: frame 2 ("dark")
   of A/B/X/Y/LB/RB/LT/RT/LS/RS/Start/Back/Dpad/Up/Down/Left/Right -> ui\glyphs\*.png (cropped).
4. Font: ffdec `-export font` of any layout swf -> EagleSans Regular (popupOverlayLayout has the full 308-glyph one).
5. Textures copied (flipped): selector, descbox, descedge, linegrad, linefade, check, choicebg, taskbg, ... (see overlay.cpp Ui()).
