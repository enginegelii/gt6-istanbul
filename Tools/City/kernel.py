"""Small mesh kernel for the procedural city.

Authoring space: metres, right-handed ENU (x east, y north, z up), polygons counter-clockwise seen from outside.
The writer converts to Unreal space (cm, y -> -y), which keeps the index order valid for Unreal's front faces.
Every face owns its vertices (hard edges by default); smooth surfaces pass explicit normals.
"""
import math
import struct

import numpy as np

UP = np.array([0.0, 0.0, 1.0])


def _n(v):
    v = np.asarray(v, float)
    l = np.linalg.norm(v, axis=-1, keepdims=True)
    return v / np.maximum(l, 1e-12)


class Mesh:
    def __init__(self):
        self.V, self.N, self.UV, self.C, self.T, self.M = [], [], [], [], [], []
        self.count = 0
        self.tris = 0

    # ------------------------------------------------------------------ raw
    def add(self, V, N, UV, T, mat, color=(1, 1, 1, 1)):
        V = np.asarray(V, float).reshape(-1, 3)
        if len(V) == 0 or len(T) == 0:
            return
        T = np.asarray(T, int).reshape(-1, 3)
        C = np.asarray(color, float)
        C = np.broadcast_to(C, (len(V), 4)) if C.ndim == 1 else C
        self.V.append(V)
        self.N.append(np.asarray(N, float).reshape(-1, 3))
        self.UV.append(np.asarray(UV, float).reshape(-1, 2))
        self.C.append(C)
        self.T.append(T + self.count)
        self.M.append((mat, len(T)))
        self.count += len(V)
        self.tris += len(T)

    def quads(self, P, UV, mat, color=(1, 1, 1, 1)):
        """P (k,4,3) CCW from outside, UV (k,4,2); color (4,) or (k,4)."""
        P = np.asarray(P, float).reshape(-1, 4, 3)
        k = len(P)
        if k == 0:
            return
        n = _n(np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]) + np.cross(P[:, 2] - P[:, 0], P[:, 3] - P[:, 0]))
        N = np.repeat(n[:, None, :], 4, 1)
        i = np.arange(k)[:, None] * 4
        T = np.concatenate([i + [0, 1, 2], i + [0, 2, 3]], 1).reshape(-1, 3)
        color = np.asarray(color, float)
        if color.ndim == 2:
            color = np.repeat(color, 4, 0)
        self.add(P, N, UV, T, mat, color)

    def quad(self, a, b, c, d, mat, color=(1, 1, 1, 1), uv=None):
        P = np.array([a, b, c, d], float)
        if uv is None:
            w = np.linalg.norm(P[1] - P[0])
            h = np.linalg.norm(P[3] - P[0])
            uv = [(0, 0), (w, 0), (w, h), (0, h)]
        self.quads(P[None], np.array(uv)[None], mat, color)

    # ------------------------------------------------------------------ solids
    def box(self, x0, y0, z0, x1, y1, z1, mat, color=(1, 1, 1, 1), skip=""):
        """Axis box; skip = letters of faces to omit (n s e w t b)."""
        f = []
        uv = []

        def q(name, a, b, c, d, w, h):
            if name not in skip:
                f.append((a, b, c, d))
                uv.append(((0, 0), (w, 0), (w, h), (0, h)))
        X, Y, Z = x1 - x0, y1 - y0, z1 - z0
        q("s", (x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1), X, Z)
        q("n", (x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1), X, Z)
        q("e", (x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1), Y, Z)
        q("w", (x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1), Y, Z)
        q("t", (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), X, Y)
        q("b", (x0, y1, z0), (x1, y1, z0), (x1, y0, z0), (x0, y0, z0), X, Y)
        self.quads(np.array(f), np.array(uv), mat, color)

    def cbox(self, cx, cy, cz, sx, sy, sz, mat, color=(1, 1, 1, 1), skip=""):
        self.box(cx - sx / 2, cy - sy / 2, cz - sz / 2, cx + sx / 2, cy + sy / 2, cz + sz / 2, mat, color, skip)

    def lathe(self, prof, seg, mat, color=(1, 1, 1, 1), c=(0, 0, 0), a0=0.0, a1=2 * math.pi, smooth=True, uvs=None, rib=None):
        """Revolve profile [(r,z)...] listed bottom->top on the outside. rib=(count,amp) modulates the radius."""
        prof = np.asarray(prof, float)
        ang = np.linspace(a0, a1, seg + 1)
        d = np.diff(prof, axis=0)
        L = np.concatenate([[0], np.cumsum(np.hypot(d[:, 0], d[:, 1]))])
        rref = max(prof[:, 0].max(), 1e-3)
        ca, sa = np.cos(ang), np.sin(ang)
        mod = 1.0 if rib is None else 1.0 + rib[1] * np.abs(np.sin(ang * rib[0] / 2)) ** 0.5
        for i in range(len(prof) - 1):
            (r0, z0), (r1, z1) = prof[i], prof[i + 1]
            if abs(r0) < 1e-6 and abs(r1) < 1e-6:
                continue
            sl = _n(np.array([z1 - z0, -(r1 - r0)]))
            P = np.zeros((seg + 1, 2, 3))
            for j, (r, z) in enumerate(((r0, z0), (r1, z1))):
                P[:, j, 0] = c[0] + r * ca * mod
                P[:, j, 1] = c[1] + r * sa * mod
                P[:, j, 2] = c[2] + z
            n = np.stack([sl[0] * ca, sl[0] * sa, np.full_like(ca, sl[1])], 1)
            nlo, nhi = n, n
            if smooth and i > 0:
                p = prof[i] - prof[i - 1]
                s2 = _n(np.array([p[1], -p[0]]))
                if s2 @ sl > 0.72:
                    s = _n(s2 + sl)
                    nlo = np.stack([s[0] * ca, s[0] * sa, np.full_like(ca, s[1])], 1)
            if smooth and i < len(prof) - 2:
                p = prof[i + 2] - prof[i + 1]
                s2 = _n(np.array([p[1], -p[0]]))
                if s2 @ sl > 0.72:
                    s = _n(s2 + sl)
                    nhi = np.stack([s[0] * ca, s[0] * sa, np.full_like(ca, s[1])], 1)
            u = ang * rref
            if smooth:
                V = P.reshape(-1, 3)
                N = np.stack([nlo, nhi], 1).reshape(-1, 3)
                UV = np.stack([np.stack([u, np.full_like(u, L[i])], 1), np.stack([u, np.full_like(u, L[i + 1])], 1)], 1).reshape(-1, 2)
                k = np.arange(seg) * 2
                T = np.concatenate([np.stack([k, k + 2, k + 3], 1), np.stack([k, k + 3, k + 1], 1)])
                self.add(V, N, UV, T, mat, color)
            else:
                Q = np.stack([P[:-1, 0], P[1:, 0], P[1:, 1], P[:-1, 1]], 1)
                U = np.stack([np.stack([u[:-1], np.full(seg, L[i])], 1), np.stack([u[1:], np.full(seg, L[i])], 1),
                              np.stack([u[1:], np.full(seg, L[i + 1])], 1), np.stack([u[:-1], np.full(seg, L[i + 1])], 1)], 1)
                self.quads(Q, U, mat, color)

    def disc(self, c, r, seg, mat, color=(1, 1, 1, 1), up=True, r_in=0.0):
        a = np.linspace(0, 2 * math.pi, seg + 1)
        o = np.stack([c[0] + r * np.cos(a), c[1] + r * np.sin(a), np.full_like(a, c[2])], 1)
        i = np.stack([c[0] + r_in * np.cos(a), c[1] + r_in * np.sin(a), np.full_like(a, c[2])], 1)
        Q = np.stack([i[:-1], o[:-1], o[1:], i[1:]], 1)
        if not up:
            Q = Q[:, ::-1]
        self.quads(Q, Q[..., :2] - np.array(c[:2]), mat, color)
        # quads() derives normals from geometry; degenerate inner edges are fine (second triangle carries it)

    def tube(self, pts, r, seg, mat, color=(1, 1, 1, 1), caps=False):
        """Round tube along a polyline; r scalar or per point."""
        pts = np.asarray(pts, float)
        r = np.broadcast_to(np.asarray(r, float), (len(pts),))
        t = np.gradient(pts, axis=0) if len(pts) > 2 else np.repeat((pts[1] - pts[0])[None], 2, 0)
        t = _n(t)
        ref = np.array([0, 0, 1.0]) if abs(t[0][2]) < 0.9 else np.array([1.0, 0, 0])
        a = np.linspace(0, 2 * math.pi, seg + 1)
        rings, norms = [], []
        for p, tt, rr in zip(pts, t, r):
            u = _n(np.cross(ref, tt))
            if np.linalg.norm(np.cross(ref, tt)) < 1e-6:
                u = np.array([1.0, 0, 0])
            v = np.cross(tt, u)
            ref = v
            n = np.cos(a)[:, None] * u + np.sin(a)[:, None] * v
            rings.append(p + rr * n)
            norms.append(n)
        rings, norms = np.array(rings), np.array(norms)
        L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))])
        K, S = len(pts), seg + 1
        UV = np.stack([np.broadcast_to(a * r.max(), (K, S)), np.broadcast_to(L[:, None], (K, S))], -1)
        idx = np.arange(K * S).reshape(K, S)
        A, B, C, D = idx[:-1, :-1].ravel(), idx[:-1, 1:].ravel(), idx[1:, 1:].ravel(), idx[1:, :-1].ravel()
        self.add(rings.reshape(-1, 3), norms.reshape(-1, 3), UV.reshape(-1, 2), np.concatenate([np.stack([A, B, C], 1), np.stack([A, C, D], 1)]), mat, color)
        if caps:
            for e, s in ((0, -1), (-1, 1)):
                P = rings[e][:-1]
                P = P if s > 0 else P[::-1]
                T = [(0, i, i + 1) for i in range(1, seg - 1)]
                self.add(P, np.repeat((t[e] * s)[None], seg, 0), np.zeros((seg, 2)), T, mat, color)

    def prism(self, ring, z0, z1, mat, color=(1, 1, 1, 1), top=None, bottom=False, top_color=None):
        """Vertical walls over a CCW ring [(x,y)], optional earcut cap with material `top`."""
        ring = np.asarray(ring, float)
        nx = np.roll(ring, -1, 0)
        w = np.hypot(*(nx - ring).T)
        s = np.concatenate([[0], np.cumsum(w)])
        P = np.zeros((len(ring), 4, 3))
        P[:, 0, :2], P[:, 1, :2], P[:, 2, :2], P[:, 3, :2] = ring, nx, nx, ring
        P[:, :2, 2], P[:, 2:, 2] = z0, z1
        UV = np.stack([np.stack([s[:-1], np.zeros(len(w))], 1), np.stack([s[1:], np.zeros(len(w))], 1),
                       np.stack([s[1:], np.full(len(w), z1 - z0)], 1), np.stack([s[:-1], np.full(len(w), z1 - z0)], 1)], 1)
        self.quads(P, UV, mat, color)
        if top:
            self.poly(ring, z1, top, top_color if top_color is not None else color)
        if bottom:
            self.poly(ring, z0, top or mat, color, up=False)

    def poly(self, ring, z, mat, color=(1, 1, 1, 1), holes=(), up=True):
        import mapbox_earcut as earcut
        rings = [np.asarray(ring, float)] + [np.asarray(h, float) for h in holes]
        P = np.concatenate(rings)
        T = earcut.triangulate_float64(P, np.cumsum([len(r) for r in rings]).astype(np.uint32)).reshape(-1, 3)
        if len(T) == 0:
            return
        a = P[T]
        s = (a[:, 1, 0] - a[:, 0, 0]) * (a[:, 2, 1] - a[:, 0, 1]) - (a[:, 1, 1] - a[:, 0, 1]) * (a[:, 2, 0] - a[:, 0, 0])
        T = np.where((s > 0)[:, None] == up, T, T[:, ::-1])
        Z = np.full(len(P), z) if np.isscalar(z) else np.asarray(z)
        N = np.repeat(np.array([[0, 0, 1.0 if up else -1.0]]), len(P), 0)
        self.add(np.column_stack([P, Z]), N, P, T, mat, color)

    # ------------------------------------------------------------------ composition
    def merge(self, other, yaw=0.0, at=(0, 0, 0), scale=(1, 1, 1), color=None):
        if not other.V:
            return
        c, s = math.cos(yaw), math.sin(yaw)
        R = np.array([[c, -s, 0], [s, c, 0], [0, 0, 1.0]])
        S = np.asarray(scale, float)
        base = 0
        for V, N, UV, C, T, (m, k) in zip(other.V, other.N, other.UV, other.C, other.T, other.M):
            t = T - base
            if S.prod() < 0:
                t = t[:, ::-1]
            self.add((V * S) @ R.T + np.asarray(at, float), _n(N / S) @ R.T, UV, t, m, C if color is None else C * np.asarray(color, float))
            base += len(V)

    def arrays(self):
        return (np.concatenate(self.V), np.concatenate(self.N), np.concatenate(self.UV), np.concatenate(self.C), np.concatenate(self.T))

    def write(self, path):
        """.ilcm: 'ILCM' u32 nv, nt, nm; nm*(u16 len, utf8); pos f32*3, nrm f32*3, uv f32*2, col u8*4; idx u32*3; mat u16"""
        if not self.V:
            return False
        V, N, UV, C, T = self.arrays()
        a = V[T]
        ok = np.linalg.norm(np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]), axis=1) > 1e-7
        mats = []
        M = np.zeros(len(T), np.uint16)
        i = 0
        for m, k in self.M:
            if m not in mats:
                mats.append(m)
            M[i:i + k] = mats.index(m)
            i += k
        T, M = T[ok], M[ok]
        V = (V * [100, -100, 100]).astype("<f4")
        N = (N * [1, -1, 1]).astype("<f4")
        with open(path, "wb") as f:
            f.write(b"ILCM" + struct.pack("<III", len(V), len(T), len(mats)))
            for m in mats:
                b = m.encode()
                f.write(struct.pack("<H", len(b)) + b)
            f.write(V.tobytes() + N.tobytes() + (UV * [1, -1]).astype("<f4").tobytes())
            f.write(np.clip(np.round(C * 255), 0, 255).astype(np.uint8).tobytes())
            f.write(T.astype("<u4").tobytes() + M.astype("<u2").tobytes())
        return True


def write_instances(path, rows):
    """rows: (x,y,z metres, yaw rad ENU, sx,sy,sz, c0,c1,c2,c3) -> engine cm / degrees, float32[11]."""
    a = np.asarray(rows, float).reshape(-1, 11).copy()
    a[:, 0] *= 100
    a[:, 1] *= -100
    a[:, 2] *= 100
    a[:, 3] = -np.degrees(a[:, 3])
    a.astype("<f4").tofile(path)
    return len(a)
