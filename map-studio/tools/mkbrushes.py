"""Ground brushes for the in-game editor's Paint tab -> MapCreator/brushes.txt ("Name|mode|spacing m|hexid,hexid,...").
mode scatter = pieces strewn at random turns; tile = laid edge to edge on a grid at the current turn (floors).
usage: mkbrushes.py <MapCreator dir>"""
import sys
root = sys.argv[1]
ids = {}
for l in open(f'{root}/catalog.txt', encoding='utf-8'):
    k, frm, cell, hid, name = l.rstrip('\n').split('\t')
    ids.setdefault(name, hid)
BRUSHES = [
    ('Tall grass', 'scatter', 2.5, ['GEN_Stalking_Shrubs_01A', 'GEN_Stalking_Shrubs_02A', 'GEN_Stalking_Shrubs_03A']),
    ('Bushes and ferns', 'scatter', 2.0, ['CIT_Small_Bush_01A', 'HAV_Small_Bush_01A', 'HAV_Medium_Bush_01A', 'CIT_Medium_Bush_01A', 'SEL_Jungle_Fern_01A_NG', 'SEL_Jungle_Plant_Leaves_01A_NG', 'SEL_Jungle_Plant_Leaves_02A_NG']),
    ('Beaten path', 'scatter', 2.2, ['GEN_StreetDirt_01A', 'GEN_StreetDirt_01B', 'GEN_StreetDirt_01C', 'HAV_StreetDirt_01D']),
    ('Stone paving', 'scatter', 1.8, ['CAR_F_Debris_Floortiles_A', 'CAR_F_Debris_Floortiles_B', 'CAR_F_Debris_PathTiles', 'CAR_F_Debris_PathTiles_02', 'CAR_R_Ruins_FloorPiece_01A']),
    ('Rocks and pebbles', 'scatter', 2.0, ['CAR_F_SmallRocks_01', 'CAR_F_SmallRocks_02', 'CAR_F_SmallRocks_03', 'CAR_C_SmallRocks_01A', 'CAR_C_SmallRocks_02A', 'CAR_C_Bahia_SmallRocks_01A', 'CAR_F_FlatRock_03']),
    ('Wood floor', 'tile', 3.0, ['CAR_C_PlankFloor_33_01A']),
    ('Loose planks', 'scatter', 2.0, ['CAR_C_Bahia_Debris_Planks_01A', 'CAR_C_Bahia_Debris_Planks_01B', 'CAR_C_Bahia_Debris_Planks_03A', 'CAR_C_Float_Planks_02A', 'CIT_WoodPlank_01A']),
    ('Brick rubble', 'scatter', 2.0, ['CAR_F_BrickRubble_Small_01', 'CAR_F_Debris_ScatteredBrick_01A', 'CAR_F_Debris_SmallBrickPile_01A', 'CAR_C_WallRubble_01A', 'NAS_FOR_StoneDebris01A']),
    ('Sand and rock', 'scatter', 3.0, ['GEN_RockSand_02']),
]
skip = set(sys.argv[2].split(',')) if len(sys.argv) > 2 else set()
with open(f'{root}/brushes.txt', 'w') as o:
    for name, mode, sp, pieces in BRUSHES:
        have = [ids[p] for p in pieces if p in ids and ids[p] not in skip]
        if have:
            o.write(f'{name}|{mode}|{sp}|{",".join(have)}\n')
        print(name, len(have), 'of', len(pieces))
