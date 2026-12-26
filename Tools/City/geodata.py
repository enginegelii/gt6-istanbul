"""Loads OSM + DEM for the region and exposes land/water polygons, the ground height function and typed features.

Everything is in local ENU metres around the origin of the config (Galata Tower), z = metres above sea level.
"""
import json
import math
import pathlib
import pickle
import sys

import numpy as np
import shapely
from scipy import ndimage
from shapely.geometry import LineString, MultiPolygon, Point, Polygon, box
from shapely.ops import linemerge, polygonize, unary_union

ROOT = pathlib.Path(__file__).resolve().parents[2]
GIS = ROOT / "Tools" / "GIS"
sys.path.insert(0, str(GIS))
import geo  # noqa: E402
from geotiff_reader import GeoTiff  # noqa: E402

QUAY = 1.6
SEABED = -11.0
OUT = pathlib.Path(__file__).resolve().parent / "out"


def num(v, default=None):
    import re
    m = re.match(r"\s*(-?[0-9]+(?:[.,][0-9]+)?)", str(v or ""))
    return float(m.group(1).replace(",", ".")) if m else default


class Geo:
    def __init__(self):
        cfg = json.loads((GIS / "bogaz_config.json").read_text(encoding="utf-8"))
        self.cfg = cfg
        self.frame = geo.GeoFrame(cfg["origin_lat"], cfg["origin_lon"], cfg["utm_zone"])
        osm = json.loads((GIS / "data" / "raw" / f'osm_{cfg["region"]}.json').read_text(encoding="utf-8"))
        b = cfg["bbox"]
        c = [self.enu(b[a], b[o]) for a in ("south", "north") for o in ("west", "east")]
        self.x0, self.x1 = max(c[0][0], c[2][0]), min(c[1][0], c[3][0])
        self.y0, self.y1 = max(c[0][1], c[1][1]), min(c[2][1], c[3][1])
        self.bounds = box(self.x0, self.y0, self.x1, self.y1)
        self.nodes, self.ways, self.polys = [], [], []
        seen = set()
        for e in osm["elements"]:
            t = e.get("tags", {})
            key = (e["type"], e["id"])
            if key in seen:
                continue
            seen.add(key)
            if e["type"] == "node":
                x, y = self.enu(e["lat"], e["lon"])
                self.nodes.append((e["id"], t, x, y))
            elif e["type"] == "way":
                g = [p for p in e.get("geometry", []) if p]
                pts = [self.enu(p["lat"], p["lon"]) for p in g]
                self.ways.append((e["id"], t, pts, e.get("nodes", [])))
            else:
                outer = [LineString([self.enu(p["lat"], p["lon"]) for p in m["geometry"]]) for m in e.get("members", [])
                         if m.get("type") == "way" and m.get("role") in ("outer", "") and len(m.get("geometry") or []) > 1 and all(m["geometry"])]
                inner = [LineString([self.enu(p["lat"], p["lon"]) for p in m["geometry"]]) for m in e.get("members", [])
                         if m.get("type") == "way" and m.get("role") == "inner" and len(m.get("geometry") or []) > 1 and all(m["geometry"])]
                po = list(polygonize(unary_union(outer))) if outer else []
                pi = list(polygonize(unary_union(inner))) if inner else []
                for p in po:
                    q = p.difference(unary_union(pi)) if pi else p
                    for r in getattr(q, "geoms", [q]):
                        if r.geom_type == "Polygon" and r.area > 1:
                            self.polys.append((e["id"], t, r))
        for wid, t, pts, _ in self.ways:
            if len(pts) >= 4 and pts[0] == pts[-1]:
                p = Polygon(pts)
                if not p.is_valid:
                    p = p.buffer(0)
                for r in getattr(p, "geoms", [p]):
                    if r.geom_type == "Polygon" and r.area > 1:
                        self.polys.append((wid, t, r))
        self._land()
        self._terrain()

    def enu(self, lat, lon):
        x, y = self.frame.ll_to_local_m(lat, lon)
        return x, -y

    def _land(self):
        lines = [LineString(p) for _, t, p, _ in self.ways if t.get("natural") == "coastline" and len(p) > 1]
        seg = np.array([(*a, *b) for l in lines for a, b in zip(l.coords[:-1], l.coords[1:])])
        m = linemerge(unary_union(lines))
        faces = list(polygonize(unary_union([m.intersection(self.bounds.buffer(1)), self.bounds.exterior])))
        land = []
        for f in faces:
            p = f.representative_point()
            a, b = seg[:, :2], seg[:, 2:]
            ab = b - a
            t = np.clip((((p.x, p.y) - a) * ab).sum(1) / np.maximum((ab ** 2).sum(1), 1e-9), 0, 1)
            d2 = ((a + t[:, None] * ab - (p.x, p.y)) ** 2).sum(1)
            k = int(d2.argmin())
            cr = ab[k, 0] * (p.y - a[k, 1]) - ab[k, 1] * (p.x - a[k, 0])
            if cr > 0:
                land.append(f)
        self.land = unary_union(land)
        self.coast = seg

    def _terrain(self):
        s = 4.0
        self.s = s
        self.gx0, self.gy0 = self.x0 - 40, self.y0 - 40
        nx, ny = int((self.x1 - self.x0 + 80) / s) + 1, int((self.y1 - self.y0 + 80) / s) + 1
        X, Y = np.meshgrid(self.gx0 + np.arange(nx) * s, self.gy0 + np.arange(ny) * s)
        tif = GeoTiff(GIS / "data" / "raw" / "Copernicus_DSM_COG_10_N41_00_E028_00_DEM.tif")
        b = self.cfg["bbox"]
        east = min(b["east"] + 0.004, 28.9995)
        r0, r1, c0, c1 = tif.window_for_bbox(b["south"] - .004, b["west"] - .004, b["north"] + .004, east)
        dsm = tif.read_window(r0, r1, c0, c1)
        lon0, dlon = tif.lon0, tif.dlon
        p2 = GIS / "data" / "raw" / "Copernicus_DSM_COG_10_N41_00_E029_00_DEM.tif"
        if p2.exists():
            t2 = GeoTiff(p2)
            R0, R1, C0, C1 = t2.window_for_bbox(b["south"] - .004, 29.0001, b["north"] + .004, b["east"] + .004)
            d2 = t2.read_window(R0, R1, 0, C1)
            n = min(len(dsm), len(d2))
            full = tif.read_window(r0, r0 + n, c0, 3600)
            dsm = np.concatenate([full, d2[:n]], 1)
        # inverse projection on a coarse grid is enough (UTM is locally affine)
        fx = np.array([X[0, 0], X[0, -1]])
        ll = [[self.frame.local_m_to_ll(x, -y) for x in fx] for y in (Y[0, 0], Y[-1, 0])]
        u, v = (X - fx[0]) / (fx[1] - fx[0]), (Y - Y[0, 0]) / (Y[-1, 0] - Y[0, 0])
        lat = (ll[0][0][0] * (1 - u) + ll[0][1][0] * u) * (1 - v) + (ll[1][0][0] * (1 - u) + ll[1][1][0] * u) * v
        lon = (ll[0][0][1] * (1 - u) + ll[0][1][1] * u) * (1 - v) + (ll[1][0][1] * (1 - u) + ll[1][1][1] * u) * v
        fr, fc = (tif.lat0 - lat) / tif.dlat - .5 - r0, (lon - lon0) / dlon - .5 - c0
        wet = dsm < 0.8
        k = 5
        er = ndimage.grey_erosion(np.where(wet, np.inf, dsm), size=(k, k))
        er = np.where(np.isfinite(er), er, 0)
        op = ndimage.grey_dilation(np.where(wet, -np.inf, er), size=(k, k))
        op = np.where(np.isfinite(op), op, 0)
        dtm = ndimage.gaussian_filter(np.where(wet, 0, np.minimum(op, dsm)), 0.5)
        h = ndimage.map_coordinates(dtm, [fr, fc], order=1, mode="nearest")
        h = ndimage.gaussian_filter(h, 3.0)
        pts = shapely.points(np.clip(X, self.x0 + 1, self.x1 - 1).ravel(), np.clip(Y, self.y0 + 1, self.y1 - 1).ravel())
        shapely.prepare(self.land)
        inside = shapely.contains(self.land, pts).reshape(X.shape)
        d = np.where(inside, ndimage.distance_transform_edt(inside), -ndimage.distance_transform_edt(~inside)) * s
        self.cd = d
        w = np.clip((d - 14) / 45, 0, 1) ** 1.4
        self.h = QUAY + w * np.maximum(h - QUAY, 0)
        self.nx, self.ny = nx, ny

    def _s(self, f, x, y):
        x, y = np.asarray(x, float), np.asarray(y, float)
        r = ndimage.map_coordinates(f, [np.atleast_1d((y - self.gy0) / self.s), np.atleast_1d((x - self.gx0) / self.s)], order=1, mode="nearest")
        return float(r[0]) if x.ndim == 0 else r

    def H(self, x, y):
        return self._s(self.h, x, y)

    def coast_dist(self, x, y):
        """metres to the shoreline, positive on land"""
        return self._s(self.cd, x, y)


def load(refresh=False):
    OUT.mkdir(exist_ok=True)
    p = OUT / "geo.pkl"
    if p.exists() and not refresh:
        with open(p, "rb") as f:
            return pickle.load(f)
    g = Geo()
    with open(p, "wb") as f:
        pickle.dump(g, f)
    return g


if __name__ == "__main__":
    import geodata
    g = geodata.load(True)
    print("bounds", [round(v) for v in g.bounds.bounds], "land km2", g.land.area / 1e6, "polys", len(g.polys), "h max", g.h.max())
    for n, la, lo in (("Ayasofya", 41.0085, 28.98), ("Suleymaniye", 41.0162, 28.9639), ("Galata", 41.02563, 28.97416), ("Uskudar", 41.0268, 29.016), ("Taksim yonu", 41.0335, 28.978)):
        x, y = g.enu(la, lo)
        print(n, round(x), round(y), float(g.H(x, y)).__round__(1), float(g.coast_dist(x, y)).__round__())
