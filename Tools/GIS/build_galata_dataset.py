"""Builds the processed Galata dataset consumed by Tools/UnrealPython/create_galata_map.py.

Inputs (from fetch_osm.py / fetch_dem.py, in Tools/GIS/data/raw, git-ignored):
  - OpenStreetMap extract (ODbL 1.0, (c) OpenStreetMap contributors)
  - Copernicus DEM GLO-30 tile (Copernicus WorldDEM-30 licence, commercial use allowed with attribution)
Outputs (Tools/GIS/data/processed, git-ignored):
  - galata_heightmap.r16    landscape heights (uint16 LE, row-major Y then X)
  - galata_level.json       georeference, landscape layout, roads, buildings, coast, route, tower, boat, sun, views
Deterministic for a given config + inputs (seeded).

Coordinates: computed in local ENU metres (x east, n north) around the origin, written in Unreal engine
centimetres (X east, Y = -north, Z up; Z = 0 is sea level). See geo.py.
"""
import hashlib
import heapq
import json
import math
import pathlib
import re
import sys

import numpy as np
from scipy import ndimage

import geo
from geotiff_reader import GeoTiff

HERE = pathlib.Path(__file__).resolve().parent
RAW = HERE / "data" / "raw"
OUT = HERE / "data" / "processed"

ROAD_WIDTH_M = {
    "primary": 12.0, "primary_link": 7.0, "secondary": 10.0, "secondary_link": 6.0, "tertiary": 8.0,
    "tertiary_link": 6.0, "unclassified": 6.0, "residential": 6.0, "living_street": 5.0, "service": 4.0,
    "pedestrian": 6.0, "footway": 2.5, "path": 2.0, "cycleway": 2.0, "steps": 2.5, "track": 3.0,
}
ROAD_MATERIAL = {
    "pedestrian": "pedestrian", "footway": "pedestrian", "path": "pedestrian", "cycleway": "pedestrian",
    "living_street": "cobble", "steps": "steps",
}
SKIP_HIGHWAY = {"elevator", "corridor", "platform", "proposed", "construction", "bus_stop", "motorway", "trunk"}


def log(msg):
    print(msg, flush=True)


# ---------------------------------------------------------------------------------------------------------------- geometry
def polygon_area_centroid(pts):
    a = cx = cy = 0.0
    for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
        c = x0 * y1 - x1 * y0
        a += c
        cx += (x0 + x1) * c
        cy += (y0 + y1) * c
    a *= 0.5
    if abs(a) < 1e-9:
        return 0.0, (sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts))
    return a, (cx / (6 * a), cy / (6 * a))


def point_in_polygon(x, y, pts):
    inside = False
    j = len(pts) - 1
    for i in range(len(pts)):
        xi, yi = pts[i]
        xj, yj = pts[j]
        if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi + 1e-12) + xi:
            inside = not inside
        j = i
    return inside


def densify(pts, step):
    out = [pts[0]]
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        d = math.hypot(x1 - x0, y1 - y0)
        n = max(1, int(math.ceil(d / step)))
        for k in range(1, n + 1):
            t = k / n
            out.append((x0 + (x1 - x0) * t, y0 + (y1 - y0) * t))
    return out


def stable_unit(*parts):
    h = hashlib.sha256("|".join(str(p) for p in parts).encode()).digest()
    return int.from_bytes(h[:8], "little") / 2 ** 64


def parse_metres(v):
    if v is None:
        return None
    m = re.match(r"\s*([0-9]+(?:[.,][0-9]+)?)", str(v))
    return float(m.group(1).replace(",", ".")) if m else None


# ---------------------------------------------------------------------------------------------------------------- terrain
class Terrain:
    """Regular grid in local ENU metres; heights in metres above sea level."""

    def __init__(self, x0, n0, spacing, nx, ny):
        self.x0, self.n0, self.s, self.nx, self.ny = x0, n0, spacing, nx, ny  # (x0, n0) = west / north corner
        self.h = np.zeros((ny, nx))
        self.water = np.zeros((ny, nx), dtype=bool)

    def xs(self):
        return self.x0 + np.arange(self.nx) * self.s

    def ns(self):
        return self.n0 - np.arange(self.ny) * self.s  # row 0 = north edge (engine Y min)

    def sample(self, x, n, field=None):
        f = self.h if field is None else field
        c = (x - self.x0) / self.s
        r = (self.n0 - n) / self.s
        c0 = int(np.clip(np.floor(c), 0, self.nx - 2))
        r0 = int(np.clip(np.floor(r), 0, self.ny - 2))
        tc, tr = min(max(c - c0, 0.0), 1.0), min(max(r - r0, 0.0), 1.0)
        return float((f[r0, c0] * (1 - tc) + f[r0, c0 + 1] * tc) * (1 - tr) + (f[r0 + 1, c0] * (1 - tc) + f[r0 + 1, c0 + 1] * tc) * tr)

    def is_water(self, x, n):
        c = int(round((x - self.x0) / self.s))
        r = int(round((self.n0 - n) / self.s))
        if 0 <= r < self.ny and 0 <= c < self.nx:
            return bool(self.water[r, c])
        return False


def coast_side_mask(px, pn, segments):
    """True where a point lies on the water side (right) of the nearest OSM coastline segment (land is on the left)."""
    a = segments[:, 0:2]
    b = segments[:, 2:4]
    ab = b - a
    ab2 = np.maximum((ab ** 2).sum(1), 1e-9)
    water = np.zeros(px.shape, dtype=bool)
    dist = np.zeros(px.shape)
    for r in range(px.shape[0]):
        p = np.stack([px[r], pn[r]], axis=1)                         # (nx, 2)
        ap = p[:, None, :] - a[None, :, :]                            # (nx, nseg, 2)
        t = np.clip((ap * ab[None]).sum(2) / ab2[None], 0.0, 1.0)
        closest = a[None] + t[..., None] * ab[None]
        d2 = ((p[:, None, :] - closest) ** 2).sum(2)
        k = d2.argmin(1)
        idx = np.arange(p.shape[0])
        cross = ab[k, 0] * ap[idx, k, 1] - ab[k, 1] * ap[idx, k, 0]
        water[r] = cross < 0.0                                        # right of the way direction
        dist[r] = np.sqrt(d2[idx, k])
    return water, dist


# ---------------------------------------------------------------------------------------------------------------- solar
def sun_direction(lat, lon, year, month, day, hour_local, utc_offset):
    """Returns (elevation_deg, azimuth_deg from north clockwise) using the NOAA approximation."""
    n = (np.datetime64(f"{year:04d}-{month:02d}-{day:02d}") - np.datetime64(f"{year:04d}-01-01")).astype(int) + 1
    g = 2 * math.pi / 365 * (n - 1 + (hour_local - 12) / 24)
    eqt = 229.18 * (0.000075 + 0.001868 * math.cos(g) - 0.032077 * math.sin(g) - 0.014615 * math.cos(2 * g) - 0.040849 * math.sin(2 * g))
    decl = 0.006918 - 0.399912 * math.cos(g) + 0.070257 * math.sin(g) - 0.006758 * math.cos(2 * g) + 0.000907 * math.sin(2 * g) \
        - 0.002697 * math.cos(3 * g) + 0.00148 * math.sin(3 * g)
    tst = hour_local * 60 + eqt + 4 * lon - 60 * utc_offset
    ha = math.radians(tst / 4 - 180)
    phi = math.radians(lat)
    cos_z = math.sin(phi) * math.sin(decl) + math.cos(phi) * math.cos(decl) * math.cos(ha)
    zen = math.acos(max(-1.0, min(1.0, cos_z)))
    az = math.degrees(math.atan2(math.sin(ha), math.cos(ha) * math.sin(phi) - math.tan(decl) * math.cos(phi))) + 180.0
    return 90.0 - math.degrees(zen), az % 360.0


# ---------------------------------------------------------------------------------------------------------------- main
def main():
    cfg = json.loads((HERE / "galata_config.json").read_text(encoding="utf-8"))
    osm = json.loads((RAW / f'osm_{cfg["region"]}.json').read_text(encoding="utf-8"))
    dem_path = RAW / cfg["dem"]["tile_url"].rsplit("/", 1)[1]
    OUT.mkdir(parents=True, exist_ok=True)
    bb = cfg["bbox"]
    zone = cfg["utm_zone"]

    # --- origin: Galata Tower footprint centroid from OSM (fallback: config) ------------------------------------
    tower_way = None
    for e in osm["elements"]:
        t = e.get("tags", {})
        if e["type"] == "way" and re.search(cfg["origin"]["osm_name_regex"], t.get("name", "")) and "building" in t:
            tower_way = e
    if tower_way:
        ring = [(p["lat"], p["lon"]) for p in tower_way["geometry"]]
        lat0 = sum(p[0] for p in ring[:-1]) / (len(ring) - 1)
        lon0 = sum(p[1] for p in ring[:-1]) / (len(ring) - 1)
        tmp = geo.GeoFrame(lat0, lon0, zone)
        a, (cx, cn) = polygon_area_centroid([(lambda xy: (xy[0], -xy[1]))(tmp.ll_to_local_m(*p)) for p in ring[:-1]])
        lat0, lon0 = tmp.local_m_to_ll(cx, -cn)
        origin_src = f"OSM way {tower_way['id']} footprint centroid"
    else:
        lat0, lon0 = cfg["origin"]["fallback_lat"], cfg["origin"]["fallback_lon"]
        origin_src = "config fallback"
    frame = geo.GeoFrame(lat0, lon0, zone, cfg["origin"]["altitude_m"])
    log(f"origin {lat0:.7f}, {lon0:.7f} ({origin_src}); UTM{zone}N E {frame.e0:.2f} N {frame.n0:.2f}")

    def enu(lat, lon):
        x, y = frame.ll_to_local_m(lat, lon)
        return x, -y  # x east, n north

    # --- landscape grid -------------------------------------------------------------------------------------------
    corners = [enu(bb["south"], bb["west"]), enu(bb["south"], bb["east"]), enu(bb["north"], bb["west"]), enu(bb["north"], bb["east"])]
    xmin, xmax = min(c[0] for c in corners), max(c[0] for c in corners)
    nmin, nmax = min(c[1] for c in corners), max(c[1] for c in corners)
    spacing = cfg["grid_spacing_m"]
    qps, spc = 63, 1
    qpc = qps * spc
    comps_x = int(math.ceil((xmax - xmin) / spacing / qpc))
    comps_y = int(math.ceil((nmax - nmin) / spacing / qpc))
    nx, ny = comps_x * qpc + 1, comps_y * qpc + 1
    cx, cn = (xmin + xmax) / 2, (nmin + nmax) / 2
    terr = Terrain(cx - (nx - 1) * spacing / 2, cn + (ny - 1) * spacing / 2, spacing, nx, ny)
    log(f"landscape {nx}x{ny} vertices, {spacing} m spacing, {(nx - 1) * spacing:.0f} x {(ny - 1) * spacing:.0f} m")
    gx, gn = np.meshgrid(terr.xs(), terr.ns())

    # --- coastline / water mask ---------------------------------------------------------------------------------
    segs = []
    for e in osm["elements"]:
        if e["type"] == "way" and e.get("tags", {}).get("natural") == "coastline":
            pts = [enu(p["lat"], p["lon"]) for p in e["geometry"]]
            segs += [(a[0], a[1], b[0], b[1]) for a, b in zip(pts, pts[1:])]
    segs = np.array(segs)
    log(f"coastline segments: {len(segs)}")
    side_water, coast_dist = coast_side_mask(gx, gn, segs)

    # --- DEM ----------------------------------------------------------------------------------------------------------
    tif = GeoTiff(dem_path)
    r0, r1, c0, c1 = tif.window_for_bbox(bb["south"] - 0.004, bb["west"] - 0.004, bb["north"] + 0.004, bb["east"] + 0.004)
    dsm = tif.read_window(r0, r1, c0, c1)
    lats = np.empty_like(gx)
    lons = np.empty_like(gx)
    for r in range(ny):
        for c in range(nx):
            la, lo = frame.local_m_to_ll(gx[r, c], -gn[r, c])
            lats[r, c], lons[r, c] = la, lo
    fr = (tif.lat0 - lats) / tif.dlat - 0.5 - r0
    fc = (lons - tif.lon0) / tif.dlon - 0.5 - c0
    hdsm = ndimage.map_coordinates(dsm, [fr, fc], order=1, mode="nearest")

    # --- water mask -------------------------------------------------------------------------------------------------
    # Copernicus flattens water to ~0 m, which separates sea from land well away from the shore; the OSM coastline
    # side test (land is left of the way) gives the exact edge but is only reliable near the line itself.
    water_threshold = 0.8
    dem_water_grid = ndimage.binary_opening(ndimage.binary_closing(hdsm < water_threshold, iterations=3), iterations=3)
    water = np.where(coast_dist < 25.0, side_water, dem_water_grid)
    water = ndimage.binary_opening(ndimage.binary_closing(water, iterations=1), iterations=1)
    for k in range(4):  # morphology treats outside the grid as land: copy the edge band from inside
        water[k, :], water[-1 - k, :] = water[4, :], water[-5, :]
        water[:, k], water[:, -1 - k] = water[:, 4], water[:, -5]
    log(f"water {water.mean() * 100:.1f} % of grid (DEM threshold {water_threshold} m + coastline within 25 m)")
    terr.water = water

    # --- DSM -> bare-earth approximation ----------------------------------------------------------------------------
    dem_water = dsm < water_threshold
    win_px = max(3, int(round(cfg["dem"]["dsm_to_dtm_window_m"] / 30.0)) | 1)
    land = np.where(dem_water, np.inf, dsm)
    eroded = ndimage.grey_erosion(land, size=(win_px, win_px))
    eroded = np.where(np.isfinite(eroded), eroded, 0.0)
    opened = ndimage.grey_dilation(np.where(dem_water, -np.inf, eroded), size=(win_px, win_px))
    opened = np.where(np.isfinite(opened), opened, 0.0)
    dtm = np.where(dem_water, 0.0, np.minimum(opened, dsm))
    dtm = ndimage.gaussian_filter(dtm, sigma=cfg["dem"]["smooth_sigma_m"] / 30.0)
    h = ndimage.map_coordinates(dtm, [fr, fc], order=1, mode="nearest")

    sea = cfg["sea_level_m"]
    quay = cfg["quay_top_m"]
    seabed = cfg["seabed_m"]
    land_mask = ~water
    h = np.where(land_mask, np.maximum(h, sea + 1.0), h)
    # Quay apron: flat promenade at quay level next to the water, easing into the measured terrain inland.
    w_apron = np.clip((coast_dist - 12.0) / 45.0, 0.0, 1.0) ** 1.5
    h = np.where(land_mask, quay + w_apron * np.maximum(h - quay, 0.0), h)
    h = np.where(water, np.maximum(seabed, -(4.0 + 0.6 * coast_dist)), h)
    terr.h = h
    log(f"terrain: land {land_mask.mean() * 100:.1f} %, height {h[land_mask].min():.1f}..{h[land_mask].max():.1f} m")

    # --- heightmap ------------------------------------------------------------------------------------------------
    z_scale_cm = 100.0
    h16 = np.clip(np.round(h * 100.0 / z_scale_cm * 128.0 + 32768.0), 0, 65535).astype("<u2")
    (OUT / "galata_heightmap.r16").write_bytes(h16.tobytes())

    def eng(x, n, z_m):
        return [round(x * 100.0, 1), round(-n * 100.0, 1), round(z_m * 100.0, 1)]

    # --- buildings ------------------------------------------------------------------------------------------------
    buildings = []
    footprints = []
    tower = None
    for e in osm["elements"]:
        t = e.get("tags", {})
        if "building" not in t or t.get("building") in ("roof",) or t.get("location") == "underground":
            continue
        if e["type"] == "way":
            ring = e.get("geometry", [])
        elif e["type"] == "relation":
            outers = [m for m in e.get("members", []) if m.get("role") == "outer"]
            ring = outers[0]["geometry"] if len(outers) == 1 else []
        else:
            continue
        if len(ring) < 4:
            continue
        pts = [enu(p["lat"], p["lon"]) for p in ring]
        if pts[0] == pts[-1]:
            pts = pts[:-1]
        area, (bx, bn) = polygon_area_centroid(pts)
        if tower_way is not None and e["id"] == tower_way["id"]:
            tower = {"area": abs(area), "centroid": (bx, bn)}
            continue
        if abs(area) < 8.0 or terr.is_water(bx, bn):
            continue
        if not (terr.xs()[0] < bx < terr.xs()[-1] and terr.ns()[-1] < bn < terr.ns()[0]):
            continue
        height = parse_metres(t.get("height"))
        levels = parse_metres(t.get("building:levels"))
        source = "height tag"
        if height is None and levels is not None:
            height = levels * 3.2 + 1.5 + (parse_metres(t.get("roof:levels")) or 0.0) * 2.8
            source = "levels tag"
        if height is None:
            height = (3 + int(stable_unit(cfg["seed"], e["id"]) * 4)) * 3.2 + 1.5  # 3-6 storeys, deterministic
            source = "default (seeded)"
        zs = [terr.sample(x, n) for x, n in pts]
        base = min(zs) - 0.4
        top = max(zs) + height
        if area < 0:
            pts = pts[::-1]  # counter-clockwise in ENU
        # engine XY is mirrored (Y = -north) so a CCW ENU ring is clockwise in engine XY; store both orders' info
        buildings.append({"id": e["id"], "kind": t.get("building"), "name": t.get("name"),
                          "poly": [[round(x * 100.0, 1), round(-n * 100.0, 1)] for x, n in pts],
                          "base": round(base * 100.0, 1), "top": round(top * 100.0, 1), "height_m": round(height, 2),
                          "height_source": source})
        footprints.append(pts)
    log(f"buildings: {len(buildings)} (height from tags: {sum(b['height_source'] != 'default (seeded)' for b in buildings)})")

    # --- tower ----------------------------------------------------------------------------------------------------
    ref = cfg["tower_reference"]
    if tower is None:
        tower = {"area": math.pi * (ref["outer_diameter_m"] / 2) ** 2, "centroid": (0.0, 0.0)}
    tx, tn = tower["centroid"]
    tower_radius = math.sqrt(tower["area"] / math.pi)
    tower_ground = terr.sample(tx, tn)
    tower_dsm = float(ndimage.map_coordinates(hdsm, [[(terr.n0 - tn) / spacing], [(tx - terr.x0) / spacing]], order=1)[0])
    log(f"tower: centroid ({tx:.2f}, {tn:.2f}) m, footprint radius {tower_radius:.2f} m, ground {tower_ground:.1f} m "
        f"(raw DSM {tower_dsm:.1f} m; reference ~{ref['ground_elevation_m']} m)")

    # --- roads ------------------------------------------------------------------------------------------------------
    roads = []
    graph = {}
    node_xy = {}

    def add_edge(a, b, w):
        graph.setdefault(a, []).append((b, w))
        graph.setdefault(b, []).append((a, w))

    for e in osm["elements"]:
        t = e.get("tags", {})
        hw = t.get("highway")
        if e["type"] != "way" or not hw or hw in SKIP_HIGHWAY or t.get("tunnel") in ("yes", "building_passage") \
                or t.get("area") == "yes" or t.get("indoor") == "yes":
            continue
        ll = [(p["lat"], p["lon"]) for p in e["geometry"]]
        pts = [enu(*p) for p in ll]
        # walking graph (all mapped ways except bridges over water)
        keys = [f"{la:.7f},{lo:.7f}" for la, lo in ll]
        for k, p in zip(keys, pts):
            node_xy[k] = p
        for (ka, pa), (kb, pb) in zip(zip(keys, pts), zip(keys[1:], pts[1:])):
            mx, mn = (pa[0] + pb[0]) / 2, (pa[1] + pb[1]) / 2
            if terr.is_water(mx, mn):
                continue
            w = math.hypot(pb[0] - pa[0], pb[1] - pa[1])
            if any(point_in_polygon(mx, mn, fp) for fp in footprints_near(footprints, mx, mn)):
                w *= 50.0
            add_edge(ka, kb, w)
        width = ROAD_WIDTH_M.get(hw, 4.0)
        dense = densify(pts, 3.0)
        rows = []
        for i, (x, n) in enumerate(dense):
            if terr.is_water(x, n) or not (terr.xs()[1] < x < terr.xs()[-2] and terr.ns()[-2] < n < terr.ns()[1]):
                if len(rows) >= 2:
                    roads.append({"id": e["id"], "highway": hw, "material": ROAD_MATERIAL.get(hw, "asphalt"), "width": width, "rows": rows})
                rows = []
                continue
            xa, na = dense[max(i - 1, 0)]
            xb, nb = dense[min(i + 1, len(dense) - 1)]
            dx, dn = xb - xa, nb - na
            L = math.hypot(dx, dn) or 1.0
            ox, on = -dn / L * width / 2, dx / L * width / 2  # left normal (ENU)
            lz = terr.sample(x + ox, n + on) + 0.12
            rz = terr.sample(x - ox, n - on) + 0.12
            rows.append([eng(x + ox, n + on, lz), eng(x - ox, n - on, rz)])
        if len(rows) >= 2:
            roads.append({"id": e["id"], "highway": hw, "material": ROAD_MATERIAL.get(hw, "asphalt"), "width": width, "rows": rows})
    log(f"road ribbons: {len(roads)}; walk graph nodes {len(graph)}")

    # --- Karakoy shore target, route ------------------------------------------------------------------------------------
    target_ll = cfg.get("karakoy_target", {"lat": 41.0218, "lon": 28.9764})
    tgx, tgn = enu(target_ll["lat"], target_ll["lon"])
    seg_mid = (segs[:, 0:2] + segs[:, 2:4]) / 2
    k = int(np.argmin(((seg_mid - np.array([tgx, tgn])) ** 2).sum(1)))
    sa, sb = segs[k, 0:2], segs[k, 2:4]
    tangent = (sb - sa) / (np.linalg.norm(sb - sa) or 1.0)
    water_normal = np.array([tangent[1], -tangent[0]])  # right of the coastline direction = water
    shore = (sa + sb) / 2

    def nearest_node(px, pn, pred=lambda k: True):
        best, bd = None, 1e18
        for key, (x, n) in node_xy.items():
            if key not in graph or not pred(key):
                continue
            d = (x - px) ** 2 + (n - pn) ** 2
            if d < bd:
                best, bd = key, d
        return best, math.sqrt(bd)

    def outside_buildings(key):
        x, n = node_xy[key]
        return not any(point_in_polygon(x, n, fp) for fp in footprints_near(footprints, x, n)) and \
            math.hypot(x - tx, n - tn) > tower_radius + 4.0

    def spawn_ok(key):
        x, n = node_xy[key]
        return outside_buildings(key) and math.hypot(x - tx, n - tn) >= 18.0

    start, sd = nearest_node(tx, tn, spawn_ok)
    goal, gd = nearest_node(shore[0] - water_normal[0] * 8.0, shore[1] - water_normal[1] * 8.0, outside_buildings)
    path = dijkstra(graph, start, goal)
    route = []
    if path:
        pts = densify([node_xy[k] for k in path], 6.0)
        for x, n in pts:
            route.append(eng(x, n, terr.sample(x, n)))
        length = sum(math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(pts, pts[1:]))
        inside = sum(any(point_in_polygon(x, n, fp) for fp in footprints_near(footprints, x, n)) for x, n in pts)
        log(f"route: {len(path)} graph nodes, {length:.0f} m, start {sd:.1f} m from tower centre, "
            f"drop {terr.sample(*pts[0]) - terr.sample(*pts[-1]):.1f} m, points inside buildings {inside}")
    else:
        log("route: NOT FOUND")

    # --- spawn, boat, quay walls ------------------------------------------------------------------------------------
    sx, sn = node_xy[start]
    spawn_yaw = math.degrees(math.atan2(-(tn - sn), tx - sx))  # face the tower (engine yaw: atan2(Y, X))
    boat_pos = shore + water_normal * 7.0
    boat_yaw = math.degrees(math.atan2(-tangent[1], tangent[0]))
    quay_walls = []
    for s in segs:
        a, b = s[0:2], s[2:4]
        mid = (a + b) / 2
        if not (terr.xs()[2] < mid[0] < terr.xs()[-3] and terr.ns()[-3] < mid[1] < terr.ns()[2]):
            continue
        L = float(np.linalg.norm(b - a))
        if L < 0.5:
            continue
        tdir = (b - a) / L
        wn = np.array([tdir[1], -tdir[0]])
        c = mid + wn * 0.75
        quay_walls.append({"center": eng(c[0], c[1], (quay + seabed) / 2), "length": round(L * 100.0 + 60.0, 1),
                           "thickness": 150.0, "height": round((quay - seabed) * 100.0, 1),
                           "yaw": round(math.degrees(math.atan2(-tdir[1], tdir[0])), 2)})

    # --- sun: mid-July, 17:30 local (UTC+3) ---------------------------------------------------------------------------
    elev, az = sun_direction(lat0, lon0, 2026, 7, 15, 17.5, 3)
    travel = math.radians(az + 180.0)  # light travels away from the sun
    sun_yaw = math.degrees(math.atan2(-math.cos(travel), math.sin(travel)))
    log(f"sun 15 July 17:30: elevation {elev:.1f} deg, azimuth {az:.1f} deg -> light pitch {-elev:.1f}, yaw {sun_yaw:.1f}")

    # --- screenshot views (engine cm) -------------------------------------------------------------------------------
    def look(name, frm, to, fov=70.0):
        d = np.array(to) - np.array(frm)
        yaw = math.degrees(math.atan2(d[1], d[0]))
        pitch = math.degrees(math.atan2(d[2], math.hypot(d[0], d[1])))
        return {"name": name, "location": [round(v, 1) for v in frm], "rotation": [round(pitch, 2), round(yaw, 2), 0.0], "fov": fov}

    tower_top_cm = (tower_ground + ref["height_m"]) * 100.0
    dx, dn = sx - tx, sn - tn
    dl = math.hypot(dx, dn) or 1.0
    street_cam = eng(tx + dx / dl * 55.0, tn + dn / dl * 55.0, tower_ground + 28.0)  # above the square, toward the spawn
    sh = eng(shore[0], shore[1], quay)
    views = [
        look("TowerFromStreet", street_cam, [0.0, 0.0, tower_top_cm * 0.6]),
        look("TowerToKarakoy", [0.0, 0.0, tower_top_cm + 1500.0], sh),
        look("KarakoyToTower", eng(boat_pos[0] + water_normal[0] * 60, boat_pos[1] + water_normal[1] * 60, 6.0), [0.0, 0.0, tower_ground * 100.0 + 3000.0]),
        look("Aerial", eng(tx - 700.0, tn - 600.0, 450.0), [sh[0] * 0.5, sh[1] * 0.5, 0.0], 60.0),
        look("BoatAtQuay", eng(boat_pos[0] + water_normal[0] * 25 + tangent[0] * 20, boat_pos[1] + water_normal[1] * 25 + tangent[1] * 20, 5.0),
             eng(boat_pos[0], boat_pos[1], 0.0)),
    ]

    level = {
        "generator": "Tools/GIS/build_galata_dataset.py",
        "attribution": [
            "Map data (c) OpenStreetMap contributors, ODbL 1.0 - https://www.openstreetmap.org/copyright",
            "Elevation: produced using Copernicus WorldDEM-30 (c) DLR e.V. 2010-2014 and (c) Airbus Defence and Space GmbH 2014-2018 "
            "provided under COPERNICUS by the European Union and ESA; all rights reserved",
        ],
        "georeference": {"projected_crs": cfg["projected_crs"], "geographic_crs": "EPSG:4326", "origin_lat": lat0, "origin_lon": lon0,
                         "origin_alt_m": cfg["origin"]["altitude_m"], "origin_source": origin_src,
                         "origin_easting": frame.e0, "origin_northing": frame.n0},
        "landscape": {"r16": "galata_heightmap.r16", "size_x": nx, "size_y": ny, "quads_per_section": qps, "sections_per_component": spc,
                      "location": eng(terr.x0, terr.n0, 0.0)[:2] + [0.0], "scale": [spacing * 100.0, spacing * 100.0, z_scale_cm]},
        "water": {"surface_z": sea * 100.0, "seabed_z": seabed * 100.0,
                  "extent_min": eng(terr.x0, terr.n0, 0)[:2], "extent_max": eng(terr.x0 + (nx - 1) * spacing, terr.n0 - (ny - 1) * spacing, 0)[:2]},
        "tower": {"location": eng(tx, tn, tower_ground), "ground_m": tower_ground, "ground_raw_dsm_m": tower_dsm,
                  "footprint_radius_m": tower_radius, "reference": ref},
        "spawn": {"location": eng(sx, sn, terr.sample(sx, sn) + 1.2), "yaw": spawn_yaw},
        "boat": {"location": eng(boat_pos[0], boat_pos[1], 0.3), "yaw": boat_yaw},
        "karakoy_shore": eng(shore[0], shore[1], quay),
        "karakoy_shore_ll": list(frame.local_m_to_ll(float(shore[0]), -float(shore[1]))),
        "route": route,
        "quay_walls": quay_walls,
        "roads": roads,
        "buildings": buildings,
        "sun": {"pitch": -elev, "yaw": sun_yaw, "elevation": elev, "azimuth": az, "date": "2026-07-15 17:30 UTC+3"},
        "views": views,
    }
    (OUT / "galata_level.json").write_text(json.dumps(level), encoding="utf-8")
    log(f"wrote {OUT / 'galata_level.json'} ({(OUT / 'galata_level.json').stat().st_size // 1024} KB)")
    return 0


_fp_index = {}


def footprints_near(footprints, x, n, cell=60.0):
    """Coarse spatial hash over building footprints (built lazily)."""
    key = id(footprints)
    if key not in _fp_index or _fp_index[key][0] != len(footprints):
        grid = {}
        for fp in footprints:
            xs = [p[0] for p in fp]
            ns = [p[1] for p in fp]
            for gx in range(int(math.floor(min(xs) / cell)), int(math.floor(max(xs) / cell)) + 1):
                for gn in range(int(math.floor(min(ns) / cell)), int(math.floor(max(ns) / cell)) + 1):
                    grid.setdefault((gx, gn), []).append(fp)
        _fp_index[key] = (len(footprints), grid)
    return _fp_index[key][1].get((int(math.floor(x / cell)), int(math.floor(n / cell))), [])


def dijkstra(graph, start, goal):
    if start is None or goal is None:
        return None
    dist = {start: 0.0}
    prev = {}
    pq = [(0.0, start)]
    while pq:
        d, u = heapq.heappop(pq)
        if u == goal:
            break
        if d > dist.get(u, 1e18):
            continue
        for v, w in graph.get(u, []):
            nd = d + w
            if nd < dist.get(v, 1e18):
                dist[v] = nd
                prev[v] = u
                heapq.heappush(pq, (nd, v))
    if goal not in dist:
        return None
    path = [goal]
    while path[-1] != start:
        path.append(prev[path[-1]])
    return path[::-1]


if __name__ == "__main__":
    sys.exit(main())
