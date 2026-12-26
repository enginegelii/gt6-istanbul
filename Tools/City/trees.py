"""Original procedural trees: trunk + branches (bark) and leaf cards with outward-bent normals (material "leaves")."""
import math

import numpy as np

from kernel import Mesh


def _cards(m, rng, centres, size, tint, cc):
    V, N, UV, T, C = [], [], [], [], []
    for k, c in enumerate(centres):
        a, b = rng.normal(size=3), rng.normal(size=3)
        a /= np.linalg.norm(a)
        b -= a * (a @ b)
        b /= np.linalg.norm(b)
        s = size * rng.uniform(.75, 1.3)
        q = [c - a * s - b * s, c + a * s - b * s, c + a * s + b * s, c - a * s + b * s]
        n0 = c - cc
        n0 /= np.linalg.norm(n0) + 1e-6
        for p in q:
            n = n0 * .75 + (p - c) / s * .35 + [0, 0, .25]
            N.append(n / np.linalg.norm(n))
        V += q
        u0, v0 = rng.integers(2) * .5, rng.integers(2) * .5
        UV += [(u0, v0), (u0 + .5, v0), (u0 + .5, v0 + .5), (u0, v0 + .5)]
        T += [(4 * k, 4 * k + 1, 4 * k + 2), (4 * k, 4 * k + 2, 4 * k + 3)]
        depth = np.clip(np.linalg.norm((c - cc) / np.array([1, 1, 1.0])) / 4.0, .45, 1.0)
        t = np.array(tint) * rng.uniform(.8, 1.12) * (.55 + .45 * depth)
        C += [(*t, 1)] * 4
    m.add(np.array(V), np.array(N), np.array(UV), T, "leaves", np.array(C))


def broadleaf(seed, h, spread, trunk_r, tint, n_cards, card):
    rng = np.random.default_rng(seed)
    m = Mesh()
    bark = (.78, .74, .68, 0)
    hb = h * rng.uniform(.30, .38)
    lean = rng.uniform(-.25, .25, 2)
    m.lathe([(trunk_r * 1.55, -.3), (trunk_r * 1.15, .25), (trunk_r, 1.2), (trunk_r * .82, hb)], 12, "bark", bark)
    cc = np.array([lean[0], lean[1], hb + (h - hb) * .55])
    R = np.array([spread, spread, (h - hb) * .55])
    tips = []
    for i in range(7):
        a = i * 2 * math.pi / 7 + rng.uniform(-.3, .3)
        el = rng.uniform(.35, 1.15)
        d = np.array([math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el)])
        L = rng.uniform(.55, .85) * np.linalg.norm(R * d) * 1.05
        p0 = np.array([0, 0, hb - .3])
        p1 = p0 + d * L * .5 + [0, 0, L * .12]
        p2 = p0 + d * L
        m.tube([p0, p1, p2], trunk_r * .42, 6, "bark", bark)
        tips += [p1, p2]
        for _ in range(2):
            a2 = a + rng.uniform(-1, 1)
            e = p1 + np.array([math.cos(a2), math.sin(a2), rng.uniform(.2, .9)]) * L * .45
            m.tube([p1, e], trunk_r * .2, 5, "bark", bark)
            tips.append(e)
    pts = []
    while len(pts) < n_cards:
        v = rng.normal(size=3)
        v /= np.linalg.norm(v)
        r = rng.uniform(.55, 1.0) ** .6
        p = cc + v * R * r
        if p[2] > hb - .2:
            pts.append(p + rng.normal(0, .15, 3))
    for t in tips:
        for _ in range(3):
            pts.append(t + rng.normal(0, .5, 3))
    _cards(m, rng, pts, card, tint, cc)
    return m


def cypress(seed, h, r, tint, n_cards):
    rng = np.random.default_rng(seed)
    m = Mesh()
    m.lathe([(.22, -.3), (.16, .8), (.08, h * .8)], 8, "bark", (.6, .55, .5, 0))
    pts = []
    for _ in range(n_cards):
        t = rng.uniform(.06, 1.0)
        rr = r * math.sin(min(1.0, t * 1.9) * math.pi / 2) * (1.02 - t) ** .55 * rng.uniform(.6, 1.0) * 1.5
        a = rng.uniform(0, 6.283)
        pts.append(np.array([rr * math.cos(a), rr * math.sin(a), .5 + t * (h - .6)]))
    V = np.array(pts)
    for k in range(0, len(pts), 60):
        c = np.array([0, 0, V[k:k + 60, 2].mean()])
        _cards(m, rng, pts[k:k + 60], .55, tint, c)
    return m


def build():
    return {
        "TREE_0": broadleaf(11, 15.0, 5.6, .36, (.80, .92, .62), 620, 1.05),   # plane tree
        "TREE_1": broadleaf(23, 8.5, 3.1, .17, (.86, .96, .66), 360, .75),     # linden / street tree
        "TREE_2": cypress(31, 13.0, 1.25, (.46, .60, .44), 520),               # cypress
        "TREE_3": broadleaf(47, 11.0, 4.3, .26, (.74, .88, .56), 480, .9),
    }


if __name__ == "__main__":
    for n, m in build().items():
        print(n, m.tris)
