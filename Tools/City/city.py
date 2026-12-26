"""Generates the city: ground, roads, curbs, stairs, buildings, props, traffic lanes and pedestrian paths.

Output (Tools/City/out): meshes/*.ilcm, inst/<Tile>__<Piece>.bin, city.json. Deterministic for a given seed + inputs.
"""
import json
import math
import multiprocessing as mp
import sys
import time

import numpy as np
import shapely
from shapely import STRtree
from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import unary_union

import geodata
import landmarks
from geodata import OUT, num
from kernel import Mesh, write_instances
from kit import SIZES, build_kit

TILE = 256.0
CURB = 0.14
SKIP_HW = {"elevator", "corridor", "platform", "proposed", "construction", "bus_stop", "crossing", "traffic_signals", "rest_area", "services", "raceway"}
CAR_HW = {"primary": 3.3, "primary_link": 3.5, "secondary": 3.2, "secondary_link": 3.4, "tertiary": 3.1, "tertiary_link": 3.3,
          "unclassified": 3.0, "residential": 2.9, "living_street": 3.6, "service": 3.2, "motorway": 3.4, "trunk": 3.4, "trunk_link": 3.4, "motorway_link": 3.4}
SPEED = {"primary": 50, "secondary": 45, "tertiary": 40, "trunk": 60, "motorway": 60, "residential": 28, "living_street": 16, "unclassified": 32, "service": 15}
G = None
W = None



def _top(g):
    """Highest-dimension parts only (overlay refuses mixed collections)."""
    if g.geom_type != "GeometryCollection":
        return g
    parts = list(g.geoms)
    if not parts:
        return g
    d = max(shapely.get_dimensions(p) for p in parts)
    return _uu([p for p in parts if shapely.get_dimensions(p) == d])


def _robust():
    """GEOS overlay sometimes fails on OSM slivers; retry on a 1 cm grid instead of losing a whole tile."""
    from shapely.geometry.base import BaseGeometry

    def wrap(name):
        f = getattr(shapely, name)

        def op(self, other, *a, **k):
            try:
                return f(self, other)
            except shapely.errors.GEOSException:
                try:
                    return f(self, other, grid_size=.01)
                except shapely.errors.GEOSException:
                    return f(_top(shapely.make_valid(shapely.set_precision(self, .01))), _top(shapely.make_valid(shapely.set_precision(other, .01))), grid_size=.01)
        return op
    for n in ("intersection", "difference", "union"):
        setattr(BaseGeometry, n, wrap(n))


_robust()
_uu = unary_union


def unary_union(geoms):
    geoms = list(geoms) if not hasattr(geoms, "geom_type") else geoms
    try:
        return _uu(geoms)
    except shapely.errors.GEOSException:
        return shapely.union_all([shapely.make_valid(x) for x in geoms], grid_size=.01)


def lanes_of(t):
    hw = t["highway"]
    one = t.get("oneway") in ("yes", "1", "true") or t.get("junction") == "roundabout"
    rev = t.get("oneway") == "-1"
    n = num(t.get("lanes"))
    if n is None:
        n = {"primary": 2 if one else 4, "secondary": 2, "tertiary": 1 if one else 2, "trunk": 2 if one else 4, "motorway": 3 if one else 6}.get(hw, 1 if (one or hw in ("living_street", "service")) else 2)
    n = int(max(1, min(n, 6)))
    if not (one or rev) and n == 1 and hw not in ("living_street", "service", "residential"):
        n = 2
    return n, one or rev, rev


class World:
    """All typed features needed by the tile workers (built once, inherited/pickled)."""

    def __init__(self, g):
        self.rng = np.random.default_rng(g.cfg["seed"])
        self.play = self._play_zone(g)
        self.bridge_poly = unary_union([p for _, t, p in g.polys if t.get("man_made") == "bridge" and "Galata Köprüsü" in t.get("name", "")])
        self.bridge = landmarks.BridgeProfile(self.bridge_poly, g)
        self.landmark_ids, self.landmark_polys = landmarks.landmark_footprints(g)
        self.buildings, self.roads, self.foot, self.steps, self.green, self.pedarea = [], [], [], [], [], []
        used = set()
        for i, t, p in g.polys:
            if "building" in t and t["building"] not in ("roof", "no", "construction") and t.get("location") != "underground" and p.area > 9:
                if (i, round(p.area)) in used or i in self.landmark_ids:
                    continue
                used.add((i, round(p.area)))
                c = p.representative_point()
                if not g.land.contains(c) or p.intersects(self.landmark_polys) and p.intersection(self.landmark_polys).area > .3 * p.area:
                    continue
                q = p.simplify(0.25)
                q = q if q.is_valid and q.geom_type == "Polygon" else p
                self.buildings.append((i, t, shapely.set_precision(q, 0.01) if False else q))
            elif t.get("leisure") in ("park", "garden", "playground") or t.get("landuse") in ("grass", "forest", "cemetery", "meadow", "flowerbed") or t.get("natural") in ("wood", "scrub", "grassland", "grass"):
                self.green.append(p)
            elif t.get("highway") in ("pedestrian", "footway") and t.get("area") == "yes" or t.get("place") == "square":
                self.pedarea.append(p)
        # drop duplicates (relation outer == way) by centroid
        seen, bl = set(), []
        for b in self.buildings:
            k = (round(b[2].centroid.x), round(b[2].centroid.y), round(b[2].area / 5))
            if k not in seen:
                seen.add(k)
                bl.append(b)
        self.buildings = bl
        for i, t, pts, nds in g.ways:
            hw = t.get("highway")
            if not hw or hw in SKIP_HW or len(pts) < 2 or t.get("tunnel") in ("yes", "building_passage") or t.get("area") == "yes" or t.get("indoor") == "yes" or num(t.get("layer"), 0) < 0:
                continue
            l = LineString(pts)
            if hw in CAR_HW:
                n, one, rev = lanes_of(t)
                self.roads.append((i, t, l, nds, n, one, rev, n * CAR_HW[hw] + (.5 if n > 1 else .3)))
            elif hw == "steps":
                self.steps.append((i, t, l, num(t.get("width"), 3.2 if l.length > 6 else 2.4)))
            else:
                self.foot.append((i, t, l, num(t.get("width"), 6.0 if hw == "pedestrian" else 2.4)))
        self.trees = [(x, y) for _, t, x, y in g.nodes if t.get("natural") == "tree"]
        self.nodes = g.nodes
        self.tram = [LineString(p) for _, t, p, _ in g.ways if t.get("railway") == "tram" and len(p) > 1 and t.get("tunnel") != "yes"]
        self.bt = STRtree([b[2] for b in self.buildings])
        self.heights()

    def _play_zone(self, g):
        """Fully detailed area: Findikli - Karakoy - Galata - bridge - Eminonu - Sirkeci."""
        P = [(41.0312, 28.9895), (41.0285, 28.9855), (41.0252, 28.9815), (41.0226, 28.9765), (41.0218, 28.9743), (41.0185, 28.9718), (41.0170, 28.9715), (41.0162, 28.9770)]
        spine = LineString([g.enu(*p) for p in P]).buffer(190)
        return unary_union([spine, Point(0, 0).buffer(270), LineString([(0, 0), g.enu(41.0285, 28.9745)]).buffer(90)])

    def heights(self):
        self.h = []
        for i, t, p in self.buildings:
            r = np.random.default_rng([1453, abs(i) % (2 ** 31)])
            c = p.centroid
            st, lo, hi = style_of(c.x, c.y, t, p, r)
            lv = num(t.get("building:levels"))
            h = num(t.get("height"))
            fl = 3.2
            if lv is None and h is not None:
                lv = max(1, round((h - 1.0) / fl))
            if lv is None:
                lv = int(r.integers(lo, hi + 1))
                if p.area < 45:
                    lv = min(lv, 3)
            self.h.append((st, int(max(1, min(lv, 30)))))


def style_of(x, y, t, p, r):
    b = t.get("building")
    if b in ("mosque", "church", "synagogue") or t.get("amenity") == "place_of_worship":
        return "stone_low", 2, 2
    if x > 2300:  # Asian side
        return ("apart" if r.random() < .8 else "wood"), 3, 6
    if y > -620:  # north of the Golden Horn
        if x > 560 and y < 470 and abs((y - 40) - .69 * (x - 700)) < 95 and p.area > 350:
            return "modern", 3, 3
        if x > -450 and y < 420:
            if y < -150 or (x > 250 and y < 260):
                return ("han" if r.random() < .55 else "galata"), 4, 6
            return ("galata" if r.random() < .68 else ("han" if r.random() < .3 else "apart")), 4, 6
        return ("galata" if r.random() < .4 else "apart"), 4, 7
    if y > -1300 and x < 420:
        return ("han" if r.random() < .5 else ("galata" if r.random() < .3 else "apart")), 3, 5
    if x > 420 and y > -1880:
        return "stone_low", 1, 2
    u = r.random()
    return ("wood" if u < .3 else "galata" if u < .5 else "apart"), 2, 4


PAL = {
    "galata": [(.87, .80, .66), (.80, .66, .47), (.78, .55, .44), (.85, .82, .76), (.70, .73, .70), (.76, .62, .55), (.90, .86, .76), (.62, .60, .56), (.72, .47, .38), (.83, .74, .52)],
    "han": [(.80, .76, .68), (.70, .67, .61), (.86, .82, .74), (.76, .69, .57), (.62, .60, .56)],
    "apart": [(.88, .86, .80), (.84, .76, .62), (.76, .78, .78), (.86, .70, .56), (.72, .76, .68), (.82, .82, .80), (.78, .64, .58), (.68, .74, .78), (.90, .84, .70)],
    "wood": [(.42, .27, .19), (.86, .83, .76), (.55, .38, .30), (.74, .62, .44), (.52, .58, .54), (.70, .42, .34), (.60, .66, .70)],
    "stone_low": [(.82, .78, .70), (.76, .72, .64), (.86, .83, .76)],
    "modern": [(.82, .82, .80), (.74, .74, .73)],
}
WALLMAT = {"galata": "plaster", "han": "ashlar", "apart": "plaster", "wood": "siding", "stone_low": "ashlar", "modern": "granite"}
FH = {"galata": 3.45, "han": 3.7, "apart": 3.0, "wood": 3.1, "stone_low": 3.6, "modern": 4.2}
GH = {"galata": 4.0, "han": 4.4, "apart": 3.6, "wood": 3.1, "stone_low": 3.8, "modern": 5.0}
WIN = {
    "galata": [["W_sash", "W_french"], ["W_arch", "W_french"], ["W_shutter"], ["W_sash_wood"], ["W_sash", "W_arch"], ["W_sash", "W_oriel"]],
    "han": [["W_sash"], ["W_arch"], ["W_sash_wood", "W_french"], ["W_arch", "W_sash"]],
    "apart": [["W_pvc", "W_balcony"], ["W_wide", "W_balcony_solid"], ["W_wide", "W_balcony"], ["W_pvc", "W_balcony_solid"], ["W_pvc"]],
    "wood": [["W_shutter", "W_oriel"], ["W_sash_wood", "W_oriel"], ["W_shutter"]],
    "stone_low": [["W_sash_wood"], ["W_arch"]],
    "modern": [["W_wide"]],
}
SHOPS = ["S_shop", "S_shop_wood", "S_shop_green", "S_shop_red", "S_shop_cream", "S_market", "S_shop", "S_shop_wood"]


def ring_of(p):
    r = np.array(p.exterior.coords)[:-1, :2]
    return r if p.exterior.is_ccw else r[::-1]


def roof_tiles(m, poly, z, pitch, mat, col, over=.35, eave=.12):
    """Hip roof from inward offsets of the footprint; returns ridge height."""
    base = poly.buffer(over, join_style=2, mitre_limit=2.5)
    if base.geom_type != "Polygon":
        base = max(base.geoms, key=lambda q: q.area)
    base = Polygon(base.exterior)
    lo, hi = 0.0, 40.0
    for _ in range(12):  # inradius by bisection
        mid = (lo + hi) / 2
        lo, hi = (mid, hi) if not base.buffer(-mid).is_empty else (lo, mid)
    inr = min(lo * .985, 7.0)
    steps = [0, inr * .35, inr * .62, inr * .82, inr]
    t = math.tan(math.radians(pitch))
    m.prism(ring_of(base), z - eave, z, "planks", (.55, .45, .38, 0))
    m.poly(ring_of(base), z - eave, "planks", (.55, .45, .38, 0), up=False)
    import mapbox_earcut as earcut
    prev = base
    for a, b in zip(steps[:-1], steps[1:]):
        cur = base.buffer(-b, join_style=2, mitre_limit=8)
        ann = prev.difference(cur) if not cur.is_empty else prev
        for q in getattr(ann, "geoms", [ann]):
            if q.geom_type != "Polygon" or q.area < .01:
                continue
            rings = [np.array(q.exterior.coords)[:-1, :2]] + [np.array(h.coords)[:-1, :2] for h in q.interiors]
            P = np.concatenate(rings)
            T = earcut.triangulate_float64(P, np.cumsum([len(x) for x in rings]).astype(np.uint32)).reshape(-1, 3)
            d = shapely.distance(shapely.points(P), base.exterior)
            Z = z + np.minimum(d, b) * t
            V = np.column_stack([P, Z])[T]
            n = np.cross(V[:, 1] - V[:, 0], V[:, 2] - V[:, 0])
            fl = n[:, 2] < 0
            V[fl] = V[fl][:, ::-1]
            n[fl] *= -1
            l = np.linalg.norm(n, axis=1)
            ok = l > 1e-6
            V, n = V[ok], n[ok] / l[ok, None]
            if len(V) == 0:
                continue
            h = np.column_stack([-n[:, 1], n[:, 0]])
            hl = np.linalg.norm(h, axis=1, keepdims=True)
            h = np.where(hl > 1e-3, h / np.maximum(hl, 1e-9), [[1.0, 0]])
            dn = np.column_stack([-h[:, 1], h[:, 0]])
            u = (V[..., :2] * h[:, None]).sum(-1)
            v = (V[..., :2] * dn[:, None]).sum(-1) / math.cos(math.radians(pitch))
            m.add(V.reshape(-1, 3), np.repeat(n, 3, 0), np.stack([u, v], -1).reshape(-1, 2), np.arange(len(V) * 3).reshape(-1, 3), mat, col)
        prev = cur
        if cur.is_empty:
            break
    if not prev.is_empty:
        for q in getattr(prev, "geoms", [prev]):
            if q.geom_type == "Polygon" and q.area > .02:
                m.poly(np.array(q.exterior.coords)[:-1, :2], z + steps[-1] * t, mat, col)
    return z + inr * t


def building(m, inst, w, g, idx, detail, r):
    bid, t, poly = w.buildings[idx]
    style, floors = w.h[idx]
    ring = ring_of(poly)
    n = len(ring)
    nxt = np.roll(ring, -1, 0)
    L = np.hypot(*(nxt - ring).T)
    keep = L > .05
    ring, nxt, L = ring[keep], nxt[keep], L[keep]
    gz = g.H(ring[:, 0], ring[:, 1]) + CURB
    z0 = float(gz.max()) + .02
    zb = float(gz.min()) - .5
    col = np.array(PAL[style][r.integers(len(PAL[style]))]) * r.uniform(.93, 1.04)
    col = np.clip(col, 0, 1)
    wall = WALLMAT[style]
    if style == "galata" and r.random() < .22:
        wall = "plaster_old"
    if style in ("galata", "han") and r.random() < .10:
        wall, col = "brick", np.array([.95, .88, .84])
    C = (*col, 0)
    fh, gh = FH[style], GH[style]
    top = z0 + gh + (floors - 1) * fh
    trimc = (*np.clip(col * 1.08 + .04, 0, 1), 0)
    stone = (.80, .76, .69, 0)
    winset = WIN[style][r.integers(len(WIN[style]))]
    flat = style == "modern" or (style in ("apart", "han") and r.random() < .55) or poly.area > 900 or (style == "galata" and r.random() < .3)
    mids = (ring + nxt) / 2
    d = (nxt - ring) / L[:, None]
    nrm = np.column_stack([d[:, 1], -d[:, 0]])
    # party walls: something else directly outside
    party = np.zeros(len(L), bool)
    for k in range(len(L)):
        hit = w.bt.query(Point(mids[k] + nrm[k] * .9), predicate="intersects")
        party[k] = any(h != idx for h in hit)
    P, U, CC = [], [], []

    def rect(k, a, b, za, zc, off=0.0):
        p, q = ring[k] + d[k] * a + nrm[k] * off, ring[k] + d[k] * b + nrm[k] * off
        P.append(((*p, za), (*q, za), (*q, zc), (*p, zc)))
        U.append(((a, za - z0), (b, za - z0), (b, zc - z0), (a, zc - z0)))

    bay = {"galata": 2.35, "han": 2.7, "apart": 3.4, "wood": 2.6, "stone_low": 3.4, "modern": 3.0}[style] * r.uniform(.94, 1.1)
    shoppy = style in ("galata", "han") or r.random() < .45
    if not detail:
        Pf, Uf = [], []
        for k in range(len(L)):
            p, q = ring[k], nxt[k]
            if party[k] or L[k] < 2:
                rect(k, 0, L[k], zb, top)
                continue
            rect(k, 0, L[k], zb, z0)
            nb = max(1, round(L[k] / bay))
            Pf.append(((*p, z0), (*q, z0), (*q, top), (*p, top)))
            Uf.append(((0, 0), (nb, 0), (nb, floors), (0, floors)))
        if Pf:
            sid = {"galata": 0, "han": 0, "apart": .5, "wood": .25, "stone_low": 0, "modern": .75}[style]
            m.quads(np.array(Pf), np.array(Uf), "farfacade", (*col, sid))
        if P:
            m.quads(np.array(P), np.array(U), "plaster_old", C)
    else:
        ground = "ashlar" if style == "galata" and r.random() < .5 else wall
        doors = 0
        order = np.argsort(-L)
        door_wall = next((k for k in order if not party[k] and abs(gz[k] - z0) < .7 and L[k] > 3.2), None)
        Rq, Ru = [], []

        def cell(k, a, b, za, zc, piece, sc=1.0):
            """wall bay with a recessed opening; adds the unit instance"""
            key = "S" if piece[0] == "S" else piece
            ow, oh, sill = SIZES[key]
            sx = min(1.0, (b - a - .2) / ow) if piece[0] != "S" else (b - a - .3) / ow
            if piece[0] == "S":
                sx = min(sx, 1.25)
            sz = min(1.0, (zc - za - sill - .25) / oh) * sc if piece[0] != "S" else (zc - za - .55) / oh
            ow2, oh2 = ow * sx, oh * sz
            ca = (a + b) / 2
            x0, x1, s0, s1 = ca - ow2 / 2, ca + ow2 / 2, za + sill, za + sill + oh2
            rect(k, a, x0, za, zc)
            rect(k, x1, b, za, zc)
            if s0 > za + .01:
                rect(k, x0, x1, za, s0)
            rect(k, x0, x1, s1, zc)
            dep = .30 if piece[0] == "S" else .20
            pA, pB = ring[k] + d[k] * x0, ring[k] + d[k] * x1
            iA, iB = pA - nrm[k] * dep, pB - nrm[k] * dep
            Rq.extend([((*pA, s0), (*iA, s0), (*iA, s1), (*pA, s1)), ((*iB, s0), (*pB, s0), (*pB, s1), (*iB, s1)),
                       ((*pA, s1), (*iA, s1), (*iB, s1), (*pB, s1)), ((*iA, s0), (*pA, s0), (*pB, s0), (*iB, s0))])
            Ru.extend([((0, 0), (dep, 0), (dep, oh2), (0, oh2)), ((0, 0), (dep, 0), (dep, oh2), (0, oh2)),
                       ((0, 0), (0, dep), (ow2, dep), (ow2, 0)), ((0, 0), (0, dep), (ow2, dep), (ow2, 0))])
            pc = ring[k] + d[k] * ca
            yaw = math.atan2(-d[k][1], -d[k][0])
            inst.setdefault(piece, []).append((pc[0], pc[1], s0, yaw, sx, 1, sz, *col, r.random()))
            return x0, x1, s0, s1

        def clutter(piece, k, a, z, off=0.0):
            p = ring[k] + d[k] * a + nrm[k] * off
            inst.setdefault(piece, []).append((p[0], p[1], z, math.atan2(-d[k][1], -d[k][0]), 1, 1, 1, 1, 1, 1, r.random()))

        for k in range(len(L)):
            if party[k] or L[k] < 1.5:
                rect(k, 0, L[k], zb, top)
                continue
            gk = float(min(g.H(*ring[k]), g.H(*nxt[k]))) + CURB
            drop = z0 - float(g.H(*mids[k])) - CURB
            nb = max(1, int(round((L[k] - .3) / bay)))
            e = min(.35, L[k] * .08)
            xs = np.linspace(e, L[k] - e, nb + 1)
            rect(k, 0, e, z0, top)
            rect(k, L[k] - e, L[k], z0, top)
            # plinth / basement
            if z0 - zb > .05:
                m_ = len(P)
                rect(k, 0, L[k], zb, z0)
            wide = L[k] >= 3.0 and drop < .9
            # ground floor
            i = 0
            zg = z0 + gh
            nshop = max(1, int((L[k] - 2 * e) / 3.25)) if wide else nb
            xg = np.linspace(e, L[k] - e, nshop + 1)
            di = int(r.integers(nshop)) if k == door_wall else -1
            for i in range(nshop):
                a, b = xg[i], xg[i + 1]
                if style == "modern":
                    cell(k, a, b, z0, zg, "S_shop")
                elif wide and b - a > 2.4 and (i == di):
                    cell(k, a, b, z0, zg, "S_door")
                elif wide and b - a > 2.4 and shoppy:
                    u = r.random()
                    cell(k, a, b, z0, zg, "S_shutter" if u < .16 else SHOPS[r.integers(len(SHOPS))])
                elif b - a > 1.5:
                    cell(k, a, b, z0, zg, "W_grille")
                else:
                    rect(k, a, b, z0, zg)
            # upper floors
            main = winset[0]
            alt = winset[-1]
            altcol = set()
            if len(winset) > 1 and nb >= 1:
                if alt == "W_oriel":
                    if L[k] > 5:
                        altcol = {nb // 2} if nb < 6 else {nb // 4, nb - 1 - nb // 4}
                elif alt.startswith("W_balcony"):
                    altcol = {j for j in range(nb) if (j + (k % 2)) % 3 == 1 or nb <= 2 and j == 0}
                else:
                    altcol = {nb // 2} if nb % 2 else {nb // 2 - 1, nb // 2}
            for f in range(1, floors):
                za = z0 + gh + (f - 1) * fh
                zc = za + fh
                for j in range(nb):
                    piece = alt if j in altcol and not (alt == "W_french" and f == floors - 1 and r.random() < .5) else main
                    if xs[j + 1] - xs[j] < 1.25:
                        rect(k, xs[j], xs[j + 1], za, zc)
                        continue
                    if piece in ("W_balcony", "W_balcony_solid", "W_oriel") and xs[j + 1] - xs[j] < 2.4:
                        piece = main
                    x0, x1, s0, s1 = cell(k, xs[j], xs[j + 1], za, zc, piece)
                    if style in ("apart", "galata", "han") and piece[2] != "b" and r.random() < (.16 if style == "apart" else .07):
                        clutter("P_ac", k, (x0 + x1) / 2, za + .12)
            # string courses + cornice
            a0, b0 = ring[k] - d[k] * .0, nxt[k]
            if style in ("galata", "han", "stone_low"):
                bands = [(z0 + gh - .1, .22, .10), (top - .45, .18, .12), (top - .27, .15, .28), (top - .12, .14, .42)]
                if style == "han":
                    bands += [(z0 + gh + (f - 1) * fh - .08, .14, .06) for f in range(2, floors)]
            elif style == "apart":
                bands = [(z0 + gh - .05, .12, .04), (top - .10, .14, .25)]
            elif style == "wood":
                bands = [(z0 + gh + (f - 1) * fh - .1, .16, .05) for f in range(1, floors)]
            else:
                bands = [(z0 + gh - .2, .3, .05), (top - .5, .5, .12)]
            for zz, hh, out in bands:
                p, q = a0 - d[k] * out, b0 + d[k] * out
                o = nrm[k] * out
                pts = [np.array([*a0, 0]), np.array([*b0, 0])]
                A, B = np.array([*(p + o), 0]), np.array([*(q + o), 0])
                zl, zh = np.array([0, 0, zz]), np.array([0, 0, zz + hh])
                bc = trimc if style != "wood" else (.88, .86, .8, 0)
                mt = "ashlar" if style in ("han", "stone_low", "galata") else "plaster"
                m.quad(A + zl, B + zl, B + zh, A + zh, mt, bc)
                m.quad(A + zh, B + zh, pts[1] + zh, pts[0] + zh, mt, bc)
                m.quad(pts[0] + zl, pts[1] + zl, B + zl, A + zl, mt, bc)
            # quoins / corner pilasters on masonry buildings
            if style in ("han",) and L[k] > 6:
                for aa in (.0, L[k] - .55):
                    p, q = ring[k] + d[k] * aa, ring[k] + d[k] * (aa + .55)
                    o = nrm[k] * .09
                    A, B = np.array([*(p + o), z0]), np.array([*(q + o), z0])
                    zz = np.array([0, 0, top - .45 - z0])
                    m.quad(A, B, B + zz, A + zz, "ashlar", trimc)
                    a1, b1 = np.array([*p, z0]), np.array([*q, z0])
                    m.quad(a1, A, A + zz, a1 + zz, "ashlar", trimc)
                    m.quad(B, b1, b1 + zz, B + zz, "ashlar", trimc)
            # rain pipe
            if r.random() < .5:
                p = ring[k] + d[k] * .15 + nrm[k] * .07
                m.tube([(*p, z0), (*p, top - .1)], .045, 6, "metal", (.55, .55, .54, 0))
        if P:
            Pa, Ua = np.array(P), np.array(U)
            lowq = Pa[:, 2, 2] <= z0 + .01
            gq = (Pa[:, 0, 2] < z0 + gh - .02) & ~lowq
            up = ~lowq & ~gq
            m.quads(Pa[lowq], Ua[lowq], "blocks", (.85, .83, .8, 0))
            m.quads(Pa[gq], Ua[gq], ground, C if ground == wall else stone)
            m.quads(Pa[up], Ua[up], wall, C)
        if Rq:
            m.quads(np.array(Rq), np.array(Ru), "plaster" if wall != "ashlar" else "ashlar", trimc)
    # roof
    if flat:
        m.poly(ring, top, "flatroof", (.72, .70, .67, 0))
        if detail:
            inner = poly.buffer(-.22, join_style=2)
            if inner.geom_type == "Polygon" and not inner.is_empty:
                m.prism(ring, top - .02, top + .85, wall, C)
                ir = ring_of(inner)
                m.prism(ir[::-1], top, top + .85, wall, C)
                m.poly(ring, top + .85, "concrete", (.8, .8, .78, 0), holes=[ir[::-1]])
            spots = poly.buffer(-2.2)
            if not spots.is_empty:
                a, b, c_, d_ = spots.bounds
                pts = [Point(r.uniform(a, c_), r.uniform(b, d_)) for _ in range(14)]
                pts = [p for p in pts if spots.contains(p)]
                yaw = math.atan2(*d[int(np.argmax(L))][::-1])
                for j, piece in enumerate(["P_stairhouse"] + ["P_dish", "P_ac", "P_tank", "P_antenna", "P_dish", "P_ac"][:max(1, len(pts) - 1)]):
                    if j < len(pts) and all(pts[j].distance(q) > 2.8 for q in pts[:j]):
                        inst.setdefault(piece, []).append((pts[j].x, pts[j].y, top, yaw + (0 if piece != "P_dish" else 0), 1, 1, 1, 1, 1, 1, r.random()))
    else:
        lead = style == "stone_low"
        rt = (.95, .9, .86, 0) if not lead else (.62, .66, .70, 0)
        ridge = roof_tiles(m, poly, top + .02, 24 if style != "wood" else 27, "lead" if lead else ("rooftile" if r.random() < .6 else "rooftile_old"), rt, .4 if style != "wood" else .7)
        if detail or r.random() < .3:
            c = poly.representative_point()
            for _ in range(int(r.integers(1, 3))):
                p = Point(c.x + r.uniform(-2.5, 2.5), c.y + r.uniform(-2.5, 2.5))
                if poly.buffer(-.8).contains(p):
                    zz = top + poly.exterior.distance(p) * .44
                    inst.setdefault("P_chimney", []).append((p.x, p.y, zz, r.uniform(0, 6.28), 1, 1, 1, 1, 1, 1, r.random()))
            if r.random() < .5 and poly.buffer(-1).contains(c):
                inst.setdefault(["P_dish", "P_antenna"][int(r.integers(2))], []).append((c.x, c.y, top + poly.exterior.distance(c) * .42, 3.4, 1, 1, 1, 1, 1, 1, r.random()))
    return top


def _clean(p):
    """Polygonal, valid, without slivers that GEOS cannot clip."""
    if not p.is_valid:
        p = shapely.make_valid(p)
    p = shapely.set_precision(p, 0.002)
    parts = [q for q in getattr(p, "geoms", [p]) if q.geom_type == "Polygon" and q.area > 1e-3]
    return shapely.MultiPolygon(parts) if parts else Polygon()


def _clip(p, a, b, c, d):
    try:
        return shapely.clip_by_rect(p, a, b, c, d)
    except shapely.errors.GEOSException:
        try:
            return p.intersection(shapely.box(a, b, c, d))
        except shapely.errors.GEOSException:
            return Polygon()


def drape(m, g, poly, off, mat, col, cell, zf):
    """Terrain-following surface for a polygon (cut by a regular grid, earcut per cell)."""
    if poly.is_empty:
        return
    import mapbox_earcut as earcut
    poly = _clean(poly)
    if poly.is_empty:
        return
    x0, y0, x1, y1 = poly.bounds
    for i in range(int(math.floor(x0 / cell)), int(math.ceil(x1 / cell))):
        col_ = _clip(poly, i * cell, y0 - 1, (i + 1) * cell, y1 + 1)
        if col_.is_empty:
            continue
        a, b, c, d = col_.bounds
        for j in range(int(math.floor(b / cell)), int(math.ceil(d / cell))):
            q = _clip(col_, i * cell, j * cell, (i + 1) * cell, (j + 1) * cell)
            for s in getattr(q, "geoms", [q]):
                if s.geom_type != "Polygon" or s.area < 1e-3:
                    continue
                rings = [np.array(s.exterior.coords)[:-1, :2]] + [np.array(h.coords)[:-1, :2] for h in s.interiors]
                P = np.concatenate(rings)
                T = earcut.triangulate_float64(P, np.cumsum([len(r) for r in rings]).astype(np.uint32)).reshape(-1, 3)
                if len(T) == 0:
                    continue
                k = P[T]
                sg = (k[:, 1, 0] - k[:, 0, 0]) * (k[:, 2, 1] - k[:, 0, 1]) - (k[:, 1, 1] - k[:, 0, 1]) * (k[:, 2, 0] - k[:, 0, 0])
                T = np.where((sg > 0)[:, None], T, T[:, ::-1])
                Z = zf(P[:, 0], P[:, 1]) + off
                e = 1.0
                gx = (zf(P[:, 0] + e, P[:, 1]) - zf(P[:, 0] - e, P[:, 1])) / (2 * e)
                gy = (zf(P[:, 0], P[:, 1] + e) - zf(P[:, 0], P[:, 1] - e)) / (2 * e)
                N = np.column_stack([-gx, -gy, np.ones(len(P))])
                N /= np.linalg.norm(N, axis=1, keepdims=True)
                m.add(np.column_stack([P, Z]), N, P, T, mat, col)


def skirt(m, line, zf, lo, hi, mat, col, left=True, step=4.0):
    """Vertical strip along a line, facing left (or right)."""
    c = np.array(shapely.segmentize(line, step).coords)[:, :2]
    if len(c) < 2:
        return
    z = zf(c[:, 0], c[:, 1])
    a, b = np.column_stack([c[:-1], z[:-1]]), np.column_stack([c[1:], z[1:]])
    L = np.linalg.norm(b - a, axis=1)
    s = np.concatenate([[0], np.cumsum(L)])
    Q = np.stack([b + [0, 0, lo], a + [0, 0, lo], a + [0, 0, hi], b + [0, 0, hi]], 1)
    U = np.stack([np.stack([s[1:], np.full(len(L), lo)], 1), np.stack([s[:-1], np.full(len(L), lo)], 1), np.stack([s[:-1], np.full(len(L), hi)], 1), np.stack([s[1:], np.full(len(L), hi)], 1)], 1)
    if not left:
        Q, U = Q[:, [1, 0, 3, 2]], U[:, [1, 0, 3, 2]]
    m.quads(Q, U, mat, col)


def strip(m, line, off, width, zf, dz, mat, col, step=3.0):
    l = line.parallel_offset(abs(off), "left" if off > 0 else "right") if abs(off) > .01 else line
    for q in getattr(l, "geoms", [l]):
        if q.is_empty or q.length < .3:
            continue
        c = np.array(shapely.segmentize(q, step).coords)[:, :2]
        t = np.gradient(c, axis=0)
        t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9)
        nn = np.column_stack([-t[:, 1], t[:, 0]]) * width / 2
        A, B = c + nn, c - nn
        A3, B3 = np.column_stack([A, zf(A[:, 0], A[:, 1]) + dz]), np.column_stack([B, zf(B[:, 0], B[:, 1]) + dz])
        s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(c, axis=0), axis=1))])
        Q = np.stack([B3[:-1], B3[1:], A3[1:], A3[:-1]], 1)
        U = np.stack([np.stack([s[:-1], 0 * s[1:]], 1), np.stack([s[1:], 0 * s[1:]], 1), np.stack([s[1:], 0 * s[1:] + width], 1), np.stack([s[:-1], 0 * s[1:] + width], 1)], 1)
        m.quads(Q, U, mat, col)


def dashes(m, line, off, width, zf, on=2.5, gap=4.0):
    d = 1.0
    while d + on < line.length - 1:
        strip(m, shapely.ops.substring(line, d, d + on), off, width, zf, .012, "roadpaint", (.9, .9, .88, 0))
        d += on + gap


def init():
    global G, W
    import pickle
    G = geodata.load()
    with open(OUT / "world.pkl", "rb") as f:
        W = pickle.load(f)


def tile(job):
    i, j = job
    g, w = G, W
    B = box(i * TILE, j * TILE, (i + 1) * TILE, (j + 1) * TILE).intersection(g.bounds)
    if B.is_empty or B.area < 10:
        return None
    land = g.land.intersection(B.buffer(3))
    if land.is_empty:
        return None
    r = np.random.default_rng([1453, i + 500, j + 500])
    Bx = B.buffer(25)
    near = w.play.intersects(B)
    zf = lambda x, y: g.H(x, y)
    bl = [w.buildings[k][2] for k in w.bt.query(Bx)] + ([w.landmark_polys.intersection(Bx)] if w.landmark_polys.intersects(Bx) else [])
    bl = unary_union(bl)
    sett, asph, steps = [], [], []
    roads = [x for x in w.roads if x[2].intersects(Bx)]
    for _, t, l, _, n, one, rev, wd in roads:
        if t.get("bridge") == "yes" and not l.intersects(land):
            continue
        s = t.get("surface", "")
        old = s in ("sett", "cobblestone", "paving_stones") or (not s and t["highway"] == "living_street")
        (sett if old else asph).append(l.buffer(wd / 2, cap_style=2 if t["highway"] in ("living_street",) else 1))
    guard = bl.buffer(.7, join_style=2)
    A = unary_union(asph).difference(guard) if asph else Polygon()
    S = unary_union(sett).difference(guard).difference(A) if sett else Polygon()
    stl = [x for x in w.steps if x[2].intersects(Bx)]
    bridge = w.bridge_poly
    SP = unary_union([l.buffer(wd / 2, cap_style=2) for _, _, l, wd in stl]).difference(bl).difference(A.buffer(.2)).difference(S.buffer(.2)) if stl else Polygon()
    R = unary_union([A, S]).buffer(-.6, join_style=1).buffer(.6, join_style=1)
    A, S = A.intersection(R), S.intersection(R)
    land = land.difference(bridge)
    ft = [x for x in w.foot if x[2].intersects(Bx)]
    F = unary_union([l.buffer(wd / 2) for _, _, l, wd in ft] + [p for p in w.pedarea if p.intersects(Bx)] or [Polygon()])
    gr = unary_union([p for p in w.green if p.intersects(Bx)] or [Polygon()])
    base = land.difference(bl)
    curb = R.buffer(.17, join_style=2).difference(R).intersection(base).difference(SP)
    walk = base.difference(R).difference(curb).difference(SP)
    F = F.intersection(walk)
    gr = gr.intersection(walk).difference(F).buffer(-.05)
    rest = walk.difference(F).difference(gr)
    shore = g.land.boundary.intersection(Bx.buffer(40))
    prom = rest.union(F).intersection(shore.buffer(26)) if not shore.is_empty and near else Polygon()
    F, rest = F.difference(prom), rest.difference(prom)
    m = Mesh()
    c = 8.0 if near else 16.0
    cl = lambda q: q.intersection(B)
    drape(m, g, cl(A), 0, "asphalt", (.9, .9, .9, 0), c, zf)
    drape(m, g, cl(S), 0, "sett", (.92, .92, .92, 0), c, zf)
    drape(m, g, cl(curb), CURB, "granite", (.85, .85, .86, 0), c, zf)
    drape(m, g, cl(F), CURB, "paving", (.95, .93, .9, 0), c, zf)
    drape(m, g, cl(prom), CURB, "promenade", (.95, .94, .92, 0), c, zf)
    drape(m, g, cl(rest), CURB, "sidewalk" if near or j * TILE > -1500 else "sidewalk", (.92, .91, .89, 0), c, zf)
    drape(m, g, cl(gr), CURB, "grass", (.80, .88, .66, 0), c, zf)
    for q in getattr(cl(R), "geoms", [cl(R)]):
        if q.geom_type != "Polygon":
            continue
        for ring in [q.exterior] + list(q.interiors):
            c_ = np.array(ring.coords)
            ccw = ring.is_ccw
            ls = LineString(ring.coords).difference(B.exterior.buffer(.01))
            for part in getattr(ls, "geoms", [ls]):
                if part.geom_type == "LineString" and part.length > .05:
                    inside_left = ccw if ring is q.exterior else not ccw
                    skirt(m, part, zf, -.02, CURB, "granite", (.8, .8, .81, 0), left=inside_left)
    # stairs
    for _, t, l, wd in stl:
        if not B.contains(l.interpolate(.5, normalized=True)):
            continue
        stairs(m, g, l, wd, SP)
    # quay wall
    qb = g.land.boundary.intersection(B)
    for part in getattr(qb, "geoms", [qb]):
        if part.geom_type != "LineString" or part.length < .3 or part.distance(g.bounds.exterior) < .5 and part.within(g.bounds.exterior.buffer(1)):
            continue
        p = part.interpolate(min(.5, part.length / 2))
        q = part.interpolate(min(.5, part.length / 2) + .05)
        nx, ny = -(q.y - p.y), q.x - p.x
        ln = math.hypot(nx, ny) or 1
        left_land = g.land.contains(Point(p.x + nx / ln * .3, p.y + ny / ln * .3))
        skirt(m, part, lambda x, y: np.full(len(x), geodata.QUAY), -8.0, CURB, "blocks", (.62, .62, .60, 0), left=not left_land)
    # markings, tram
    if near or True:
        for _, t, l, _, n, one, rev, wd in roads:
            if t["highway"] in ("primary", "secondary", "tertiary", "trunk", "primary_link") and t.get("bridge") != "yes" and l.intersects(B):
                for lb in [l.intersection(B)]:
                    for q in getattr(lb, "geoms", [lb]):
                        if q.geom_type != "LineString" or q.length < 12:
                            continue
                        lw = (wd - .5) / n
                        for k in range(1, n):
                            o = -wd / 2 + .25 + k * lw
                            if not one and k == n / 2:
                                strip(m, q, o + .1, .12, zf, .012, "roadpaint", (.9, .9, .88, 0))
                                strip(m, q, o - .1, .12, zf, .012, "roadpaint", (.9, .9, .88, 0))
                            else:
                                dashes(m, q, o, .13, zf)
                        for o in (-wd / 2 + .22, wd / 2 - .22):
                            strip(m, q, o, .11, zf, .012, "roadpaint", (.9, .9, .88, 0))
        for l in w.tram:
            lb = l.intersection(B)
            for q in getattr(lb, "geoms", [lb]):
                if q.geom_type == "LineString" and q.length > 2 and not q.intersects(bridge):
                    onroad = q.centroid.within(R)
                    b = 0 if onroad else CURB
                    strip(m, q, 0, 2.3, zf, b + .008, "concrete", (.62, .61, .6, 0))
                    for o in (-.75, .75):
                        strip(m, q, o, .07, zf, b + .016, "metal", (.62, .62, .64, 0))
    inst = {}
    # crosswalks
    for _, t, x, y in w.nodes:
        if t.get("highway") == "crossing" and B.contains(Point(x, y)):
            best = min(roads, key=lambda q: q[2].distance(Point(x, y)), default=None)
            if best is None or best[2].distance(Point(x, y)) > 2 or best[7] < 4:
                continue
            l, wd = best[2], best[7]
            s = l.project(Point(x, y))
            a, b = l.interpolate(max(0, s - 1)), l.interpolate(min(l.length, s + 1))
            dx, dy = b.x - a.x, b.y - a.y
            ln = math.hypot(dx, dy)
            if ln < .5:
                continue
            dx, dy = dx / ln, dy / ln
            k = -wd / 2 + .5
            while k < wd / 2 - .5:
                cx, cy = x - dy * k, y + dx * k
                strip(m, LineString([(cx - dx * 1.6, cy - dy * 1.6), (cx + dx * 1.6, cy + dy * 1.6)]), 0, .5, zf, .013, "roadpaint", (.93, .93, .9, 0))
                k += 1.0
    # buildings
    bm = Mesh()
    boxes = []
    for k in w.bt.query(B):
        c0 = w.buildings[k][2].centroid
        if not (i * TILE <= c0.x < (i + 1) * TILE and j * TILE <= c0.y < (j + 1) * TILE):
            continue
        det = w.play.contains(c0)
        rb = np.random.default_rng([1453, abs(w.buildings[k][0]) % (2 ** 31), 7])
        building(bm, inst, w, g, int(k), det, rb)
    furniture(inst, w, g, B, R, bl, walk, prom, gr, roads, near, r)
    name = f"{i + 50:02d}_{j + 50:02d}"
    m.write(OUT / "meshes" / f"Ground_{name}.ilcm")
    ok = bm.write(OUT / "meshes" / f"Bldg_{name}.ilcm")
    counts = {}
    for piece, rows in inst.items():
        counts[piece] = write_instances(OUT / "inst" / f"{name}__{piece}.bin", rows)
    return name, near, m.tris, bm.tris, counts, bool(ok)


def stairs(m, g, l, wd, SP):
    c = np.array(l.coords)[:, :2]
    zs = g.H(c[:, 0], c[:, 1]) + CURB
    if zs[0] > zs[-1]:
        l = LineString(l.coords[::-1])
    z0, z1 = float(g.H(*l.coords[0][:2])) + CURB, float(g.H(*l.coords[-1][:2])) + CURB
    n = max(2, int(math.ceil((z1 - z0) / .16)))
    n = min(n, max(2, int(l.length / .28)))
    if z1 - z0 < .3:
        n = 2
    for k in range(n):
        a, b = l.length * k / n, l.length * (k + 1) / n
        p, q = l.interpolate(a), l.interpolate(b)
        dx, dy = q.x - p.x, q.y - p.y
        ln = math.hypot(dx, dy)
        if ln < 1e-3:
            continue
        nx, ny = -dy / ln * wd / 2, dx / ln * wd / 2
        zt = z0 + (z1 - z0) * (k + 1) / n
        zl = zt - (z1 - z0) / n
        col = (.90, .88, .84, 0)
        L0, R0, L1, R1 = (p.x + nx, p.y + ny), (p.x - nx, p.y - ny), (q.x + nx, q.y + ny), (q.x - nx, q.y - ny)
        m.quad((*R0, zt), (*R1, zt), (*L1, zt), (*L0, zt), "granite", col)
        m.quad((*L0, zl - .3), (*R0, zl - .3), (*R0, zt), (*L0, zt), "granite", col)
        for s, (A, C_) in ((1, (L1, L0)), (-1, (R0, R1))):
            m.quad((*A, zl - 2.5), (*C_, zl - 2.5), (*C_, zt), (*A, zt), "blocks", (.8, .78, .75, 0))


def furniture(inst, w, g, B, R, bl, walk, prom, green, roads, near, r):
    def put(piece, x, y, z, yaw, s=1.0, c=(1, 1, 1)):
        inst.setdefault(piece, []).append((x, y, z, yaw, s, s, s, *c, r.random()))
    free = walk.buffer(-.45)
    shapely.prepare(free)
    H = lambda x, y: float(g.H(x, y)) + CURB
    B0 = B
    # trees: mapped + street rows + parks
    for x, y in w.trees:
        if B.contains(Point(x, y)):
            put(f"TREE_{int(r.integers(3))}", x, y, H(x, y) - .05, r.uniform(0, 6.28), r.uniform(.8, 1.15))
    gb = green.intersection(B)
    if not gb.is_empty:
        dens = 1 / 85.0
        for _ in range(int(gb.area * dens)):
            a, b, c, d = gb.bounds
            for _ in range(8):
                p = Point(r.uniform(a, c), r.uniform(b, d))
                if gb.buffer(-1).contains(p):
                    put(f"TREE_{int(r.integers(3))}", p.x, p.y, H(p.x, p.y) - .05, r.uniform(0, 6.28), r.uniform(.75, 1.3))
                    break
    if not near and R.is_empty:
        return
    for _, t, l, _, n, one, rev, wd in roads:
        hw = t["highway"]
        if t.get("bridge") == "yes" or l.length < 14:
            continue
        big = hw in ("primary", "secondary", "tertiary")
        gap = 30.0 if big else 24.0
        if not near:
            gap *= 1.5
        d = gap * .4
        k = 0
        while d < l.length - 3:
            p, q = l.interpolate(d), l.interpolate(d + .5)
            dx, dy = (q.x - p.x) * 2, (q.y - p.y) * 2
            side = 1 if (k % 2 == 0 or big) else -1
            x, y = p.x - dy * side * (wd / 2 + .55), p.y + dx * side * (wd / 2 + .55)
            if B.contains(Point(x, y)) and free.buffer(.3).contains(Point(x, y)):
                yaw = math.atan2(dy, dx) - side * math.pi / 2
                put("ST_lamp_road" if big else "ST_lamp", x, y, H(x, y), yaw if big else math.atan2(dy, dx))
            if near:
                for off, piece, pr in ((5.0, "ST_bin", .35), (8.0, "ST_container", .22 if not big else .1)):
                    p2 = l.interpolate(min(d + off, l.length))
                    x, y = p2.x + dy * side * (wd / 2 + .75), p2.y - dx * side * (wd / 2 + .75)
                    if r.random() < pr and B.contains(Point(x, y)) and free.contains(Point(x, y)):
                        put(piece, x, y, H(x, y), math.atan2(dy, dx))
                if big and k % 1 == 0:
                    for off in (10., 20.):
                        p2 = l.interpolate(min(d + off, l.length))
                        x, y = p2.x - dy * (wd / 2 + 1.0), p2.y + dx * (wd / 2 + 1.0)
                        if B.contains(Point(x, y)) and free.buffer(-.7).contains(Point(x, y)):
                            put(f"TREE_{int(r.integers(3))}", x, y, H(x, y) - .05, r.uniform(0, 6.28), r.uniform(.6, .85))
                if hw in ("living_street", "residential") and r.random() < .5:
                    for q_ in range(3):
                        p2 = l.interpolate(min(d + 2 + q_ * 1.6, l.length))
                        x, y = p2.x + dy * side * (wd / 2 + .35), p2.y - dx * side * (wd / 2 + .35)
                        if B.contains(Point(x, y)) and walk.contains(Point(x, y)):
                            put("ST_bollard", x, y, H(x, y), 0)
            d += gap
            k += 1
    for _, t, x, y in w.nodes:
        p = Point(x, y)
        if not B.contains(p):
            continue
        def snap(dist=2.0):
            q = shapely.ops.nearest_points(free, p)[0] if not free.is_empty else p
            return (q.x, q.y) if q.distance(p) < dist * 4 else None
        a = t.get("amenity")
        if t.get("highway") == "bus_stop" and near:
            s = snap()
            if s:
                q = shapely.ops.nearest_points(R, Point(s))[0]
                yaw = math.atan2(q.y - s[1], q.x - s[0]) + math.pi / 2
                if free.buffer(-.3).contains(Point(s[0], s[1])):
                    put("ST_busstop", *s, H(*s), yaw)
        elif a == "bench":
            put("ST_bench", x, y, H(x, y), r.uniform(0, 6.28))
        elif a in ("cafe", "restaurant", "bar", "pub") and near:
            s = snap(2.5)
            if s and r.random() < .55:
                q = shapely.ops.nearest_points(bl, Point(s))[0]
                yaw = math.atan2(q.y - s[1], q.x - s[0])
                ux, uy = -math.sin(yaw), math.cos(yaw)
                nn = int(r.integers(2, 5))
                tc = [(.86, .82, .72), (.62, .16, .13), (.14, .32, .26), (.9, .9, .88), (.2, .32, .5)][int(r.integers(5))]
                for k in range(nn):
                    xx, yy = s[0] + ux * (k - nn / 2) * 1.9 - math.cos(yaw) * .9, s[1] + uy * (k - nn / 2) * 1.9 - math.sin(yaw) * .9
                    if free.buffer(-.5).contains(Point(xx, yy)):
                        put("ST_table", xx, yy, H(xx, yy), yaw)
                        if k % 2 == 0:
                            put("ST_umbrella", xx - math.cos(yaw) * .1, yy + .1, H(xx, yy), yaw, 1.0, tc)
        elif a == "bicycle_rental" or t.get("shop") == "kiosk":
            if free.buffer(-1.2).contains(p):
                put("ST_kiosk", x, y, H(x, y), r.uniform(0, 6.28))
        elif t.get("man_made") == "flagpole":
            put("ST_flag", x, y, H(x, y), 0.4, 1.2)
    # waterfront: railing pieces, mooring posts, benches, lamps, simit carts
    qb = g.land.boundary.intersection(B)
    if near:
        for part in getattr(qb, "geoms", [qb]):
            if part.geom_type != "LineString" or part.length < 6:
                continue
            d = 2.0
            while d < part.length - 1:
                p, q = part.interpolate(d), part.interpolate(d + .5)
                dx, dy = (q.x - p.x) * 2, (q.y - p.y) * 2
                sgn = 1 if g.land.contains(Point(p.x - dy * 1.5, p.y + dx * 1.5)) else -1
                nx, ny = -dy * sgn, dx * sgn
                yaw = math.atan2(ny, nx) - math.pi / 2
                z = geodata.QUAY + CURB
                gap = int(d / 2) % 22 in (0, 1, 2)
                if not gap and walk.contains(Point(p.x + nx * .6, p.y + ny * .6)) and int(d) % 2 == 0:
                    put("ST_railing", p.x + nx * .35 , p.y + ny * .35, z, math.atan2(dy, dx))
                if int(d) % 24 == 10:
                    x, y = p.x + nx * .55, p.y + ny * .55
                    if gap or walk.contains(Point(x, y)):
                        put("ST_mooring", x, y, z, 0)
                if int(d) % 16 == 6:
                    x, y = p.x + nx * 4.2, p.y + ny * 4.2
                    if free.contains(Point(x, y)):
                        put("ST_bench", x, y, H(x, y), math.atan2(ny, nx) + math.pi / 2 + math.pi)
                if int(d) % 20 == 0:
                    x, y = p.x + nx * 6.5, p.y + ny * 6.5
                    if free.contains(Point(x, y)):
                        put("ST_lamp", x, y, H(x, y), math.atan2(dy, dx))
                if int(d) % 20 == 12:
                    x, y = p.x + nx * 9.5, p.y + ny * 9.5
                    if free.buffer(-1).contains(Point(x, y)):
                        put(f"TREE_{int(r.integers(3))}", x, y, H(x, y) - .05, r.uniform(0, 6.28), r.uniform(.6, .9))
                if int(d) % 90 == 40:
                    x, y = p.x + nx * 7.5, p.y + ny * 7.5
                    if free.buffer(-1.2).contains(Point(x, y)):
                        put("ST_simit" if r.random() < .75 else "ST_kiosk", x, y, H(x, y), math.atan2(-ny, -nx) - math.pi / 2)
                d += 2.0


# ------------------------------------------------------------------------------------------------------------ traffic / walkers
def export_network(w, g):
    """Driving lanes (with successor links) and pedestrian polylines, engine cm."""
    node_xy, lanes = {}, []
    sig = [(x, y) for _, t, x, y in g.nodes if t.get("highway") == "traffic_signals"]
    sigt = STRtree([Point(p) for p in sig]) if sig else None
    ends = {}
    zone = w.play.buffer(320)

    def height(x, y):
        z = w.bridge.z(x, y)
        return z if z is not None else float(g.H(x, y))
    # split ways at shared nodes
    roads = [(x[0], x[1], x[2], [(round(px, 2), round(py, 2)) for px, py, *_ in x[2].coords], *x[4:]) for x in w.roads]
    use = {}
    for x in roads:
        for nd in set(x[3]):
            use[nd] = use.get(nd, 0) + 1
    segs = []
    for wid, t, l, nds, n, one, rev, wd in roads:
        if not l.intersects(zone) or t.get("access") in ("no", "private") or t["highway"] == "service":
            continue
        c = list(l.coords)
        if len(nds) != len(c):
            continue
        s = 0
        for k in range(1, len(c)):
            if k == len(c) - 1 or use.get(nds[k], 0) > 1:
                pts = c[s:k + 1]
                mid = LineString(pts).interpolate(.5, normalized=True)
                over = not g.land.contains(mid)
                if not over or w.bridge_poly.buffer(4).contains(mid):
                    segs.append((t, pts, nds[s], nds[k], n, one, rev, wd))
                s = k
    for t, pts, a, b, n, one, rev, wd in segs:
        if rev:
            pts, a, b = pts[::-1], b, a
        line = LineString(pts)
        if line.length < 1.5:
            continue
        lw = (wd - .5) / n if n > 1 else 0
        spec = []
        if one:
            for k in range(n):
                spec.append((pts, a, b, (k - (n - 1) / 2) * -lw, k))
        elif n == 1:
            spec = [(pts, a, b, 0, 0), ]
            if t["highway"] != "living_street":
                spec.append((pts[::-1], b, a, 0, 0))
        else:
            h = max(1, n // 2)
            for k in range(h):
                o = -(k + .5) * lw
                spec.append((pts, a, b, o, h - 1 - k))
                spec.append((pts[::-1], b, a, o, h - 1 - k))
        for p, u, v, off, li in spec:
            P = np.array(p)[:, :2]
            tt = np.gradient(P, axis=0) if len(P) > 2 else np.repeat((P[1] - P[0])[None], 2, 0)
            tt /= np.maximum(np.linalg.norm(tt, axis=1, keepdims=True), 1e-9)
            Q = P + np.column_stack([-tt[:, 1], tt[:, 0]]) * off
            L = LineString(Q)
            trim = min(3.0, L.length * .25)
            L = shapely.ops.substring(L, trim, L.length - trim)
            L = shapely.segmentize(L, 8.0)
            Q = np.array(L.coords)
            stop = False
            if sigt is not None:
                stop = len(sigt.query(Point(Q[-1]).buffer(11))) > 0
            lanes.append({"p": [[round(x * 100), round(-y * 100), round(height(x, y) * 100)] for x, y in Q], "a": u, "b": v,
                          "v": SPEED.get(t["highway"].replace("_link", ""), 30), "s": bool(stop), "i": li, "w": round(wd, 1)})
            ends.setdefault(u, []).append(len(lanes) - 1)
    for L in lanes:
        d0 = np.subtract(L["p"][-1][:2], L["p"][-2][:2]).astype(float)
        d0 /= max(np.linalg.norm(d0), 1e-6)
        nx = []
        for k in ends.get(L["b"], []):
            q = lanes[k]["p"]
            d1 = np.subtract(q[1][:2], q[0][:2]).astype(float)
            d1 /= max(np.linalg.norm(d1), 1e-6)
            if d0 @ d1 > -.45 and np.hypot(*np.subtract(q[0][:2], L["p"][-1][:2])) < 3500:
                nx.append(k)
        L["n"] = nx
    for L in lanes:
        del L["a"], L["b"]
    # walkers
    walks = []
    R = unary_union([x[2].buffer(x[7] / 2) for x in w.roads if x[2].intersects(zone)])
    bz = unary_union([w.buildings[k][2] for k in w.bt.query(zone)])
    block = unary_union([R, bz.buffer(.35)])
    shapely.prepare(block)

    def add(line, width, kind, hf):
        for q in getattr(line, "geoms", [line]):
            if q.geom_type == "LineString" and q.length > 5:
                c = np.array(shapely.segmentize(q, 6.0).coords)[:, :2]
                walks.append({"p": [[round(x * 100), round(-y * 100), round(hf(x, y) * 100)] for x, y in c], "w": round(width, 2), "k": kind})
    hz = lambda x, y: float(g.H(x, y)) + CURB
    for _, t, l, _, n, one, rev, wd in w.roads:
        if l.intersects(w.play) and t.get("bridge") != "yes" and l.length > 8:
            for s in ("left", "right"):
                o = l.parallel_offset(wd / 2 + .85, s)
                if not o.is_empty:
                    add(o.intersection(w.play).difference(block), .35, 0, hz)
    for _, t, l, wd in w.foot:
        if l.intersects(w.play) and not l.intersects(w.bridge_poly):
            add(l.intersection(w.play).intersection(g.land.buffer(-1.2)).difference(block), max(.3, wd / 2 - .8), 1, hz)
    # quay promenade line, 5 m from the edge
    inner = g.land.buffer(-3.2).boundary.intersection(w.play)
    add(inner.difference(block), 1.0, 2, hz)
    inner = g.land.buffer(-7.0).boundary.intersection(w.play)
    add(inner.difference(block), 1.4, 2, hz)
    for ln in w.bridge.sidewalks():
        add(ln, 1.0, 3, lambda x, y: w.bridge.zc(x, y) + .15)
    return lanes, walks, [[round(x * 100), round(-y * 100)] for x, y in sig]


def tile_safe(job):
    try:
        return tile(job)
    except Exception:
        import traceback
        print("TILE FAILED", job, traceback.format_exc()[-900:], flush=True)
        return None


def main():
    t0 = time.time()
    import pickle
    g = geodata.load()
    w = World(g)
    (OUT / "meshes").mkdir(parents=True, exist_ok=True)
    (OUT / "inst").mkdir(exist_ok=True)
    for f in list((OUT / "meshes").glob("*")) + list((OUT / "inst").glob("*")):
        f.unlink()
    with open(OUT / "world.pkl", "wb") as f:
        pickle.dump(w, f)
    det = sum(w.play.contains(b[2].centroid) for b in w.buildings)
    print(f"world {time.time() - t0:.1f}s: {len(w.buildings)} buildings ({det} detailed), {len(w.roads)} roads, {len(w.foot)} footways, {len(w.steps)} stairs", flush=True)
    import trees
    for n, m in {**build_kit(), **trees.build()}.items():
        m.write(OUT / "meshes" / f"Kit_{n}.ilcm")
    hero = landmarks.build_all(g, w)
    meta = {"hero": hero}
    jobs = [(i, j) for i in range(int(g.x0 // TILE), int(g.x1 // TILE) + 1) for j in range(int(g.y0 // TILE), int(g.y1 // TILE) + 1)]
    cx, cy = 200, -100
    jobs.sort(key=lambda q: abs(q[0] * TILE - cx) + abs(q[1] * TILE - cy))
    if "--near" in sys.argv:
        jobs = [q for q in jobs if w.play.intersects(box(q[0] * TILE, q[1] * TILE, (q[0] + 1) * TILE, (q[1] + 1) * TILE))]
    with mp.Pool(16, initializer=init) as pool:
        res = [x for x in pool.imap_unordered(tile_safe, jobs) if x]
    total = {}
    for _, _, a, b, c, _ in res:
        for k, v in c.items():
            total[k] = total.get(k, 0) + v
    meta["tiles"] = sorted([{"name": n, "near": bool(nr), "bldg": ok} for n, nr, _, _, _, ok in res], key=lambda q: q["name"])
    lanes, walks, sig = export_network(w, g)
    meta.update(landmarks.gameplay_points(g, w))
    (OUT / "network.json").write_text(json.dumps({"lanes": lanes, "walks": walks, "signals": sig}))
    (OUT / "city.json").write_text(json.dumps(meta, indent=1))
    print(f"tiles {len(res)}, ground tris {sum(x[2] for x in res) / 1e6:.2f} M, building tris {sum(x[3] for x in res) / 1e6:.2f} M")
    print("instances", sum(total.values()), dict(sorted(total.items(), key=lambda q: -q[1])))
    print(f"lanes {len(lanes)}, walk lines {len(walks)}, signals {len(sig)}; {time.time() - t0:.1f}s")


if __name__ == "__main__":
    import city
    city.main()
