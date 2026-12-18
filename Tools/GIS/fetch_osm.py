"""Downloads OpenStreetMap data for the region in galata_config.json via the Overpass API.

OpenStreetMap data (c) OpenStreetMap contributors, licensed under the Open Database License (ODbL) 1.0.
Raw downloads go to Tools/GIS/data/raw/ (git-ignored). Re-run safely: existing files are kept unless --force.
"""
import json
import pathlib
import sys
import time

import xml.etree.ElementTree as ET

import requests

HERE = pathlib.Path(__file__).resolve().parent
RAW = HERE / "data" / "raw"
ENDPOINTS = ["https://overpass-api.de/api/interpreter"]
USER_AGENT = "IstanbulLivingCity-GIS/0.1 (game prototype; data pipeline)"


def build_query(b):
    bb = f'{b["south"]},{b["west"]},{b["north"]},{b["east"]}'
    return f"""[out:json][timeout:180];
(
  way["highway"]({bb});
  way["building"]({bb});
  relation["building"]({bb});
  way["natural"="coastline"]({bb});
  way["man_made"~"pier|quay|breakwater"]({bb});
  way["natural"="water"]({bb});
  relation["natural"="water"]({bb});
  way["landuse"]({bb});
  way["leisure"]({bb});
  nwr["name"~"Galata Kulesi"]({bb});
  nwr["railway"~"tram|funicular|subway|light_rail"]({bb});
);
out geom;"""


OSM_API = "https://api.openstreetmap.org/api/0.6/map"


def fetch_osm_api(b, tiles=2):
    """Fallback: OSM editing API /map in tiles (small areas only), converted to Overpass 'out geom' JSON shape."""
    nodes, ways, rels = {}, {}, {}
    dlat = (b["north"] - b["south"]) / tiles
    dlon = (b["east"] - b["west"]) / tiles
    for i in range(tiles):
        for j in range(tiles):
            bbox = (b["west"] + j * dlon, b["south"] + i * dlat, b["west"] + (j + 1) * dlon, b["south"] + (i + 1) * dlat)
            url = OSM_API + "?bbox=" + ",".join(f"{v:.6f}" for v in bbox)
            r = requests.get(url, headers={"User-Agent": USER_AGENT}, timeout=240)
            r.raise_for_status()
            root = ET.fromstring(r.content)
            for el in root:
                tags = {t.get("k"): t.get("v") for t in el.findall("tag")}
                if el.tag == "node":
                    nodes[el.get("id")] = (float(el.get("lat")), float(el.get("lon")), tags)
                elif el.tag == "way":
                    ways[el.get("id")] = ([nd.get("ref") for nd in el.findall("nd")], tags)
                elif el.tag == "relation":
                    rels[el.get("id")] = ([(m.get("type"), m.get("ref"), m.get("role")) for m in el.findall("member")], tags)
            print(f"tile {i},{j}: nodes={len(nodes)} ways={len(ways)} relations={len(rels)}")
            time.sleep(1.0)

    def geom(refs):
        pts = [nodes[r] for r in refs if r in nodes]
        return [{"lat": p[0], "lon": p[1]} for p in pts] if len(pts) == len(refs) else None

    elements = []
    for nid, (lat, lon, tags) in nodes.items():
        if tags:
            elements.append({"type": "node", "id": int(nid), "lat": lat, "lon": lon, "tags": tags})
    for wid, (refs, tags) in ways.items():
        g = geom(refs)
        if g and tags:
            elements.append({"type": "way", "id": int(wid), "tags": tags, "geometry": g})
    for rid, (members, tags) in rels.items():
        if tags.get("type") != "multipolygon":
            continue
        out_members = []
        for mtype, ref, role in members:
            if mtype == "way" and ref in ways:
                g = geom(ways[ref][0])
                if g:
                    out_members.append({"type": "way", "ref": int(ref), "role": role, "geometry": g})
        if out_members:
            elements.append({"type": "relation", "id": int(rid), "tags": tags, "members": out_members})
    return {"elements": elements}


def main():
    force = "--force" in sys.argv
    cfg = json.loads((HERE / "galata_config.json").read_text(encoding="utf-8"))
    RAW.mkdir(parents=True, exist_ok=True)
    out = RAW / f'osm_{cfg["region"]}.json'
    if out.exists() and not force:
        print(f"exists: {out}")
        return 0
    query = build_query(cfg["bbox"])
    for attempt, url in enumerate(ENDPOINTS):
        try:
            r = requests.post(url, data={"data": query}, headers={"User-Agent": USER_AGENT}, timeout=240)
            if r.status_code == 200:
                data = r.json()
                data["_meta"] = {"source": url, "license": "ODbL 1.0", "attribution": "(c) OpenStreetMap contributors",
                                 "downloaded_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()), "query": query}
                out.write_text(json.dumps(data), encoding="utf-8")
                print(f"saved {out} elements={len(data.get('elements', []))} bytes={out.stat().st_size}")
                return 0
            print(f"{url}: HTTP {r.status_code}")
        except Exception as exc:  # network error: retry with backoff
            print(f"{url}: {exc}")
        time.sleep(5 * (attempt + 1))
    print("Overpass unavailable; falling back to the OSM API /map endpoint")
    data = fetch_osm_api(cfg["bbox"])
    data["_meta"] = {"source": OSM_API, "license": "ODbL 1.0", "attribution": "(c) OpenStreetMap contributors",
                     "downloaded_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())}
    out.write_text(json.dumps(data), encoding="utf-8")
    print(f"saved {out} elements={len(data['elements'])} bytes={out.stat().st_size}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
