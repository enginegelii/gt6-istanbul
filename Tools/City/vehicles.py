"""Original procedural vehicles (lofted bodies). Local frame: +x forward, y left, z up, origin on the ground under the centre.

Body materials: carpaint (colour set per vehicle at runtime), glass_clear, rubber, metal, lampglass (headlights), siglight (tail lights), paint.
"""
import json
import math

import numpy as np

from geodata import OUT
from kernel import Mesh

#        L     W     H     wheelbase r     hood  belt  trunk cowl  roof0 roof1 deck   (x positions measured from the front, metres)
SPECS = {
    "hatch": (4.02, 1.76, 1.47, 2.55, .31, .98, .98, 1.05, 1.15, 1.85, 3.35, 3.86),
    "sedan": (4.62, 1.80, 1.44, 2.72, .32, .96, .96, 1.02, 1.30, 2.05, 3.45, 4.02),
    "taxi": (4.62, 1.80, 1.44, 2.72, .32, .96, .96, 1.02, 1.30, 2.05, 3.45, 4.02),
    "suv": (4.66, 1.90, 1.70, 2.78, .37, 1.14, 1.12, 1.22, 1.25, 1.95, 4.05, 4.50),
    "van": (5.45, 2.02, 2.42, 3.40, .36, 1.22, 1.20, 2.30, .62, 1.05, 5.10, 5.40),
    "bus": (11.9, 2.55, 3.10, 5.90, .50, 1.30, 1.25, 3.00, .10, .45, 11.6, 11.85),
}


def body(kind):
    L, W, H, wb, r, hood, belt, trunk, xc, xr0, xr1, xd = SPECS[kind]
    zb = .24 if kind != "bus" else .34
    hw = W / 2
    boxy = kind in ("van", "bus")
    # stations: x (from front), top z, half-width scale, cabin?
    S = [(0.0, hood * (.74 if not boxy else .9), .84 if not boxy else .95, False), (.12, hood * .86, .93 if not boxy else .99, False), (.42, hood * .95, .99, False), (xc, belt + .03, 1.0, False),
         (xr0, H, 1.0, True)]
    pillars = {"hatch": [2.55], "sedan": [2.72], "taxi": [2.72], "suv": [2.62, 3.5], "van": [2.0, 3.2, 4.3], "bus": [1.9, 3.6, 5.3, 7.0, 8.7, 10.4]}[kind]
    for p in pillars:
        S += [(p - .05, H, 1.0, True), (p + .05, H, 1.0, True)]
    S += [(xr1, H * .992, 1.0, True), (xd, trunk, .99, False), (L - .14, trunk * .96, .95 if not boxy else .99, False), (L, trunk * (.84 if not boxy else .93), .86 if not boxy else .95, False)]
    S.sort(key=lambda s: s[0])
    arch = [L / 2 - (L - wb) / 2 * 0 - wb / 2 + L * 0, 0]  # placeholder (wheel x computed below)
    xf = (L - wb) / 2 * .92                      # front axle from the front
    xrw = xf + wb
    rows = []
    for x, top, ws, cab in S:
        w = hw * ws
        b = min(belt, top - .02)
        wr = w * (.80 if cab and not boxy else .90 if cab else .93)
        t5 = top - .06 if cab else b + (top - b) * .55
        pts = [(0, zb), (w * .92, zb), (w, zb + .15), (w, b * .72 + zb * .28), (w * .985, b), (wr, t5), (wr * .84, top), (0, top)]
        rows.append([(L / 2 - x, y, z) for y, z in pts])
    G = np.array(rows)                            # stations x 8 x 3
    # smooth normals on the grid
    N = np.zeros_like(G)
    for i in range(len(G)):
        for k in range(8):
            a = G[min(i + 1, len(G) - 1), k] - G[max(i - 1, 0), k]
            b = G[i, min(k + 1, 7)] - G[i, max(k - 1, 0)]
            n = np.cross(b, a)
            N[i, k] = n / (np.linalg.norm(n) + 1e-9)
    m = Mesh()
    WHITE = (1, 1, 1, 0)
    for i in range(len(S) - 1):
        c0, c1 = S[i][3], S[i + 1][3]
        pil = c0 and c1 and (S[i + 1][0] - S[i][0]) < .12
        for k in range(7):
            if k == 0:
                mat, col = "rubber", (.12, .12, .13, 0)
            elif k == 4:
                mat, col = ("glass_clear", WHITE) if (c0 and c1 and not pil) else ("carpaint", WHITE)
            elif k >= 5:
                mat, col = ("glass_clear", WHITE) if (c0 != c1) else ("carpaint", WHITE)
            else:
                mat, col = "carpaint", WHITE
            for sgn in (1, -1):
                P = np.array([G[i, k], G[i + 1, k], G[i + 1, k + 1], G[i, k + 1]])
                Nn = np.array([N[i, k], N[i + 1, k], N[i + 1, k + 1], N[i, k + 1]])
                if mat == "glass_clear":      # flat-shaded glass reads better
                    fn = np.cross(P[1] - P[0], P[3] - P[0])
                    Nn = np.repeat((fn / (np.linalg.norm(fn) + 1e-9))[None], 4, 0)
                if sgn < 0:
                    P, Nn = P * [1, -1, 1], Nn * [1, -1, 1]
                    P, Nn = P[::-1], Nn[::-1]
                m.add(P, Nn, [(0, 0), (1, 0), (1, 1), (0, 1)], [(0, 1, 2), (0, 2, 3)], mat, col)
    for i, d in ((0, 1), (len(S) - 1, -1)):       # end caps
        ring = [tuple(p) for p in G[i]] + [(p[0], -p[1], p[2]) for p in G[i][-2:0:-1]]
        P = np.array(ring)
        T = [(0, k, k + 1) if d > 0 else (0, k + 1, k) for k in range(1, len(P) - 1)]
        m.add(P, np.repeat([[d, 0, 0]], len(P), 0), P[:, 1:], T, "carpaint", WHITE)
    fx, rx = L / 2, -L / 2
    hz = hood * .70 if not boxy else hood * .62
    for sy in (-1, 1):
        y0, y1 = sorted((sy * hw * .50, sy * hw * .80))
        m.box(fx - .05, y0, hz - .07, fx + .03, y1, hz + .07, "lampglass", (1, .96, .86, 0), "w")
        tz = trunk * .74 if not boxy else trunk * .40
        m.box(rx - .03, y0, tz - .07, rx + .05, y1, tz + .07, "siglight", (.9, .05, .04, 0), "e")
        m.box(fx - .30, sy * hw * .86 - .02, hz - .06, fx - .10, sy * hw * .86 + .02, hz + .02, "siglight", (1, .55, .1, 0))
        # mirrors
        mx = L / 2 - xr0 + .15
        y0, y1 = sorted((sy * hw * .97, sy * (hw + .20)))
        m.box(mx - .06, y0, belt + .02, mx + .10, y1, belt + (.16 if not boxy else .36), "paint", (.08, .08, .09, 0))
        # wheel arches (dark recess) on the side
        for wx in (L / 2 - xf, L / 2 - xrw):
            a = np.linspace(0, math.pi, 13)
            P = [(wx, sy * (hw + .004), r)] + [(wx + (r + .07) * math.cos(t), sy * (hw + .004), r + (r + .07) * math.sin(t)) for t in a]
            T = [(0, k, k + 1) if sy > 0 else (0, k + 1, k) for k in range(1, 13)]
            m.add(P, np.repeat([[0, sy, 0]], len(P), 0), np.array(P)[:, [0, 2]], T, "rubber", (.05, .05, .05, 0))
    m.box(fx - .04, -hw * .82, zb, fx + .07, hw * .82, zb + .20, "rubber", (.10, .10, .11, 0))      # bumpers
    m.box(rx - .07, -hw * .82, zb, rx + .04, hw * .82, zb + .22, "rubber", (.10, .10, .11, 0))
    m.box(fx - .02, -hw * .40, hz - .16, fx + .045, hw * .40, hz - .02, "rubber", (.04, .04, .04, 0), "w")  # grille
    m.box(fx + .06, -.26, zb + .04, fx + .08, .26, zb + .16, "paint", (.92, .92, .9, 0), "w")       # plates
    m.box(rx - .08, -.26, trunk * .52, rx - .06, .26, trunk * .52 + .12, "paint", (.92, .92, .9, 0), "e")
    if kind == "taxi":
        cx = L / 2 - (xr0 + xr1) / 2
        m.box(cx - .14, -.28, H, cx + .14, .28, H + .13, "lampglass", (1, .85, .2, 0))
        for sy in (-1, 1):   # chequer band
            for k in range(14):
                if k % 2 == 0:
                    x0 = L / 2 - xr0 - .1 - k * .12
                    y0, y1 = sorted((sy * (hw + .003), sy * (hw + .006)))
                    m.box(x0 - .12, y0, belt - .16, x0, y1, belt - .10, "paint", (.05, .05, .05, 0))
    return m, {"length": L, "width": W, "height": H, "wheel_r": r, "front_axle": L / 2 - xf, "rear_axle": L / 2 - xrw, "track": W - .30,
               "seat": [L / 2 - xr0 - .55, -.36 if kind != "bus" else -.7, .62 if not boxy else 1.05]}


def wheel(r=.32, w=.21):
    t = Mesh()
    t.lathe([(r * .58, -w / 2), (r * .93, -w / 2), (r, -w * .32), (r, w * .32), (r * .93, w / 2), (r * .58, w / 2)], 20, "rubber", (.10, .10, .10, 0))
    t.lathe([(0, w * .30), (r * .5, w * .34), (r * .60, w / 2 - .005)], 20, "metal", (.75, .76, .78, 0))
    t.lathe([(r * .60, -w / 2 + .005), (r * .5, -w * .34), (0, -w * .30)], 20, "metal", (.3, .3, .32, 0))
    for k in range(5):
        a = k * 2 * math.pi / 5
        t.box(r * .14, -.03, w * .345, r * .56, .03, w * .36, "metal", (.55, .56, .58, 0))
        V, Nn = t.V[-6:], t.N[-6:]
        ca, sa = math.cos(a), math.sin(a)
        for j in range(len(t.V) - 6, len(t.V)):
            v, n = t.V[j], t.N[j]
            t.V[j] = np.column_stack([v[:, 0] * ca - v[:, 1] * sa, v[:, 0] * sa + v[:, 1] * ca, v[:, 2]])
            t.N[j] = np.column_stack([n[:, 0] * ca - n[:, 1] * sa, n[:, 0] * sa + n[:, 1] * ca, n[:, 2]])
    # lathe axis is z: turn it into the axle (y). (x, y, z) -> (x, z, -y) keeps handedness; hub face (z+) ends at +y (left side).
    t.V = [np.column_stack([v[:, 0], v[:, 2], -v[:, 1]]) for v in t.V]
    t.N = [np.column_stack([n[:, 0], n[:, 2], -n[:, 1]]) for n in t.N]
    return t


def boat():
    """Small open motorboat, 5.6 m, origin at the waterline amidships."""
    m = Mesh()
    L, B = 5.6, 2.1
    xs = np.linspace(-L / 2, L / 2, 15)
    rows = []
    for x in xs:
        t = (x + L / 2) / L
        w = B / 2 * (1 - max(0, (t - .55) / .45) ** 2.2) * (.92 + .08 * min(1, t / .15))
        w = max(w, .03)
        keel = -.42 + .30 * max(0, (t - .7) / .3) ** 2
        sheer = .62 + .22 * t ** 2
        rows.append([(x, 0, keel), (x, w * .55, keel + .12), (x, w * .96, -.05), (x, w, sheer), (x, w - .09, sheer), (x, w - .11, .12), (x, 0, .10)])
    G = np.array(rows)
    mats = ["paint", "paint", "paint", "planks", "paint", "planks"]
    cols = [(.12, .2, .3, 0), (.93, .93, .9, 0), (.93, .93, .9, 0), (.8, .62, .45, 0), (.9, .9, .88, 0), (.85, .7, .55, 0)]
    for i in range(len(xs) - 1):
        for k in range(6):
            for sg in (1, -1):
                P = np.array([G[i, k], G[i + 1, k], G[i + 1, k + 1], G[i, k + 1]]) * [1, sg, 1]
                if sg < 0:
                    P = P[::-1]
                m.quad(*P[::-1], mats[k], cols[k])
    ring = [tuple(p) for p in G[0]] + [(p[0], -p[1], p[2]) for p in G[0][-2:0:-1]]
    m.add(ring, np.repeat([[-1, 0, 0]], len(ring), 0), np.array(ring)[:, 1:], [(0, k + 1, k) for k in range(1, len(ring) - 1)], "paint", (.93, .93, .9, 0))
    m.box(.2, -.55, .1, .75, .55, 1.02, "paint", (.92, .92, .9, 0))                 # console
    m.quad((.78, -.6, 1.0), (.78, .6, 1.0), (.55, .6, 1.5), (.55, -.6, 1.5), "glass_clear", (1, 1, 1, 0))
    m.quad((.78, .6, 1.0), (.78, -.6, 1.0), (.55, -.6, 1.5), (.55, .6, 1.5), "glass_clear", (1, 1, 1, 0))
    m.lathe([(.17, 0), (.17, .03), (.02, .03)], 16, "rubber", (.1, .1, .1, 0), (.2, 0, 1.08))  # wheel (flat)
    m.box(-.75, -.7, .1, -.25, .7, .52, "planks", (.8, .62, .45, 0))              # bench
    m.box(-2.35, -.75, .1, -1.9, .75, .5, "planks", (.8, .62, .45, 0))
    m.box(-3.05, -.22, -.3, -2.78, .22, .75, "paint", (.15, .15, .17, 0))          # outboard
    m.box(-3.0, -.16, .75, -2.7, .16, 1.0, "paint", (.85, .1, .1, 0))
    for sy in (-1, 1):
        m.tube([(1.6, sy * .75, .8), (1.6, sy * .75, 1.05), (2.5, sy * .28, 1.12)], .02, 6, "metal", (.8, .8, .82, 0))
    return m


def build():
    out, meta = {}, {}
    for k in SPECS:
        m, info = body(k)
        out[f"CAR_{k}"] = m
        meta[k] = info
    out["CAR_wheel"] = wheel()
    out["BOAT_motor"] = boat()
    return out, meta


if __name__ == "__main__":
    o, meta = build()
    for n, m in o.items():
        m.write(OUT / "meshes" / f"Kit_{n}.ilcm")
        print(n, m.tris)
    json.dump(meta, open(OUT / "vehicles.json", "w"), indent=1)
