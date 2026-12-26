"""Downloads the CC0 PBR texture sets used by the city from Poly Haven (https://polyhaven.com, CC0 1.0).

Output: Tools/AssetPipeline/data/textures/<slot>_{d,n,arm}.jpg (git-ignored; re-run to restore).
"""
import concurrent.futures as cf
import json
import pathlib
import sys

import requests

UA = {"User-Agent": "city-asset-pipeline/0.2"}
OUT = pathlib.Path(__file__).resolve().parent / "data" / "textures"
SLOTS = {  # material slot -> Poly Haven asset
    "asphalt": "asphalt_02", "sett": "patterned_cobblestone", "sidewalk": "concrete_pavers", "paving": "pavement_04",
    "promenade": "large_square_pattern_01", "granite": "granite_tile_04", "plaster": "plastered_wall",
    "plaster_old": "grey_plaster_02", "plaster_damaged": "damaged_plaster", "ashlar": "stone_tile_wall",
    "sandstone": "sandstone_blocks_08", "rubble": "rough_block_wall", "blocks": "medieval_blocks_03",
    "brick": "medieval_red_brick", "rooftile": "clay_roof_tiles_02", "rooftile_old": "clay_roof_tiles",
    "siding": "exterior_wall_cladding_03", "marble": "marble_01", "grass": "leafy_grass", "bark": "bark_platanus",
    "concrete": "concrete_wall_008", "concrete_dirty": "concrete_wall_006", "flatroof": "concrete_floor_02",
    "shutter": "painted_metal_shutter", "lead": "bitumen", "planks": "dark_wooden_planks", "corrugated": "corrugated_iron_02",
}


def one(item):
    slot, aid = item
    files = requests.get(f"https://api.polyhaven.com/files/{aid}", headers=UA, timeout=60).json()
    done = []
    for key, short in (("Diffuse", "d"), ("nor_dx", "n"), ("arm", "arm")):
        dst = OUT / f"{slot}_{short}.jpg"
        if dst.exists():
            done.append(short)
            continue
        entry = files.get(key)
        if not entry:
            done.append(f"!{short}")
            continue
        r = requests.get(entry["2k"]["jpg"]["url"], headers=UA, timeout=180)
        r.raise_for_status()
        dst.write_bytes(r.content)
        done.append(short)
    info = requests.get(f"https://api.polyhaven.com/info/{aid}", headers=UA, timeout=60).json()
    dim = info.get("dimensions") or [2000, 2000]
    return slot, aid, done, dim[0] / 1000.0, ", ".join(info.get("authors", {}))


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    with cf.ThreadPoolExecutor(8) as ex:
        res = list(ex.map(one, SLOTS.items()))
    meta = {s: {"asset": a, "size_m": d, "authors": au} for s, a, _, d, au in res}
    (OUT / "textures.json").write_text(json.dumps(meta, indent=1), encoding="utf-8")
    for r in res:
        print(*r)
    return 0


if __name__ == "__main__":
    sys.exit(main())
