"""Downloads every tagged OpenStreetMap object of a region (config json as argument) via Overpass.

OpenStreetMap data (c) OpenStreetMap contributors, ODbL 1.0. Raw files stay local (git-ignored).
"""
import json
import pathlib
import sys
import time

import requests

HERE = pathlib.Path(__file__).resolve().parent
URLS = ["https://overpass-api.de/api/interpreter", "https://overpass.private.coffee/api/interpreter"]
UA = {"User-Agent": "city-gis-pipeline/0.2"}


def main():
    cfg = json.loads((HERE / sys.argv[1]).read_text(encoding="utf-8"))
    out = HERE / "data" / "raw" / f'osm_{cfg["region"]}.json'
    if out.exists() and "--force" not in sys.argv:
        print("exists", out)
        return 0
    b = cfg["bbox"]
    bb = f'{b["south"]},{b["west"]},{b["north"]},{b["east"]}'
    q = f'[out:json][timeout:240][bbox:{bb}];(way[~"."~"."];relation[building];relation["building:part"];' \
        f'relation[type=multipolygon];node[~"."~"."];);out geom;'
    for attempt in range(6):
        url = URLS[attempt % len(URLS)]
        try:
            r = requests.post(url, data={"data": q}, headers=UA, timeout=300)
            if r.ok:
                d = r.json()
                out.write_text(json.dumps(d), encoding="utf-8")
                print("saved", len(d["elements"]), out.stat().st_size // 1024, "KB")
                return 0
            print(url, r.status_code)
        except Exception as e:  # noqa: BLE001
            print(url, repr(e)[:200])
        time.sleep(8 * (attempt + 1))
    return 1


if __name__ == "__main__":
    sys.exit(main())
