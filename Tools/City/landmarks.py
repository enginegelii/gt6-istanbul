"""Hero landmarks: Galata Tower, Galata Bridge, Ottoman mosques, Hagia Sophia, Maiden's Tower, clock tower, distant skyline.

Procedural architectural approximations built from published overall dimensions + OSM footprints. Not scans.
"""
import math

import numpy as np
import shapely
from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import unary_union

import geodata
from geodata import OUT, SEABED
from kernel import Mesh
from kit import arch_strip, glass, railing

STONE = (.84, .80, .71, 0)
CREAM = (.88, .85, .77, 0)
LEAD = (.55, .60, .66, 0)
GOLD = (.95, .74, .30, 0)
DARK = (.10, .10, .11, 0)
QIBLA = math.radians(151.6)

# lat, lon, central dome diameter, dome top height, half domes, minaret height, minaret layout, colour
MOSQUES = {
    "Suleymaniye": (41.01620, 28.96400, 26.5, 53.0, 2, (76, 56), "court4", STONE),
    "Sultanahmet": (41.00540, 28.97680, 23.5, 43.0, 4, (64, 64), "six", (.80, .79, .76, 0)),
    "YeniCami": (41.01690, 28.97170, 17.5, 36.0, 4, (52, 52), "front2", STONE),
    "RustemPasa": (41.01765, 28.96870, 15.2, 22.8, 4, (34, 34), "one", STONE),
    "KilicAliPasa": (41.02640, 28.98093, 12.7, 25.0, 2, (38, 38), "one", STONE),
    "Nusretiye": (41.02740, 28.98310, 7.5, 33.0, 0, (46, 46), "front2", CREAM),
    "Mihrimah": (41.02680, 29.01595, 11.0, 24.2, 3, (38, 38), "front2", STONE),
    "YeniValide": (41.02478, 29.01500, 10.5, 25.0, 0, (40, 40), "front2", STONE),
    "MollaCelebi": (41.03213, 28.99054, 11.8, 20.0, 0, (30, 30), "one", STONE),
    "Beyazit": (41.01035, 28.96510, 16.8, 36.0, 2, (44, 44), "front2", STONE),
    "Nuruosmaniye": (41.01030, 28.97060, 25.0, 43.5, 0, (52, 52), "front2", (.78, .77, .74, 0)),
    "SemsiPasa": (41.02594, 29.01136, 8.2, 14.0, 0, (22, 22), "one", STONE),
}


def rect_of(poly):
    c = np.array(poly.minimum_rotated_rectangle.exterior.coords)[:4]
    a, b = c[1] - c[0], c[2] - c[1]
    ctr = c.mean(0)
    la, lb = np.linalg.norm(a), np.linalg.norm(b)
    return ctr, (a / la, la), (b / lb, lb)


def find_poly(g, lat, lon, pred=lambda t: "building" in t):
    p = Point(*g.enu(lat, lon))
    best = None
    for i, t, q in g.polys:
        if pred(t) and (q.contains(p) or q.distance(p) < 4 or Polygon(q.exterior).contains(p)):
            if best is None or q.area > best[1].area:
                best = (i, q)
    return best


def landmark_footprints(g):
    ids, polys = set(), []
    g.lm = {}
    for n, v in MOSQUES.items():
        f = find_poly(g, v[0], v[1])
        if f:
            ids.add(f[0])
            polys.append(Polygon(f[1].exterior))
            g.lm[n] = polys[-1]
    for n, la, lo in (("Ayasofya", 41.00850, 28.98000), ("GalataKulesi", 41.02563, 28.97421), ("SaatKulesi", 41.02671, 28.98288), ("KizKulesi", 41.02111, 29.00406)):
        f = find_poly(g, la, lo, (lambda t: t.get("place") == "islet") if n == "KizKulesi" else (lambda t: "building" in t))
        if f:
            ids.add(f[0])
            polys.append(Polygon(f[1].exterior))
            g.lm[n] = polys[-1]
    # minarets mapped as towers would collide with the generated ones
    for i, t, q in g.polys:
        if t.get("tower:type") == "minaret":
            ids.add(i)
    return ids, unary_union(polys)


class BridgeProfile:
    def __init__(self, poly, g):
        self.poly = poly
        c, (a, la), (b, lb) = rect_of(poly)
        if la < lb:
            a, la, b, lb = b, lb, a, la
        if a[1] < 0:
            a = -a
        self.u, self.L, self.W = a, la, lb
        self.v = np.array([-a[1], a[0]])
        self.c0 = c - a * la / 2  # Eminonu end (south)
        shapely.prepare(self.poly)
        self.hit = poly.buffer(1.5)
        shapely.prepare(self.hit)

    def zs(self, s):
        e = np.minimum(np.asarray(s, float), self.L - np.asarray(s, float))
        t = np.clip(e / 75.0, 0, 1)
        return 1.62 + 6.0 * (t * t * (3 - 2 * t))

    def z(self, x, y):
        if not self.hit.contains(Point(x, y)):
            return None
        return float(self.zs(np.clip((np.array([x, y]) - self.c0) @ self.u, 0, self.L)))

    def zc(self, x, y):
        return float(self.zs(np.clip((np.array([x, y]) - self.c0) @ self.u, 0, self.L)))

    def P(self, s, o, z=0.0):
        p = self.c0 + self.u * s + self.v * o
        return np.array([p[0], p[1], z])

    def sidewalks(self):
        o = self.W / 2 - 2.4
        return [LineString([self.P(s, k * o)[:2] for s in np.arange(0, self.L + 1, 8)]) for k in (-1, 1)]


# ---------------------------------------------------------------------------------------------------------------- parts
def finial(m, c, h=2.2):
    m.lathe([(.10, 0), (.07, h * .15), (.28 * h / 2, h * .25), (.07, h * .36), (.18 * h / 2, h * .45), (.05, h * .54), (.10 * h / 2, h * .6), (.03, h * .68)], 10, "gold", GOLD, c)
    a = np.linspace(-.6 * math.pi / 1, .6 * math.pi / 1 + math.pi * .0, 13) - math.pi / 2
    r = h * .14
    m.tube([(c[0] + r * math.cos(t), c[1], c[2] + h * .82 + r * math.sin(t)) for t in a], .035 * h / 2, 6, "gold", GOLD)


def dome(m, c, r, rise, seg=64, mat="lead", col=LEAD, a0=0.0, a1=2 * math.pi, ribs=32):
    n = 12
    R = (r * r + rise * rise) / (2 * rise)
    t1 = math.asin(min(1, r / R)) if rise <= r else math.pi - math.asin(min(1, r / R))
    ang = np.linspace(t1, 0, n)
    prof = [(R * math.sin(t), rise - R + R * math.cos(t)) for t in ang]
    prof[-1] = (0.0, rise)
    m.lathe(prof, seg, mat, col, c, a0, a1, rib=(ribs, .006))


def arch_window(m, w, h, frame_col=STONE, mat="glass_window", pt=.0):
    """Local piece: wall plane at y=0, +y outward, origin bottom centre; proud surround + dark glazing."""
    hs = h - w / 2
    m.quad((w / 2, .03, 0), (-w / 2, .03, 0), (-w / 2, .03, hs), (w / 2, .03, hs), mat, (1, 1, 1, 0), uv=[(0, 0), (1, 0), (1, .8), (0, .8)])
    a = np.linspace(0, math.pi, 9)
    x, z = w / 2 * np.cos(a), hs + w / 2 * np.sin(a)
    m.add(np.column_stack([np.append(x, 0), np.full(10, .03), np.append(z, hs)]), np.repeat([[0, 1, 0]], 10, 0),
          np.column_stack([.5 - np.append(x, 0) / w, .8 + (np.append(z, hs) - hs) / h]), [(9, i, i + 1) for i in range(8)], mat, (1, 1, 1, 0))
    # triangles above must face +y: (centre, a_i, a_i+1) seen from +y is clockwise, so flip
    T = m.T[-1]
    m.T[-1] = T[:, ::-1]
    arch_strip(m, w, hs, w * .16, .12, "ashlar", frame_col, seg=8)
    for s in (-1, 1):
        a_, b_ = sorted((s * w / 2, s * w * .66))
        m.box(a_, 0, 0, b_, .12, hs, "ashlar", frame_col, "s")
    m.box(-w * .72, 0, -.18, w * .72, .18, 0, "ashlar", frame_col, "s")


def ring_windows(m, c, r, z, n, w, h, col, a0=0.0, a1=2 * math.pi):
    win = Mesh()
    arch_window(win, w, h, col)
    full = abs(a1 - a0 - 2 * math.pi) < 1e-3
    for i in range(n):
        t = a0 + (a1 - a0) * ((i + .5) / n)
        m.merge(win, yaw=t - math.pi / 2, at=(c[0] + r * math.cos(t), c[1] + r * math.sin(t), z))
    return full


def wall_windows(m, a, b, z, n, w, h, col, skip=()):
    """Windows along the wall a->b (outside on the right-hand side)."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    d = (b - a) / np.linalg.norm(b - a)
    nx, ny = d[1], -d[0]
    win = Mesh()
    arch_window(win, w, h, col)
    for i in range(n):
        if i in skip:
            continue
        p = a + (b - a) * (i + .5) / n
        m.merge(win, yaw=math.atan2(ny, nx) - math.pi / 2, at=(p[0], p[1], z))


def minaret(m, c, h, r, col, balconies=2):
    x, y, z = c
    m.merge(_sq(r * 1.7, 0, h * .17, col), at=c)
    m.lathe([(r * 1.7 * 1.15, h * .17), (r * 1.05, h * .23)], 12, "ashlar", col, c, smooth=False)
    top = h * .80
    m.lathe([(r * 1.0, h * .23), (r * .88, top)], 16, "ashlar", col, c, smooth=False)
    for k in range(balconies):
        zb = h * (.76 - .15 * k)
        m.lathe([(r * .92, zb - r * 1.7), (r * 1.15, zb - r * 1.1), (r * 1.35, zb - r * .6), (r * 1.75, zb - .1), (r * 1.85, zb), (r * 1.85, zb + .15)], 16, "ashlar", col, c, smooth=False)
        m.disc((x, y, z + zb + .15), r * 1.85, 16, "ashlar", col)
        m.lathe([(r * 1.80, zb + .15), (r * 1.80, zb + 1.2)], 16, "ashlar", col, c, smooth=False)
        m.lathe([(r * 1.68, zb + 1.2), (r * 1.68, zb + .15)], 16, "ashlar", col, c, smooth=False)
        m.lathe([(r * 1.68, zb + 1.2), (r * 1.84, zb + 1.2)][::-1], 16, "ashlar", col, c, smooth=False)
    m.lathe([(r * .88, top), (r * 1.02, top + .1), (r * 1.02, top + .5), (r * .98, top + .5), (r * .5, h * .90), (.06, h * .975)], 16, "lead", LEAD, c, smooth=False)
    finial(m, (x, y, z + h * .97), h * .035 + .8)


def _sq(s, z0, z1, col, mat="ashlar"):
    m = Mesh()
    m.prism([(-s, -s), (s, -s), (s, s), (-s, s)], z0, z1, mat, col, top=mat)
    return m


def mosque(name, poly, g, D, H, half, mh, layout, col):
    c, (u, a), (v, b) = rect_of(poly)
    q = np.array([math.sin(QIBLA), math.cos(QIBLA)])
    if abs(u @ q) < abs(v @ q):
        u, a, v, b = v, b, u, a
    if u @ q < 0:
        u = -u
    v = np.array([-u[1], u[0]])
    hall = min(a, b) if a > b * 1.3 else a
    hall = min(hall, max(D * 2.35, b))
    court = a - hall if a - hall > D * .7 else 0
    yaw = math.atan2(u[1], u[0])
    cx = c + u * (a / 2 - hall / 2)
    z = min(float(g.H(*(c + u * s * a / 2 + v * t * b / 2))) for s in (-1, 1) for t in (-1, 1))
    zt = max(float(g.H(*(c + u * s * a / 2 + v * t * b / 2))) for s in (-1, 1) for t in (-1, 1)) + .3
    m = Mesh()  # local: +x = qibla, origin = hall centre at floor level
    hx, hy = hall / 2, b / 2
    h1 = H * .37
    m.prism([(-hx - court, -hy), (hx, -hy), (hx, hy), (-hx - court, hy)], z - zt - 1, .0, "blocks", (.8, .78, .74, 0), top="granite", top_color=(.86, .84, .8, 0))
    m.prism([(-hx, -hy), (hx, -hy), (hx, hy), (-hx, hy)], 0, h1, "ashlar", col, top="lead", top_color=LEAD)
    R = D / 2
    for (p, q_) in (((-hx, -hy), (hx, -hy)), ((hx, -hy), (hx, hy)), ((hx, hy), (-hx, hy))):
        ln = math.dist(p, q_)
        n = max(3, int(ln / 5.2))
        wall_windows(m, p, q_, h1 * .10, n, 1.5, h1 * .30, col)
        wall_windows(m, p, q_, h1 * .52, n, 1.35, h1 * .30, col)
    for zz, o in ((h1 * .46, .18), (h1 - .55, .3), (h1 - .25, .5)):
        s = [(-hx - o, -hy - o), (hx + o, -hy - o), (hx + o, hy + o), (-hx - o, hy + o)]
        m.prism(s, zz, zz + .27, "ashlar", col, top="ashlar", bottom=True)
    # lateral buttresses
    for sy in (-1, 1):
        for x in np.linspace(-hx * .82, hx * .82, 5):
            y0, y1 = sorted((sy * hy, sy * (hy + 1.2)))
            m.box(x - .9, y0, 0, x + .9, y1, h1 * .92, "ashlar", col)
    # second tier carrying the great arches
    s2 = R * 1.17
    h2 = H * .60
    m.prism([(-s2, -s2), (s2, -s2), (s2, s2), (-s2, s2)], h1 - .1, h2, "ashlar", col, top="lead", top_color=LEAD)
    dirs = {0: [], 2: [0, 2], 3: [0, 1, 3], 4: [0, 1, 2, 3]}[half]
    for k in range(4):
        t = k * math.pi / 2
        dx, dy = math.cos(t), math.sin(t)
        if k in dirs:  # half dome with windowed drum
            cc = (dx * s2, dy * s2, H * .455)
            m.lathe([(R * .95, h1 - H * .455), (R * .95, 0)], 32, "ashlar", col, cc, t - math.pi / 2, t + math.pi / 2)
            ring_windows(m, cc, R * .95, -.02 * H + cc[2] - H * .045, 9, R * .13, H * .05, col, t - math.pi / 2, t + math.pi / 2)
            m.lathe([(R * .95, -.05), (R * 1.0, 0), (R * 1.0, .3), (R * .95, .3)], 32, "ashlar", col, cc, t - math.pi / 2, t + math.pi / 2)
            dome(m, (cc[0], cc[1], cc[2] + .3), R * .95, H * .145, 32, a0=t - math.pi / 2, a1=t + math.pi / 2, ribs=36)
            for e in (-1, 1):  # exedra domes
                tt = t + e * .78
                ec = (cc[0] + math.cos(tt) * R * .72, cc[1] + math.sin(tt) * R * .72, h1)
                m.lathe([(R * .40, 0), (R * .40, H * .035)], 24, "ashlar", col, ec)
                dome(m, (ec[0], ec[1], ec[2] + H * .035), R * .40, R * .22, 24, ribs=16)
        else:  # tympanum: great arch with tiers of windows
            fr = Mesh()
            arch_strip(fr, R * 1.75, H * .02, R * .16, .7, "ashlar", col, rise=R * .62, seg=18)
            m.merge(fr, yaw=t - math.pi / 2, at=(dx * s2, dy * s2, h1))
            px, py = -dy, dx
            for lvl, nn in ((0.01, 7), (.085, 5), (.155, 3)):
                p = np.array([dx * s2 - px * R * .11 * nn, dy * s2 - py * R * .11 * nn])
                q_ = np.array([dx * s2 + px * R * .11 * nn, dy * s2 + py * R * .11 * nn])
                wall_windows(m, p, q_, h1 + H * lvl + .3, nn, R * .11, H * .055, col)
    # weight towers
    for sx in (-1, 1):
        for sy in (-1, 1):
            cc = (sx * s2 * 1.02, sy * s2 * 1.02, h1)
            r = R * .17
            m.lathe([(r, 0), (r * .96, H * .30), (r * 1.15, H * .305), (r * 1.15, H * .315)], 8, "ashlar", col, cc, smooth=False)
            dome(m, (cc[0], cc[1], h1 + H * .315), r * 1.1, r * 1.05, 16, ribs=8)
            finial(m, (cc[0], cc[1], h1 + H * .315 + r), 1.3)
            cc = (sx * (hx - b * .13), sy * (hy - b * .13), h1)  # corner domes
            r = b * .105
            m.lathe([(r, 0), (r, H * .045), (r * 1.06, H * .047), (r * 1.06, H * .055)], 24, "ashlar", col, cc)
            ring_windows(m, cc, r, h1 + H * .008, 8, r * .22, H * .03, col)
            dome(m, (cc[0], cc[1], h1 + H * .055), r, r * .62, 32, ribs=16)
            finial(m, (cc[0], cc[1], h1 + H * .055 + r * .6), 1.4)
    # drum + main dome
    nwin = 28 if D > 20 else 20
    dz = H * .72
    m.lathe([(R * 1.05, h2 - .2), (R * 1.05, dz - .5), (R * 1.10, dz - .4), (R * 1.10, dz)], 64, "ashlar", col)
    ring_windows(m, (0, 0, 0), R * 1.05, h2 + H * .012, nwin, R * .10, H * .075, col)
    for i in range(nwin):
        t = 2 * math.pi * i / nwin
        k = Mesh()
        k.box(-.35, 0, 0, .35, R * .09, H * .105, "ashlar", col, "s")
        m.merge(k, yaw=t - math.pi / 2, at=(R * 1.04 * math.cos(t), R * 1.04 * math.sin(t), h2))
    m.disc((0, 0, dz), R * 1.10, 64, "lead", LEAD)
    dome(m, (0, 0, dz), R * 1.02, H - dz, 96, ribs=48)
    finial(m, (0, 0, H - .1), 3.6 if D > 15 else 2.4)
    # portico + courtyard
    pr = b / 14 if court else b / 10
    nn = 7 if court else 5
    cw = Mesh()

    def arcade(x0, y0, x1, y1, n, hgt, depth, inward):
        p, q_ = np.array([x0, y0]), np.array([x1, y1])
        dd = (q_ - p) / n
        ln = np.linalg.norm(dd)
        di = dd / ln
        yw = math.atan2(inward[1], inward[0]) - math.pi / 2
        pc = Mesh()
        w_ = ln - .7
        arch_strip(pc, w_, hgt - w_ * .55, ln * .5 - w_ / 2 + .02, .0, "ashlar", col, rise=w_ * .5, seg=12)
        a_ = np.linspace(0, math.pi, 13)
        xx, zz = w_ / 2 * np.cos(a_), hgt - w_ * .55 + w_ * .5 * np.sin(a_)
        for y_, flip in ((.0, 0), (-.5, 1)):
            for i in range(12):
                Q = [(xx[i], y_, zz[i]), (xx[i + 1], y_, zz[i + 1]), (xx[i + 1], y_, hgt + 1.0), (xx[i], y_, hgt + 1.0)]
                pc.quad(*(Q[::-1] if flip else Q), "ashlar", col)
            for s in (-1, 1):
                Q = [(s * w_ / 2, y_, hgt - w_ * .55), (s * ln / 2, y_, hgt - w_ * .55), (s * ln / 2, y_, hgt + 1), (s * w_ / 2, y_, hgt + 1)]
                if (s < 0) == bool(flip):
                    Q = Q[::-1]
                pc.quad(*Q, "ashlar", col)
        for i in range(n):
            mid = p + dd * (i + .5)
            cw.merge(pc, yaw=yw, at=(mid[0], mid[1], 0))
            e = mid - np.array(inward) * depth / 2
            cw.lathe([(ln * .40, hgt + 1.0), (ln * .40, hgt + 1.4)], 20, "ashlar", col, (e[0], e[1], 0))
            dome(cw, (e[0], e[1], hgt + 1.4), ln * .40, ln * .24, 24, ribs=12)
        for i in range(n + 1):
            pp = p + dd * i - np.array(inward) * .25
            cw.lathe([(.42, 0), (.42, .3), (.30, .4), (.27, hgt - w_ * .55 - .7), (.45, hgt - w_ * .55 - .1), (.45, hgt - w_ * .55)], 14, "marble", (.85, .84, .82, 0), (pp[0], pp[1], 0))
        lo, hi = np.minimum(p, q_), np.maximum(p, q_)
        bk = -np.array(inward) * depth
        r0, r1 = np.minimum(lo, lo + bk), np.maximum(hi, hi + bk)
        cw.box(r0[0], r0[1], hgt + .9, r1[0], r1[1], hgt + 1.0, "lead", LEAD)
    hgt = h1 * .62
    dep = min(court * .28, 7.0) if court else pr * 1.8
    arcade(-hx - dep, -hy + .5, -hx - dep, hy - .5, nn, hgt, dep, (-1, 0))
    if court:
        X = -hx - court
        arcade(X + dep, hy - dep, X + dep, -hy + dep, 5, hgt * .85, dep, (1, 0))
        nl = max(3, int((court - 2 * dep) / (b / 7)))
        arcade(X + dep, -hy + dep, -hx - dep, -hy + dep, nl, hgt * .85, dep, (0, 1))
        arcade(-hx - dep, hy - dep, X + dep, hy - dep, nl, hgt * .85, dep, (0, -1))
        hw = hgt * .85 + 1.3
        for p, q_ in (((-hx, hy), (X, hy)), ((X, hy), (X, -hy)), ((X, -hy), (-hx, -hy))):
            d_ = (np.array(q_) - p) / math.dist(p, q_)
            nrm = np.array([d_[1], -d_[0]])
            gate = p[0] == X and q_[0] == X
            L_ = math.dist(p, q_)
            segs = [(0, L_)] if not gate else [(0, L_ / 2 - 2.2), (L_ / 2 + 2.2, L_)]
            for s0, s1 in segs:
                A, B = np.array(p) + d_ * s0, np.array(p) + d_ * s1
                cw.quad((*A, 0), (*B, 0), (*B, hw), (*A, hw), "ashlar", col)
                A2, B2 = A - nrm * .8, B - nrm * .8
                cw.quad((*B2, 0), (*A2, 0), (*A2, hw), (*B2, hw), "ashlar", col)
                cw.quad((*A, hw), (*B, hw), (*B2, hw), (*A2, hw), "lead", LEAD)
                k = max(2, int((s1 - s0) / 5))
                wall_windows(cw, A, B, 1.2, k, 1.3, 2.6, col)
            if gate:
                M = np.array(p) + d_ * L_ / 2
                gm = Mesh()
                gm.box(-4, -1.2, 0, -2.0, 1.2, hw + 3.4, "ashlar", col)
                gm.box(2.0, -1.2, 0, 4, 1.2, hw + 3.4, "ashlar", col)
                gm.box(-2.0, -1.2, 5.2, 2.0, 1.2, hw + 3.4, "ashlar", col)
                gm.box(-4.3, -1.5, hw + 3.4, 4.3, 1.5, hw + 3.8, "ashlar", col)
                cw.merge(gm, yaw=math.atan2(nrm[1], nrm[0]) - math.pi / 2, at=(M[0], M[1], 0))
        fx = X + court / 2
        cw.lathe([(3.0, 0), (3.0, 1.2), (2.7, 1.3)], 6, "marble", (.88, .87, .84, 0), (fx, 0, 0), smooth=False)
        cw.lathe([(3.4, 3.8), (3.4, 4.2)], 6, "marble", (.88, .87, .84, 0), (fx, 0, 0), smooth=False)
        dome(cw, (fx, 0, 4.2), 3.3, 1.6, 24, ribs=12)
        for i in range(6):
            t = i * math.pi / 3
            cw.lathe([(.16, 1.2), (.14, 3.8)], 8, "marble", (.88, .87, .84, 0), (fx + 2.9 * math.cos(t), 2.9 * math.sin(t), 0))
    m.merge(cw)
    r = max(1.0, min(2.6, mh[0] * .034))
    M = []
    X = -hx - court
    if layout == "court4":
        M = [(-hx, -hy, mh[0], 3), (-hx, hy, mh[0], 3), (X, -hy, mh[1], 2), (X, hy, mh[1], 2)]
    elif layout == "six":
        M = [(hx, -hy, mh[0], 3), (hx, hy, mh[0], 3), (-hx, -hy, mh[0], 3), (-hx, hy, mh[0], 3), (X, -hy, mh[0] * .82, 2), (X, hy, mh[0] * .82, 2)]
    elif layout == "front2":
        M = [(-hx, -hy, mh[0], 2 if D < 16 else 3), (-hx, hy, mh[0], 2 if D < 16 else 3)]
    else:
        M = [(-hx, -hy, mh[0], 1)]
    for x, y, h_, nb in M:
        minaret(m, (x + math.copysign(.6, x), y + math.copysign(r * 1.1, y), 0), h_, r, col, nb)
    return m, yaw, (cx[0], cx[1], zt)


def hagia_sophia(poly, g):
    """Main volume ~ 78 x 72 m, dome 31.2 m wide, top 55.6 m; ochre-rose render, massive buttresses, four minarets."""
    col = (.80, .60, .49, 0)
    pale = (.78, .72, .64, 0)
    m = Mesh()
    az = math.radians(123.5)
    u = np.array([math.sin(az), math.cos(az)])
    c = np.array(poly.centroid.coords[0])
    z = float(g.H(*c))
    hx, hy, h1 = 39.0, 35.5, 24.0
    m.prism([(-hx, -hy), (hx, -hy), (hx, hy), (-hx, hy)], -4, h1 * .62, "plaster_old", col, top="lead", top_color=LEAD)
    m.prism([(-hx + 4, -hy + 8), (hx - 6, -hy + 8), (hx - 6, hy - 8), (-hx + 4, hy - 8)], h1 * .6, h1, "plaster_old", col, top="lead", top_color=LEAD)
    for p, q in (((-hx, -hy), (hx, -hy)), ((hx, -hy), (hx, hy)), ((hx, hy), (-hx, hy)), ((-hx, hy), (-hx, -hy))):
        n = 12
        wall_windows(m, p, q, 2.0, n, 1.8, 3.8, pale)
        wall_windows(m, p, q, 8.6, n, 1.8, 4.2, pale)
        for zz in (7.4, h1 * .62 - .5):
            pass
    R = 15.6
    for zz, o in ((7.3, .25), (h1 * .62 - .45, .5)):
        m.prism([(-hx - o, -hy - o), (hx + o, -hy - o), (hx + o, hy + o), (-hx - o, hy + o)], zz, zz + .4, "ashlar", pale, top="ashlar", bottom=True)
    s = R * 1.16
    m.prism([(-s, -s), (s, -s), (s, s), (-s, s)], h1 - .5, 40.5, "plaster_old", col, top="lead", top_color=LEAD)
    for k, half in ((0, 1), (1, 0), (2, 1), (3, 0)):
        t = k * math.pi / 2
        dx, dy = math.cos(t), math.sin(t)
        if half:
            cc = (dx * s, dy * s, 28.5)
            m.lathe([(R, -5), (R, 1.0), (R * 1.03, 1.1), (R * 1.03, 1.6)], 32, "plaster_old", col, cc, t - math.pi / 2, t + math.pi / 2)
            ring_windows(m, cc, R, 25.4, 7, 1.7, 3.2, pale, t - 1.3, t + 1.3)
            dome(m, (cc[0], cc[1], 30.1), R, 9.2, 32, a0=t - math.pi / 2, a1=t + math.pi / 2, ribs=36)
            for e in (-1, 1):
                ec = (cc[0] + math.cos(t + e * .9) * R * .80, cc[1] + math.sin(t + e * .9) * R * .80, 18.0)
                m.lathe([(R * .46, 0), (R * .46, 5.5)], 24, "plaster_old", col, ec)
                dome(m, (ec[0], ec[1], 23.5), R * .46, 4.0, 24, ribs=16)
        else:
            fr = Mesh()
            arch_strip(fr, R * 1.86, 1.0, 1.8, .9, "plaster_old", col, rise=R * .82, seg=20)
            m.merge(fr, yaw=t - math.pi / 2, at=(dx * s, dy * s, h1))
            for lvl, nn, w in ((1.2, 7, 1.7), (6.4, 5, 2.0)):
                px, py = -dy, dx
                p = (dx * s - px * nn * 1.75, dy * s - py * nn * 1.75)
                q = (dx * s + px * nn * 1.75, dy * s + py * nn * 1.75)
                wall_windows(m, p, q, h1 + lvl, nn, w, 3.8, pale)
            for e in (-1, 1):  # the huge tower buttresses
                xb = e * R * .83
                y0, y1 = sorted((dy * (s - 1), dy * (hy + 5.0)))
                m.box(xb - 3.4, y0, -3, xb + 3.4, y1, 34.0, "plaster_old", col)
                m.quad((xb - 3.4, y0 if dy > 0 else y1, 38.5), (xb - 3.4, y1 if dy > 0 else y0, 34), (xb + 3.4, y1 if dy > 0 else y0, 34), (xb + 3.4, y0 if dy > 0 else y1, 38.5), "lead", LEAD) if dy < 0 else \
                    m.quad((xb - 3.4, y0, 38.5), (xb + 3.4, y0, 38.5), (xb + 3.4, y1, 34), (xb - 3.4, y1, 34), "lead", LEAD)
                m.box(xb - 3.4, y0 + (0 if dy > 0 else y1 - y0 - 6), 33.9, xb + 3.4, y0 + (6 if dy > 0 else y1 - y0), 37.5, "plaster_old", col)
    m.lathe([(R * 1.10, 40.0), (R * 1.10, 45.6), (R * 1.14, 45.7), (R * 1.14, 46.1)], 80, "plaster_old", col)
    ring_windows(m, (0, 0, 0), R * 1.10, 41.0, 40, 1.35, 4.0, pale)
    for i in range(40):
        t = 2 * math.pi * i / 40
        k = Mesh()
        k.box(-.45, 0, 0, .45, 1.6, 5.4, "plaster_old", col, "s")
        m.merge(k, yaw=t - math.pi / 2, at=(R * 1.09 * math.cos(t), R * 1.09 * math.sin(t), 40.3))
    m.disc((0, 0, 46.1), R * 1.14, 80, "lead", LEAD)
    dome(m, (0, 0, 46.1), R * 1.03, 9.7, 120, ribs=40)
    finial(m, (0, 0, 55.6), 4.2)
    # narthex + minarets
    m.prism([(-hx - 12, -hy + 5), (-hx, -hy + 5), (-hx, hy - 5), (-hx - 12, hy - 5)], -4, 13.5, "plaster_old", col, top="lead", top_color=LEAD)
    wall_windows(m, (-hx - 12, hy - 5), (-hx - 12, -hy + 5), 6.5, 9, 1.9, 4.0, pale)
    minaret(m, (hx + 4, hy + 4, -1), 58, 2.4, (.74, .47, .38, 0), 1)
    minaret(m, (hx + 4, -hy - 4, -1), 60, 2.3, pale, 1)
    minaret(m, (-hx - 10, hy + 4, -1), 60, 3.0, pale, 1)
    minaret(m, (-hx - 10, -hy - 4, -1), 60, 3.0, pale, 1)
    return m, math.atan2(u[1], u[0]), (c[0], c[1], z + .3)


def galata_tower(g):
    """62.6 m to the roof tip (66.9 m with finial), outer diameter 16.45 m."""
    m = Mesh()
    p = g.lm["GalataKulesi"].centroid
    z = float(g.H(p.x, p.y)) + .1
    R = 8.23
    col = (.86, .82, .74, 0)
    m.lathe([(R + .55, -4), (R + .5, 1.4), (R + .1, 1.7)], 96, "blocks", (.85, .82, .76, 0))
    m.lathe([(R + .1, 1.7), (R - .15, 20), (R - .3, 37.6)], 96, "rubble", col)
    for zz, o in ((13.2, .12), (25.6, .12), (37.4, .35)):
        m.lathe([(R - .2, zz - .3), (R + o, zz - .1), (R + o, zz + .25), (R - .2, zz + .4)], 96, "ashlar", (.80, .76, .68, 0), smooth=False)
    # narrow windows on the shaft, spiral like the stair
    for i, zz in enumerate((6.5, 9.5, 16.0, 19.0, 22.0, 28.5, 31.5, 34.2)):
        w = Mesh()
        arch_window(w, .85, 1.9, (.72, .68, .60, 0))
        for k in range(4 if i % 2 else 3):
            t = i * .7 + k * 2 * math.pi / (4 if i % 2 else 3)
            m.merge(w, yaw=t - math.pi / 2, at=((R - .12 - .006 * zz) * math.cos(t), (R - .12 - .006 * zz) * math.sin(t), zz))
    # arcaded storey
    m.lathe([(R - .1, 37.8), (R - .1, 44.6)], 96, "rubble", (.88, .84, .76, 0))
    ring_windows(m, (0, 0, 0), R - .1, 39.0, 14, 1.75, 4.6, (.78, .74, .66, 0))
    # gallery: corbels, floor, iron railing
    for i in range(42):
        t = 2 * math.pi * i / 42
        k = Mesh()
        k.box(-.17, 0, -.9, .17, .55, 0, "ashlar", (.78, .74, .66, 0), "s")
        k.box(-.17, 0, -.45, .17, 1.15, 0, "ashlar", (.78, .74, .66, 0), "s")
        m.merge(k, yaw=t - math.pi / 2, at=((R - .12) * math.cos(t), (R - .12) * math.sin(t), 45.4))
    RG = R + 1.25
    m.lathe([(R - .2, 45.4), (RG, 45.4), (RG + .08, 45.45), (RG + .08, 45.7), (RG, 45.75)], 96, "ashlar", (.80, .76, .68, 0), smooth=False)
    m.disc((0, 0, 45.75), RG, 96, "granite", (.8, .78, .74, 0))
    for h in (.35, .75, 1.15):
        a = np.linspace(0, 2 * math.pi, 97)
        m.tube([((RG - .1) * math.cos(t), (RG - .1) * math.sin(t), 45.75 + h) for t in a], .03 if h > 1 else .018, 6, "metal", DARK)
    for i in range(168):
        t = 2 * math.pi * i / 168
        x, y = (RG - .1) * math.cos(t), (RG - .1) * math.sin(t)
        r_ = .03 if i % 12 == 0 else .010
        m.box(x - r_, y - r_, 45.75, x + r_, y + r_, 46.9, "metal", DARK, "tb")
    # upper drum + conical roof
    r2 = R - 1.25
    m.lathe([(r2, 45.7), (r2, 50.6)], 96, "rubble", (.90, .86, .78, 0))
    ring_windows(m, (0, 0, 0), r2, 46.0, 14, 1.35, 3.6, (.80, .76, .68, 0))
    m.lathe([(r2, 50.2), (r2 + .55, 50.5), (r2 + .55, 50.8), (r2 + .75, 50.9), (r2 + .75, 51.1)], 96, "ashlar", (.82, .78, .70, 0), smooth=False)
    m.lathe([(r2 + .85, 51.0), (r2 + .55, 51.6), (r2 * .52, 57.2), (r2 * .20, 60.9), (.18, 62.6)], 96, "lead", (.42, .47, .52, 0), rib=(48, .012))
    m.lathe([(r2 + .75, 51.05), (r2 + .85, 51.0)], 96, "lead", (.42, .47, .52, 0))
    finial(m, (0, 0, 62.4), 4.5)
    # entrance stair and portal towards the south-east
    t = math.radians(-50)
    k = Mesh()
    k.box(-1.7, .0, 0, -1.1, .9, 5.2, "ashlar", (.88, .85, .78, 0))
    k.box(1.1, .0, 0, 1.7, .9, 5.2, "ashlar", (.88, .85, .78, 0))
    k.box(-1.7, .0, 4.2, 1.7, .9, 5.5, "ashlar", (.88, .85, .78, 0))
    k.box(-1.1, .1, 1.6, 1.1, .2, 4.2, "paint", (.25, .16, .11, 0))
    k.box(-1.9, 0, 5.5, 1.9, 1.05, 5.75, "marble", (.9, .9, .88, 0))
    for i in range(9):
        k.box(-1.9, .9, 0, 1.9, .9 + (9 - i) * .32, (i + 1) * .177, "marble", (.85, .84, .81, 0))
    m.merge(k, yaw=t - math.pi / 2, at=((R + .3) * math.cos(t), (R + .3) * math.sin(t), 0))
    return m, 0.0, (p.x, p.y, z)


def maidens_tower(g):
    isl = g.lm["KizKulesi"]
    c, (u, a), (v, b) = rect_of(isl)
    # smallest building polygon = tower fort
    fp = [q for i, t, q in g.polys if "building" in t and q.within(isl.buffer(2)) and q.area < isl.area * .8]
    m = Mesh()
    ring = np.array(Polygon(isl.exterior).buffer(1.5).simplify(.4).exterior.coords)[:-1]
    ring = ring if Polygon(ring).exterior.is_ccw else ring[::-1]
    ring = ring - c
    m.prism(ring, SEABED, 1.9, "blocks", (.75, .73, .68, 0), top="granite", top_color=(.86, .84, .8, 0))
    big = max(fp, key=lambda q: q.area) if fp else Point(*c).buffer(9)
    c2, (u2, a2), (v2, b2) = rect_of(big)
    yaw = math.atan2(u2[1], u2[0])
    o = c2 - c
    k = Mesh()
    hx, hy = max(9.0, min(a2 / 2, 13)), max(6.0, min(b2 / 2, 8.5))
    CR = (.90, .87, .80, 0)
    k.prism([(-hx, -hy), (hx, -hy), (hx, hy), (-hx, hy)], 0, 7.2, "rubble", CR, top="flatroof", top_color=(.8, .78, .74, 0))
    for p, q, n in (((-hx, -hy), (hx, -hy), 7), ((hx, -hy), (hx, hy), 4), ((hx, hy), (-hx, hy), 7), ((-hx, hy), (-hx, -hy), 4)):
        wall_windows(k, p, q, 2.6, n, 1.25, 2.6, CR)
        d = (np.array(q) - p) / math.dist(p, q)
        nn = int(math.dist(p, q) / 1.5)
        for i in range(nn):  # merlons
            pp = np.array(p) + d * (i + .5) * math.dist(p, q) / nn
            k.cbox(pp[0] * .985, pp[1] * .975, 7.65, .85 if d[0] else .5, .85 if d[1] else .5, .9, "ashlar", CR)
    s = 3.9
    tx = -hx * .35
    T = Mesh()
    T.prism([(-s, -s), (s, -s), (s, s), (-s, s)], 7.1, 16.2, "ashlar", CR, top="granite")
    for p, q in (((-s, -s), (s, -s)), ((s, -s), (s, s)), ((s, s), (-s, s)), ((-s, s), (-s, -s))):
        wall_windows(T, p, q, 8.3, 2, 1.1, 2.5, CR)
        wall_windows(T, p, q, 12.4, 2, 1.1, 2.5, CR)
    for zz, w in ((11.6, .25), (15.9, 1.15)):
        q = s + w
        T.prism([(-q, -q), (q, -q), (q, q), (-q, q)], zz, zz + .35, "ashlar", CR, top="granite", bottom=True)
    q = s + 1.05
    for p0, p1, yw in ((-q, q, 0), (-q, q, math.pi / 2), (-q, q, math.pi), (-q, q, -math.pi / 2)):
        rl = Mesh()
        railing(rl, p0, p1, q, h=1.0, step=.16, col=(.85, .85, .83, 0))
        T.merge(rl, yaw=yw, at=(0, 0, 16.25))
    T.lathe([(2.9, 16.2), (2.9, 20.4), (3.3, 20.6), (3.3, 20.8)], 8, "ashlar", CR, smooth=False)
    ring_windows(T, (0, 0, 0), 2.72, 17.0, 8, 1.0, 2.6, CR)
    T.lathe([(3.4, 20.8), (3.1, 21.8), (1.5, 23.2), (.9, 24.2), (.9, 24.8), (.25, 26.2), (.05, 27.0)], 32, "lead", LEAD)
    T.tube([(0, 0, 26.8), (0, 0, 32)], .06, 8, "metal", (.9, .9, .9, 0))
    n = 16
    x = np.linspace(.08, 3.3, n)
    y = .18 * np.sin(x * 2.4)
    for i in range(n - 1):
        A, B, C_, D_ = (x[i], y[i], 29.6), (x[i + 1], y[i + 1], 29.6), (x[i + 1], y[i + 1], 31.8), (x[i], y[i], 31.8)
        uu = (i / (n - 1), (i + 1) / (n - 1))
        T.quad(A, B, C_, D_, "flag", (1, 1, 1, 0), uv=[(uu[0], 0), (uu[1], 0), (uu[1], 1), (uu[0], 1)])
        T.quad(B, A, D_, C_, "flag", (1, 1, 1, 0), uv=[(uu[1], 0), (uu[0], 0), (uu[0], 1), (uu[1], 1)])
    k.merge(T, at=(tx, 0, 0))
    m.merge(k, yaw=yaw, at=(o[0], o[1], 1.9))
    m.box(-2.2, -a / 2 - 9, 1.2, 2.2, -a / 2 + 3, 1.5, "planks", (.9, .75, .6, 0))
    for y in (-a / 2 - 8.5, -a / 2 - 4):
        for x_ in (-2, 2):
            m.lathe([(.18, SEABED), (.18, 1.9), (0, 2.0)], 8, "planks", (.7, .6, .5, 0), (x_, y, 0))
    return m, 0.0, (c[0], c[1], 0.0)


def clock_tower(g):
    m = Mesh()
    p = g.lm["SaatKulesi"].centroid
    z = float(g.H(p.x, p.y)) + .14
    col = (.90, .88, .82, 0)
    zz = 0
    for s, h in ((2.6, 4.6), (2.2, 4.4), (1.85, 3.6), (1.5, 2.6)):
        m.prism([(-s, -s), (s, -s), (s, s), (-s, s)], zz, zz + h, "ashlar", col, top="ashlar")
        o = s + .35
        m.prism([(-o, -o), (o, -o), (o, o), (-o, o)], zz + h - .35, zz + h, "ashlar", col, top="ashlar", bottom=True)
        for p0, p1 in (((-s, -s), (s, -s)), ((s, -s), (s, s)), ((s, s), (-s, s)), ((-s, s), (-s, -s))):
            wall_windows(m, p0, p1, zz + h * .22, 1, s * .55, h * .55, col)
        zz += h
    for t in range(4):
        k = Mesh()
        k.lathe([(.75, 0), (0, .05)], 24, "paint", (.95, .95, .92, 0))
        V, N = k.V[0], k.N[0]
        k.V[0], k.N[0] = np.column_stack([V[:, 0], V[:, 2], -V[:, 1]]), np.column_stack([N[:, 0], N[:, 2], -N[:, 1]])
        k.box(-.03, .06, 0, .03, .08, .6, "paint", DARK)
        k.box(0, .06, -.03, .42, .08, .03, "paint", DARK)
        m.merge(k, yaw=t * math.pi / 2, at=(1.5 * math.cos(t * math.pi / 2 + math.pi / 2), 1.5 * math.sin(t * math.pi / 2 + math.pi / 2), zz - 1.4))
    dome(m, (0, 0, zz), 1.4, 1.1, 24, ribs=12)
    finial(m, (0, 0, zz + 1.0), 1.6)
    return m, .6, (p.x, p.y, z)


def galata_bridge(br, inst):
    m = Mesh()
    S = np.arange(0, br.L + .01, 4.0)
    S[-1] = br.L
    Z = br.zs(S)
    W = br.W / 2
    P = br.P

    def band(o0, o1, dz, mat, col, s0=0.0, s1=None, z=None, down=False, uvx=0):
        s1 = br.L if s1 is None else s1
        s = S[(S >= s0 - .01) & (S <= s1 + .01)]
        zz = (br.zs(s) + dz) if z is None else np.full(len(s), z)
        A = np.array([P(a, o0, b) for a, b in zip(s, zz)])
        B = np.array([P(a, o1, b) for a, b in zip(s, zz)])
        Q = np.stack([A[:-1], A[1:], B[1:], B[:-1]], 1)  # u forward, v left => CCW from above when o1 > o0
        U = np.stack([np.stack([s[:-1], 0 * s[1:] + o0], 1), np.stack([s[1:], 0 * s[1:] + o0], 1), np.stack([s[1:], 0 * s[1:] + o1], 1), np.stack([s[:-1], 0 * s[1:] + o1], 1)], 1)
        if down:
            Q, U = Q[:, ::-1], U[:, ::-1]
        m.quads(Q, U, mat, col)

    def side(o, z0f, z1f, mat, col, left, s0=0.0, s1=None):
        s1 = br.L if s1 is None else s1
        s = S[(S >= s0 - .01) & (S <= s1 + .01)]
        lo, hi = z0f(s), z1f(s)
        A = np.array([P(a, o, b) for a, b in zip(s, lo)])
        B = np.array([P(a, o, b) for a, b in zip(s, hi)])
        Q = np.stack([A[1:], A[:-1], B[:-1], B[1:]], 1) if left else np.stack([A[:-1], A[1:], B[1:], B[:-1]], 1)
        U = np.stack([np.stack([s[1:], lo[1:]], 1), np.stack([s[:-1], lo[:-1]], 1), np.stack([s[:-1], hi[:-1]], 1), np.stack([s[1:], hi[1:]], 1)], 1) if left else \
            np.stack([np.stack([s[:-1], lo[:-1]], 1), np.stack([s[1:], lo[1:]], 1), np.stack([s[1:], hi[1:]], 1), np.stack([s[:-1], hi[:-1]], 1)], 1)
        m.quads(Q, U, mat, col)
    sw = 4.6
    band(-W + sw, W - sw, 0, "asphalt", (.95, .95, .95, 0))
    band(-3.6, 3.6, .02, "concrete", (.70, .69, .67, 0))
    for o in (-2.45, -1.0, 1.0, 2.45):
        band(o - .035, o + .035, .035, "metal", (.6, .6, .62, 0))
    for sg in (-1, 1):
        a, b = sorted((sg * W, sg * (W - sw)))
        band(a, b, .15, "paving", (.95, .92, .88, 0))
        side(sg * (W - sw), lambda s: br.zs(s), lambda s: br.zs(s) + .15, "granite", (.8, .8, .8, 0), left=sg < 0)
        side(sg * W, lambda s: np.maximum(br.zs(s) - 1.35, 1.0), lambda s: br.zs(s) + .2, "paint", (.60, .64, .67, 0), left=sg > 0)
        for o in (sg * 3.7, sg * (W - sw - .25)):
            band(o - .06, o + .06, .013, "roadpaint", (.9, .9, .88, 0))
        for lane in (1, 2):
            o = sg * (3.7 + lane * (W - sw - 3.9) / 3)
            for s0 in np.arange(2, br.L - 4, 8):
                q0, q1 = P(s0, o - .07, br.zs(s0) + .013), P(s0 + 2.5, o - .07, br.zs(s0 + 2.5) + .013)
                q2, q3 = P(s0 + 2.5, o + .07, br.zs(s0 + 2.5) + .013), P(s0, o + .07, br.zs(s0) + .013)
                m.quad(q0, q1, q2, q3, "roadpaint", (.9, .9, .88, 0))
    yaw = math.atan2(br.u[1], br.u[0])
    # railings
    rl = Mesh()
    railing(rl, -2.0, 2.0, 0, h=1.05, step=.13, col=(.30, .42, .46, 0))
    rl.box(-.06, -.06, 0, .06, .06, 1.2, "metal", (.30, .42, .46, 0))
    for sg in (-1, 1):
        for s in np.arange(2, br.L, 4.0):
            p = P(s, sg * (W - .15), br.zs(s) + .15)
            sl = (br.zs(s + 2) - br.zs(s - 2)) / 4
            r_ = Mesh()
            r_.merge(rl)
            r_.V = [np.column_stack([v[:, 0], v[:, 1], v[:, 2] + v[:, 0] * sl]) for v in r_.V]
            m.merge(r_, yaw=yaw, at=p)
        for s in np.arange(12, br.L - 8, 24.0):
            p = P(s, sg * (W - sw + .5), br.zs(s) + .15)
            inst.setdefault("ST_lamp", []).append((*p, yaw, 1.15, 1.15, 1.15, 1, 1, 1, .5))
        rng = np.random.default_rng(9)
        for s in np.arange(60, br.L - 60, 2.3):
            if rng.random() < .75:
                p = P(s, sg * (W - .45), br.zs(s) + .15)
                inst.setdefault("ST_fishrod", []).append((*p, yaw + (0 if sg > 0 else math.pi) + rng.uniform(-.12, .12), 1, 1, 1, 1, 1, 1, .5))
    for s in np.arange(30, br.L - 20, 36.0):
        for o, yw in ((3.55, yaw - math.pi / 2),):
            p = P(s, 0, br.zs(s) + .02)
            inst.setdefault("ST_catenary", []).append((*p, yaw + math.pi / 2, 1, 1, 1, 1, 1, 1, .5))
            inst.setdefault("ST_catenary", []).append((*p, yaw - math.pi / 2, 1, 1, 1, 1, 1, 1, .5))
    # underside, lower restaurant level, piers
    mid = br.L / 2
    band(-W, W, -1.3, "concrete_dirty", (.7, .7, .7, 0), 52, br.L - 52, down=True)
    signs = 0
    for s0, s1 in ((64, mid - 42), (mid + 42, br.L - 64)):
        band(-W - 1.2, W + 1.2, 0, "planks", (.85, .72, .6, 0), s0, s1, z=2.35)
        band(-W - 1.2, W + 1.2, 0, "concrete_dirty", (.6, .6, .6, 0), s0, s1, z=1.2, down=True)
        for sg in (-1, 1):
            side(sg * (W + 1.2), lambda s: np.full(len(s), 1.2), lambda s: np.full(len(s), 2.35), "paint", (.52, .57, .60, 0), left=sg > 0, s0=s0, s1=s1)
            for s in np.arange(s0 + 2, s1 - 1, 4.0):
                shop = Mesh()
                glass(shop, 3.6, 2.5, 0, .1, "glass_shop")
                shop.box(-2, -.1, 0, -1.8, .15, 3.0, "paint", (.16, .28, .34, 0))
                shop.box(-2, -.1, 2.6, 2, .2, 3.3, "paint", (.16, .28, .34, 0))
                if signs % 3 == 0:
                    shop.quad((1.5, .21, 2.68), (-1.5, .21, 2.68), (-1.5, .21, 3.22), (1.5, .21, 3.22), "sign", (1, 1, 1, 0), uv=[(0, 0), (1, 0), (1, 1), (0, 1)])
                signs += 1
                yw = yaw + (0 if sg > 0 else math.pi)
                p = P(s, sg * (W - 5.2), 2.35)
                m.merge(shop, yaw=yw, at=p)
                r2 = Mesh()
                r2.merge(rl)
                m.merge(r2, yaw=yaw, at=P(s, sg * (W + 1.1), 2.35))
                if s % 8 < 4:
                    inst.setdefault("ST_table", []).append((*P(s, sg * (W - 2.2), 2.35), yaw + math.pi / 2, 1, 1, 1, 1, 1, 1, .5))
        for s in np.arange(s0 + 6, s1, 24.0):
            for o in (-W + 4, -5, 5, W - 4):
                m.lathe([(1.0, SEABED), (1.0, 1.25)], 16, "concrete_dirty", (.6, .62, .6, 0), P(s, o, 0))
            for o in (-W + 7, W - 7):
                m.lathe([(.35, 2.3), (.35, 6.4)], 12, "paint", (.6, .64, .67, 0), P(s, o, 0))
        for se, d in ((s0, -1), (s1, 1)):
            A, B = P(se, -W + 5, 1.2), P(se, W - 5, 1.2)
            up = np.array([0, 0, 5.2])
            q = (B, A, A + up, B + up) if d < 0 else (A, B, B + up, A + up)
            m.quad(*q, "concrete", (.75, .75, .73, 0))
    # bascule span: four control towers and fenders
    for s in (mid - 41, mid + 41):
        for o in (-W - 2.6, W + 2.6):
            c = P(s, o, 0)
            t = Mesh()
            t.lathe([(3.1, SEABED), (3.1, 3.0), (2.5, 3.2)], 24, "concrete", (.72, .72, .70, 0))
            t.lathe([(2.3, 3.2), (2.3, 13.2), (2.9, 13.6), (2.9, 14.0)], 24, "granite", (.84, .82, .78, 0))
            t.lathe([(2.55, 14.0), (2.55, 16.6)], 24, "glass_shop", (1, 1, 1, 0))
            t.lathe([(3.1, 16.6), (3.1, 16.9), (1.2, 18.4), (0, 18.8)], 24, "lead", LEAD)
            m.merge(t, at=c)
    return m


def simple_bridge(a, b, width, zmid, deck_col, zend=3.0):
    m = Mesh()
    a, b = np.array(a, float), np.array(b, float)
    L = np.linalg.norm(b - a)
    u = (b - a) / L
    v = np.array([-u[1], u[0]])
    n = 40
    s = np.linspace(0, L, n + 1)
    e = np.clip(np.minimum(s, L - s) / (L * .3), 0, 1)
    z = zend + (zmid - zend) * e * e * (3 - 2 * e)
    A = np.array([[*(a + u * x - v * width / 2), y] for x, y in zip(s, z)])
    B = np.array([[*(a + u * x + v * width / 2), y] for x, y in zip(s, z)])
    dn = np.array([0, 0, -1.4])
    for Q, mt, c in ((np.stack([A[:-1], A[1:], B[1:], B[:-1]], 1), "asphalt", (.9, .9, .9, 0)), (np.stack([B[:-1], B[1:], A[1:], A[:-1]], 1) + dn, "concrete_dirty", (.6, .6, .6, 0)),
                     (np.stack([A[:-1] + dn, A[1:] + dn, A[1:], A[:-1]], 1), "paint", deck_col), (np.stack([B[1:] + dn, B[:-1] + dn, B[:-1], B[1:]], 1), "paint", deck_col)):
        m.quads(Q, Q[..., :2] * .3, mt, c)
    for i in range(3, n - 2, 4):
        for o in (-width * .3, width * .3):
            p = a + u * s[i] + v * o
            m.lathe([(1.1, SEABED), (1.1, z[i] - 1.4)], 12, "concrete_dirty", (.7, .7, .7, 0), (*p, 0))
    return m, a, u, v, L


def metro_bridge(g):
    """Golden Horn metro bridge: two pylons with cable fans."""
    a, b = g.enu(41.0204, 28.9640), g.enu(41.0248, 28.9693)
    m, a, u, v, L = simple_bridge(a, b, 11, 14.0, (.82, .84, .85, 0), 6.0)
    for t in (.40, .62):
        p = a + u * L * t
        m.lathe([(2.0, SEABED), (1.6, 14), (.9, 48), (.3, 62)], 16, "paint", (.90, .91, .92, 0), (*p, 0))
        for k in range(1, 10):
            for sg in (-1, 1):
                q = p + u * sg * (8 + k * 8.5)
                m.tube([(*p, 26 + k * 3.4), (*q, 14.2)], .09, 5, "paint", (.9, .9, .92, 0))
    return m


def bosphorus_bridge(g):
    """15 July Martyrs (Bosphorus) Bridge silhouette: 1074 m main span, 165 m towers, 64 m clearance."""
    c = np.array(g.enu(41.04525, 29.03435))
    az = math.radians(128)
    u = np.array([math.sin(az), math.cos(az)])
    v = np.array([-u[1], u[0]])
    m = Mesh()
    col = (.72, .74, .76, 0)
    h = 1074 / 2
    n = 40
    s = np.linspace(-h - 245, h + 245, n + 1)
    z = 64 + 6 * (1 - (s / (h + 245)) ** 2)
    for o0, o1, dz, flip, mat in ((-16.7, 16.7, 0, 0, "asphalt"), (-16.7, 16.7, -3, 1, "paint")):
        A = np.array([[*(c + u * x + v * o0), y + dz] for x, y in zip(s, z)])
        B = np.array([[*(c + u * x + v * o1), y + dz] for x, y in zip(s, z)])
        Q = np.stack([A[:-1], A[1:], B[1:], B[:-1]], 1)
        m.quads(Q[:, ::-1] if flip else Q, Q[..., :2] * .1, mat, col)
    for sg in (-1, 1):
        A = np.array([[*(c + u * x + v * sg * 16.7), y] for x, y in zip(s, z)])
        d = np.array([0, 0, -3.0])
        Q = np.stack([A[:-1] + d, A[1:] + d, A[1:], A[:-1]], 1)
        m.quads(Q if sg < 0 else Q[:, [1, 0, 3, 2]], Q[..., :2] * .1, "paint", col)
        x = np.linspace(-h, h, 61)
        zc = 72 + (165 - 72) * (x / h) ** 2
        m.tube([(*(c + u * a + v * sg * 14), b) for a, b in zip(x, zc)], .45, 6, "paint", col)
        for e in (-1, 1):
            m.tube([(*(c + u * e * h + v * sg * 14), 165), (*(c + u * e * (h + 245) + v * sg * 14), 66)], .45, 6, "paint", col)
            p = c + u * e * h + v * sg * 14
            m.merge(_pyl(165, 3.4, col), yaw=math.atan2(u[1], u[0]), at=(*p, 0))
        for a, b in zip(x[1:-1:1], zc[1:-1:1]):
            m.tube([(*(c + u * a + v * sg * 14), b), (*(c + u * a + v * sg * 14), 70)], .12, 4, "paint", col)
    for e in (-1, 1):
        for zz in (58, 112, 160):
            p = c + u * e * h
            k = Mesh()
            k.box(-1.8, -14, zz, 1.8, 14, zz + 5, "paint", col)
            m.merge(k, yaw=math.atan2(u[1], u[0]), at=(*p, 0))
    return m


def _pyl(h, s, col):
    m = Mesh()
    m.prism([(-s, -s * .8), (s, -s * .8), (s, s * .8), (-s, s * .8)], -8, h, "paint", col, top="paint")
    return m


def backdrop(g):
    """Terrain + building massing outside the detailed map, from the same DEM, so the horizon is Istanbul too."""
    from geotiff_reader import GeoTiff
    raw = geodata.GIS / "data" / "raw"
    t1, t2 = GeoTiff(raw / "Copernicus_DSM_COG_10_N41_00_E028_00_DEM.tif"), GeoTiff(raw / "Copernicus_DSM_COG_10_N41_00_E029_00_DEM.tif")
    la0, la1, lo0, lo1 = 40.975, 41.100, 28.900, 29.115
    r0, r1, c0, _ = t1.window_for_bbox(la0 if la0 > 41 else 41.0005, lo0, la1, 28.9999)
    A = t1.read_window(r0, r1, c0, 3600)
    R0, R1, _, C1 = t2.window_for_bbox(41.0005, 29.0001, la1, lo1)
    B = t2.read_window(R0, R1, 0, C1)
    n = min(len(A), len(B))
    D = np.concatenate([A[:n], B[:n]], 1)
    from scipy import ndimage
    wet = ndimage.binary_opening(D < .8, iterations=1)
    lon = t1.lon0 + (np.arange(D.shape[1]) + c0 + .5) * t1.dlon
    lat = t1.lat0 - (np.arange(n) + r0 + .5) * t1.dlat
    low = ndimage.gaussian_filter(ndimage.grey_erosion(D, size=(5, 5)), 1.5)
    k = 3
    X0, Y0 = g.enu(lat[0], lon[0])
    xs = np.array([g.enu(lat[n // 2], o)[0] for o in lon])
    ys = np.array([g.enu(a, lon[len(lon) // 2])[1] for a in lat])
    m, bm = Mesh(), Mesh()
    H = np.where(wet, -14, np.maximum(low, 1.0))
    gx, gy, Z = xs[::k], ys[::k], H[::k, ::k]
    inner = box(g.x0 + 25, g.y0 + 25, g.x1 - 25, g.y1 - 25)
    NX, NY = len(gx), len(gy)
    XX, YY = np.meshgrid(gx, gy)
    ins = (XX > g.x0 - 40) & (XX < g.x1 + 40) & (YY > g.y0 - 40) & (YY < g.y1 + 40)
    Z2 = np.where(ins, -18, Z - 1.0)
    dzx, dzy = np.gradient(Z2, axis=1) / np.gradient(XX, axis=1), np.gradient(Z2, axis=0) / np.gradient(YY, axis=0)
    N = np.stack([-dzx, -dzy, np.ones_like(Z2)], -1)
    N /= np.linalg.norm(N, axis=-1, keepdims=True)
    I = np.arange(NX * NY).reshape(NY, NX)
    a, b, c, d = I[1:, :-1].ravel(), I[1:, 1:].ravel(), I[:-1, 1:].ravel(), I[:-1, :-1].ravel()
    T = np.concatenate([np.stack([a, b, c], 1), np.stack([a, c, d], 1)])
    keep = ~(ins.ravel()[T].all(1)) & ~(Z2.ravel()[T] < -13).all(1)
    m.add(np.stack([XX, YY, Z2], -1).reshape(-1, 3), N.reshape(-1, 3), np.stack([XX, YY], -1).reshape(-1, 2), T[keep], "grass", (.55, .60, .45, 0))
    rng = np.random.default_rng(77)
    cnt = 0
    P, U, C, RP = [], [], [], []
    rough = ndimage.generic_filter(D[::2, ::2], np.std, size=3).repeat(2, 0).repeat(2, 1)[:n, :D.shape[1]]
    for i in range(1, n - 1):
        for j in range(1, D.shape[1] - 1):
            x, y = xs[j], ys[i]
            if wet[i, j] or wet[i - 1:i + 2, j - 1:j + 2].any() or g.x0 - 5 < x < g.x1 + 5 and g.y0 - 5 < y < g.y1 + 5:
                continue
            far = math.hypot(x - 600, y)
            if rough[i, j] < 1.6 or rng.random() < min(.55, .08 + far / 16000):
                continue
            for _ in range(2 if far < 4500 else 1):
                w, dp = rng.uniform(5, 9), rng.uniform(5, 9)
                if far >= 4500:
                    w, dp = w * 1.4, dp * 1.4
                fl = int(np.clip((D[i, j] - low[i, j]) / 3.1 + rng.uniform(0, 3), 3, 26 if D[i, j] - low[i, j] > 35 else 10))
                yw = rng.uniform(0, 1.57)
                ca, sa = math.cos(yw), math.sin(yw)
                cx, cy = x + rng.uniform(-13, 13), y + rng.uniform(-13, 13)
                z = low[i, j] - 2
                r_ = np.array([(-w, -dp), (w, -dp), (w, dp), (-w, dp)]) @ np.array([[ca, sa], [-sa, ca]]) + [cx, cy]
                top = z + 2 + fl * 3.1
                col = np.array([(.86, .82, .74), (.80, .72, .62), (.88, .87, .84), (.74, .62, .54), (.78, .78, .76)][rng.integers(5)])
                for e in range(4):
                    p, q = r_[e], r_[(e + 1) % 4]
                    nb = max(2, round(math.dist(p, q) / 3.4))
                    P.append(((*p, z), (*q, z), (*q, top), (*p, top)))
                    U.append(((0, -.6), (nb, -.6), (nb, fl), (0, fl)))
                    C.append((*col, .5))
                RP.append((*[(*p, top) for p in r_], col))
                cnt += 1
    bm.quads(np.array(P), np.array(U), "farfacade", np.array(C))
    rq = np.array([x[:4] for x in RP])
    red = rng.random(len(rq)) < .6
    bm.quads(rq[red], rq[red][..., :2], "rooftile", (.85, .8, .78, 0))
    bm.quads(rq[~red], rq[~red][..., :2], "flatroof", (.75, .73, .7, 0))
    # Camlica tower + mosque silhouettes
    x, y = g.enu(41.0277, 29.0686)
    zz = 218.0
    bm.lathe([(9, zz - 10), (7, zz + 40), (8, zz + 110), (15, zz + 150), (17, zz + 175), (9, zz + 205), (4, zz + 225), (2.2, zz + 330), (.4, zz + 369)], 24, "paint", (.86, .88, .9, 0), (x, y, 0))
    return m, bm, cnt


def build_all(g, w):
    hero = []
    ms = OUT / "meshes"

    def save(name, r):
        m, yaw, at = r
        m.write(ms / f"Hero_{name}.ilcm")
        hero.append({"name": name, "at": [round(at[0] * 100, 1), round(-at[1] * 100, 1), round(at[2] * 100, 1)], "yaw": round(-math.degrees(yaw), 3), "tris": m.tris})
    save("GalataTower", galata_tower(g))
    for n, v in MOSQUES.items():
        if n in g.lm:
            save(n, mosque(n, g.lm[n], g, *v[2:]))
    save("HagiaSophia", hagia_sophia(g.lm["Ayasofya"], g))
    save("MaidensTower", maidens_tower(g))
    save("TophaneClock", clock_tower(g))
    inst = {}
    save("GalataBridge", (galata_bridge(w.bridge, inst), 0, (0, 0, 0)))
    from kernel import write_instances
    for k, r in inst.items():
        write_instances(OUT / "inst" / f"bridge__{k}.bin", r)
    save("MetroBridge", (metro_bridge(g), 0, (0, 0, 0)))
    a, b = g.enu(41.0216, 28.9599), g.enu(41.0251, 28.9665)
    save("AtaturkBridge", (simple_bridge(a, b, 25, 7.5, (.62, .65, .66, 0), 2.2)[0], 0, (0, 0, 0)))
    save("BosphorusBridge", (bosphorus_bridge(g), 0, (0, 0, 0)))
    import pickle
    cache = OUT / "backdrop.pkl"
    if cache.exists():
        m, bm, cnt = pickle.load(open(cache, "rb"))
    else:
        m, bm, cnt = backdrop(g)
        pickle.dump((m, bm, cnt), open(cache, "wb"))
    save("BackdropLand", (m, 0, (0, 0, 0)))
    save("BackdropCity", (bm, 0, (0, 0, 0)))
    print("landmarks", [(h["name"], h["tris"]) for h in hero], "backdrop buildings", cnt, flush=True)
    return hero


def gameplay_points(g, w):
    def cm(x, y, z):
        return [round(float(x) * 100, 1), round(float(-y) * 100, 1), round(float(z) * 100, 1)]
    shore = g.land.boundary
    # start: Karakoy / Galataport promenade, walking south-west with the Bosphorus on the left
    p = shapely.ops.nearest_points(shore, Point(640, -45))[0]
    s = shore if shore.geom_type == "LineString" else min(shore.geoms, key=lambda q: q.distance(p))
    d = s.project(p)
    a, b = s.interpolate(d - 3), s.interpolate(d + 3)
    t = np.array([b.x - a.x, b.y - a.y])
    t /= np.linalg.norm(t)
    if t[0] > 0:
        t = -t
    n = np.array([-t[1], t[0]])
    if not g.land.contains(Point(p.x + n[0] * 3, p.y + n[1] * 3)):
        n = -n
    sp = np.array([p.x, p.y]) + n * 5.0
    zs = float(g.H(*sp)) + CURBZ
    out = {"spawn": {"at": cm(*sp, zs + .95), "yaw": round(-math.degrees(math.atan2(t[1], t[0])), 2)}}
    q = shapely.ops.nearest_points(shore, Point(430, -230))[0]
    d = s.project(q)
    a, b = s.interpolate(d - 2), s.interpolate(d + 2)
    tt = np.array([b.x - a.x, b.y - a.y]) / math.dist((a.x, a.y), (b.x, b.y))
    nn = np.array([-tt[1], tt[0]])
    if g.land.contains(Point(q.x + nn[0] * 2, q.y + nn[1] * 2)):
        nn = -nn
    out["boat"] = {"at": cm(q.x + nn[0] * 3.2, q.y + nn[1] * 3.2, .3), "yaw": round(-math.degrees(math.atan2(tt[1], tt[0])), 2)}
    tw = g.lm["GalataKulesi"].centroid
    zt = float(g.H(tw.x, tw.y)) + .1
    e = math.radians(-50)
    out["tower"] = {"door": cm(tw.x + 13.2 * math.cos(e), tw.y + 13.2 * math.sin(e), zt + 1.0), "deck": cm(tw.x + 8.4 * math.cos(e), tw.y + 8.4 * math.sin(e), zt + 45.75 + 1.0), "yaw": 50.0}
    b = w.bounds if hasattr(w, "bounds") else g.bounds
    out["water"] = {"min": cm(g.x0, g.y1, 0)[:2], "max": cm(g.x1, g.y0, 0)[:2], "seabed": SEABED * 100}
    kk = g.lm["KizKulesi"].centroid

    def view(name, frm, to, fov=70):
        f, o = np.array(frm, float), np.array(to, float)
        dd = o - f
        return {"name": name, "at": cm(*f), "yaw": round(-math.degrees(math.atan2(dd[1], dd[0])), 2), "pitch": round(math.degrees(math.atan2(dd[2], math.hypot(dd[0], dd[1]))), 2), "fov": fov}
    S = np.array([*sp, zs])
    T3, N3 = np.array([*t, 0]), np.array([*n, 0])
    br = w.bridge
    mb = br.P(br.L / 2, 0, br.zs(br.L / 2))
    yc = g.lm["YeniCami"].centroid
    out["views"] = [
        view("Start", S - T3 * 6 + [0, 0, 2.2], S + T3 * 60 + [0, 0, 3], 80),
        view("StartLand", S - N3 * 1.5 + [0, 0, 2.4], S + N3 * 40 + T3 * 25 + [0, 0, 6], 80),
        view("GalataSquare", (tw.x + 95, tw.y + 80, zt + 48), (tw.x, tw.y, zt + 30), 60),
        view("GalataStreet", (tw.x - 20, tw.y + 62, float(g.H(tw.x - 20, tw.y + 62)) + 2), (tw.x, tw.y, zt + 28), 80),
        view("BridgeEminonu", br.P(br.L * .72, br.W / 2 - 2, br.zs(br.L * .72) + 2.2), (yc.x, yc.y, 18), 70),
        view("BridgeSide", br.P(br.L * .45, -br.W / 2 - 60, 9), br.P(br.L * .6, 0, 6), 80),
        view("Eminonu", (yc.x + 10, yc.y + 95, 6), (yc.x, yc.y, 20), 85),
        view("SkylineFromSea", (1150, -420, 14), (-100, -1300, 40), 60),
        view("MaidensTower", (kk.x - 75, kk.y + 25, 6), (kk.x, kk.y, 12), 60),
        view("Aerial", (900, -900, 330), (150, 0, 10), 75),
        view("AerialOldCity", (900, -500, 260), (200, -1900, 20), 75),
    ]
    yaw_t = round(-math.degrees(math.atan2(t[1], t[0])), 2)
    out["cars"] = []
    for typ, paint, along, inland in (("sedan", (0.55, 0.06, 0.05), 14, 9.5), ("taxi", (0.95, 0.66, 0.02), 22, 9.5), ("suv", (0.03, 0.03, 0.035), 30, 9.5), ("hatch", (0.05, 0.12, 0.30), -10, 9.5)):
        c = np.array(sp) + t * along + n * inland
        out["cars"].append({"type": typ, "paint": paint, "at": cm(c[0], c[1], float(g.H(*c)) + CURBZ + 0.75), "yaw": yaw_t})
    # The player's motorcycle is placed by the game mode at run time (AIstanbulGameMode::EnsurePlayerMotorcycle): it needs a clear run-up.
    out["landing"] = {n: cm(*np.array(g.lm[n].centroid.coords[0]), 0) for n in g.lm}
    return out


CURBZ = 0.14
