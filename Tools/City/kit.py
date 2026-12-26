"""Instanced building / street kit. Facade pieces: x along the wall, +y outward, z up, origin = bottom centre of the opening.
Vertex colour alpha 1 = multiply by the per-instance tint, 0 = keep the authored colour."""
import math

import numpy as np

from kernel import Mesh

WHITE = (.93, .92, .88, 0)
WOOD = (.36, .24, .16, 0)
DARK = (.10, .10, .11, 0)
STONE = (.86, .82, .74, 0)
TINT = (1, 1, 1, 1)
IRON = (.09, .10, .10, 0)


def frame(m, w, h, y, t, d, mat, col, z=0.0):
    m.box(-w / 2, y - d, z, -w / 2 + t, y, z + h, mat, col)
    m.box(w / 2 - t, y - d, z, w / 2, y, z + h, mat, col)
    m.box(-w / 2 + t, y - d, z, w / 2 - t, y, z + t, mat, col)
    m.box(-w / 2 + t, y - d, z + h - t, w / 2 - t, y, z + h, mat, col)


def glass(m, w, h, y, z=0.0, mat="glass_window"):
    # UV 0..1 across the opening: the interior-mapping material needs it
    m.quad((w / 2, y, z), (-w / 2, y, z), (-w / 2, y, z + h), (w / 2, y, z + h), mat, (1, 1, 1, 0), uv=[(0, 0), (1, 0), (1, 1), (0, 1)])


def sash(m, w, h, col=WHITE, y=-.14, transom=True):
    glass(m, w, h, y - .03)
    frame(m, w, h, y, .07, .06, "paint", col)
    m.box(-.035, y - .05, .07, .035, y + .01, h - .07, "paint", col)
    if transom:
        zt = h * .68
        m.box(-w / 2 + .07, y - .05, zt - .035, w / 2 - .07, y + .015, zt + .035, "paint", col)


def surround(m, w, h, t=.16, d=.07, col=STONE, mat="ashlar", sill=True, hood=True):
    m.box(-w / 2 - t, 0, 0, -w / 2, d, h + t, mat, col, "s")
    m.box(w / 2, 0, 0, w / 2 + t, d, h + t, mat, col, "s")
    m.box(-w / 2, 0, h, w / 2, d, h + t, mat, col, "s")
    if sill:
        m.box(-w / 2 - t - .05, 0, -.14, w / 2 + t + .05, .17, 0, mat, col, "s")
    if hood:
        m.box(-w / 2 - t - .08, 0, h + t + .06, w / 2 + t + .08, .20, h + t + .16, mat, col, "s")
        m.box(-w / 2 - t - .02, 0, h + t, w / 2 + t + .02, .11, h + t + .06, mat, col, "s")


def railing(m, x0, x1, y, h=.95, step=.11, z=0.0, col=IRON, bulge=0.0):
    for zz in (z + .06, z + h):
        m.box(x0, y - .02, zz - .02, x1, y + .02, zz + .02, "metal", col)
    n = max(2, int((x1 - x0) / step))
    for i in range(n + 1):
        x = x0 + (x1 - x0) * i / n
        if bulge:
            m.tube([(x, y, z + .06), (x, y + bulge, z + .28), (x, y + bulge * .4, z + .6), (x, y, z + h)], .009, 4, "metal", col)
        else:
            m.box(x - .008, y - .008, z + .06, x + .008, y + .008, z + h, "metal", col, "tb")


def side_rail(m, x, y0, y1, h=.95, step=.11, z=0.0, col=IRON):
    for zz in (z + .06, z + h):
        m.box(x - .02, y0, zz - .02, x + .02, y1, zz + .02, "metal", col)
    n = max(1, int((y1 - y0) / step))
    for i in range(1, n):
        y = y0 + (y1 - y0) * i / n
        m.box(x - .008, y - .008, z + .06, x + .008, y + .008, z + h, "metal", col, "tb")


def arch_strip(m, w, h_spring, t, d, mat, col, rise=None, seg=10, y=0.0):
    """Voussoir band around a (segmental) arch top."""
    r = w / 2
    rise = r if rise is None else rise
    a = np.linspace(0, math.pi, seg + 1)
    ix, iz = r * np.cos(a), h_spring + rise * np.sin(a)
    ox, oz = (r + t) * np.cos(a), h_spring + (rise + t) * np.sin(a)
    for i in range(seg):
        A, B = (ix[i], iz[i]), (ix[i + 1], iz[i + 1])
        C, D = (ox[i + 1], oz[i + 1]), (ox[i], oz[i])
        m.quad((D[0], y + d, D[1]), (A[0], y + d, A[1]), (B[0], y + d, B[1]), (C[0], y + d, C[1]), mat, col)
        m.quad((C[0], y + d, C[1]), (C[0], y, C[1]), (D[0], y, D[1]), (D[0], y + d, D[1]), mat, col)
        m.quad((A[0], y + d, A[1]), (A[0], y - .2, A[1]), (B[0], y - .2, B[1]), (B[0], y + d, B[1]), mat, col)


def spandrel(m, w, h_spring, h_top, rise, y, mat, col, seg=10):
    """Fills the rectangle above an arch (between arch curve and the rectangular opening top)."""
    r = w / 2
    a = np.linspace(0, math.pi, seg + 1)
    x, z = r * np.cos(a), h_spring + rise * np.sin(a)
    for i in range(seg):
        m.quad((x[i], y, z[i]), (x[i + 1], y, z[i + 1]), (x[i + 1], y, h_top), (x[i], y, h_top), mat, col,
               uv=[(x[i], z[i]), (x[i + 1], z[i + 1]), (x[i + 1], h_top), (x[i], h_top)])


def shutters(m, w, h, col=(.25, .33, .27, 0)):
    for s in (-1, 1):
        x0 = s * (w / 2 + .02)
        x1 = s * (w / 2 + .02 + w * .46)
        a, b = min(x0, x1), max(x0, x1)
        m.box(a, .015, 0, b, .055, h, "paint", col, "s")
        n = int(h / .09)
        for i in range(2, n - 1):
            z = i * h / n
            m.box(a + .06, .05, z, b - .06, .068, z + .05, "paint", col, "s")


def acunit():
    m = Mesh()
    m.box(-.42, .06, 0, .42, .36, .58, "paint", (.86, .86, .83, 0))
    m.disc((0, 0, 0), .01, 3, "paint", DARK)
    a = np.linspace(0, 2 * math.pi, 21)
    for r in (.24, .17, .10):
        m.tube([(-.1 + r * math.cos(t), .37, .29 + r * math.sin(t)) for t in a], .006, 4, "metal", DARK)
    m.box(-.34, .355, .05, .14, .364, .53, "metal", (.2, .2, .2, 0))
    for x in (-.35, .35):
        m.box(x - .02, 0, -.05, x + .02, .38, 0, "metal", (.4, .4, .4, 0))
    m.tube([(.42, .1, .2), (.5, .04, .2), (.5, .02, -1.2)], .02, 5, "paint", WHITE)
    return m


def dish():
    m = Mesh()
    m.lathe([(0, 0), (.15, .02), (.30, .075), (.42, .15)], 20, "paint", (.8, .8, .78, 0))
    m.lathe([(.42, .152), (.30, .08), (.15, .025), (0, .005)], 20, "paint", (.8, .8, .78, 0))
    m.tube([(0, 0, 0), (0, .1, .45)], .012, 5, "metal", DARK)
    m.cbox(0, .1, .47, .07, .07, .1, "paint", DARK)
    o = Mesh()
    c, s = math.cos(-.9), math.sin(-.9)
    for i in range(len(m.V)):  # tilt towards the southern sky
        V, N = m.V[i], m.N[i]
        R = np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
        m.V[i], m.N[i] = V @ R.T, N @ R.T
    o.merge(m, at=(0, 0, .75))
    o.tube([(0, 0, 0), (0, 0, .8)], .025, 6, "metal", (.5, .5, .5, 0))
    return o


def build_kit():
    K = {}

    def new(name):
        K[name] = Mesh()
        return K[name]

    # ---------------------------------------------------------------- windows (nominal opening in name table SIZES)
    m = new("W_sash")
    sash(m, 1.1, 2.0)
    surround(m, 1.1, 2.0)
    m = new("W_sash_wood")
    sash(m, 1.1, 2.0, WOOD)
    surround(m, 1.1, 2.0, hood=False, t=.12)
    m = new("W_shutter")
    sash(m, 1.0, 1.8)
    surround(m, 1.0, 1.8, t=.06, d=.04, hood=False)
    shutters(m, 1.0, 1.8)
    m = new("W_arch")
    sash(m, 1.1, 2.2)
    spandrel(m, 1.1, 1.65, 2.2, .52, -.1, "plaster", TINT)
    spandrel(m, 1.1, 1.65, 2.2, .52, .002, "plaster", TINT)
    arch_strip(m, 1.1, 1.65, .17, .07, "ashlar", STONE, rise=.52)
    for s in (-1, 1):
        m.box(min(s * .55, s * .72), 0, 0, max(s * .55, s * .72), .07, 1.65, "ashlar", STONE, "s")
    m.box(-.8, 0, -.14, .8, .17, 0, "ashlar", STONE, "s")
    m.box(-.1, 0, 2.12, .1, .13, 2.45, "ashlar", STONE, "s")
    m = new("W_french")  # door window with wrought-iron balcony
    sash(m, 1.1, 2.4)
    surround(m, 1.1, 2.4, sill=False)
    m.box(-.95, 0, -.14, .95, .55, 0, "ashlar", STONE, "s")
    for x in (-.7, .7):
        m.box(x - .08, 0, -.42, x + .08, .38, -.14, "ashlar", STONE, "s")
    railing(m, -.9, .9, .5, bulge=.10)
    side_rail(m, -.9, 0, .5)
    side_rail(m, .9, 0, .5)
    m = new("W_pvc")  # plain apartment window
    glass(m, 1.5, 1.45, -.12)
    frame(m, 1.5, 1.45, -.08, .06, .06, "paint", WHITE)
    m.box(-.04, -.13, .06, .04, -.075, 1.39, "paint", WHITE)
    m.box(-.82, 0, -.05, .82, .09, 0, "marble", (.85, .85, .82, 0), "s")
    m = new("W_wide")
    glass(m, 2.1, 1.45, -.12)
    frame(m, 2.1, 1.45, -.08, .06, .06, "paint", WHITE)
    for x in (-.35, .35):
        m.box(x - .03, -.13, .06, x + .03, -.075, 1.39, "paint", WHITE)
    m.box(-1.12, 0, -.05, 1.12, .09, 0, "marble", (.85, .85, .82, 0), "s")
    m = new("W_grille")  # window with iron security bars (ground floor)
    glass(m, 1.2, 1.4, -.12)
    frame(m, 1.2, 1.4, -.08, .06, .06, "paint", WHITE)
    for i in range(9):
        x = -.55 + i * .1375
        m.box(x - .008, .02, .0, x + .008, .036, 1.4, "metal", IRON, "tb")
    for z in (.1, .7, 1.3):
        m.box(-.6, .015, z - .012, .6, .045, z + .012, "metal", IRON)
    m = new("W_balcony")  # apartment balcony: slab, railing, glazed door
    glass(m, 2.2, 2.25, -.12)
    frame(m, 2.2, 2.25, -.08, .07, .06, "paint", WHITE)
    m.box(-.05, -.13, .07, .05, -.075, 2.18, "paint", WHITE)
    m.box(-1.5, 0, -.18, 1.5, 1.15, -.02, "plaster", TINT, "s")
    railing(m, -1.46, 1.46, 1.1, step=.12)
    side_rail(m, -1.46, 0, 1.1, step=.12)
    side_rail(m, 1.46, 0, 1.1, step=.12)
    m = new("W_balcony_solid")
    glass(m, 2.2, 2.25, -.12)
    frame(m, 2.2, 2.25, -.08, .07, .06, "paint", WHITE)
    m.box(-.05, -.13, .07, .05, -.075, 2.18, "paint", WHITE)
    m.box(-1.5, 0, -.18, 1.5, 1.2, -.02, "plaster", TINT, "s")
    m.box(-1.5, 1.08, -.02, 1.5, 1.2, .82, "plaster", TINT)
    for s in (-1, 1):
        m.box(min(s * 1.5, s * 1.38), 0, -.02, max(s * 1.5, s * 1.38), 1.08, .82, "plaster", TINT, "s")
    m.tube([(-1.44, 1.14, .98), (1.44, 1.14, .98)], .02, 6, "metal", (.6, .6, .6, 0))
    # laundry
    rng = np.random.default_rng(5)
    m.tube([(-1.4, 1.28, .78), (1.4, 1.28, .78)], .004, 4, "metal", WHITE)
    x = -1.3
    while x < 1.1:
        w = rng.uniform(.28, .55)
        c = [(.75, .2, .2, 0), (.9, .9, .92, 0), (.2, .32, .55, 0), (.85, .75, .4, 0), (.35, .5, .4, 0)][rng.integers(5)]
        h = rng.uniform(.45, .8)
        m.box(x, 1.275, .78 - h, x + w, 1.285, .78, "fabric", c)
        x += w + .05
    m = new("W_oriel")  # cumba: projecting bay for timber houses / Galata apartments (one storey high, 2.4 wide)
    H = 3.0
    m.box(-1.3, 0, -.35, 1.3, .85, -.1, "planks", (.8, .7, .6, 0), "s")
    m.box(-1.3, 0, 2.45, 1.3, .85, H - .35, "siding", TINT, "s")
    m.box(-1.3, 0, -.1, 1.3, .85, .55, "siding", TINT, "s")
    for x in (-1.3, -.47, .33, 1.16):
        m.box(x, .7, .55, x + .14, .85, 2.45, "paint", WHITE)
    for s in (-1, 1):
        m.box(min(s * 1.3, s * 1.16), 0, .55, max(s * 1.3, s * 1.16), .15, 2.45, "paint", WHITE)
        sx = s * 1.24
        q = [(sx, .7, .55), (sx, .15, .55), (sx, .15, 2.45), (sx, .7, 2.45)]
        m.quad(*(q[::-1] if s < 0 else q), "glass_window", (1, 1, 1, 0), uv=[(0, 0), (1, 0), (1, 1), (0, 1)])
        m.quad(*(q if s < 0 else q[::-1]), "glass_window", (1, 1, 1, 0), uv=[(0, 0), (1, 0), (1, 1), (0, 1)])
    for x0, x1 in ((-1.16, -.47), (-.33, .33), (.47, 1.16)):
        m.quad((x1, .76, .55), (x0, .76, .55), (x0, .76, 2.45), (x1, .76, 2.45), "glass_window", (1, 1, 1, 0), uv=[(0, 0), (1, 0), (1, 1), (0, 1)])
        m.box(x0, .74, 1.45, x1, .80, 1.52, "paint", WHITE)
    m.box(-1.38, 0, H - .35, 1.38, .95, H - .27, "planks", (.8, .7, .6, 0), "s")
    for x in (-1.0, 1.0):
        m.quad((x - .06, .75, -.35), (x + .06, .75, -.35), (x + .06, 0.0, -1.1), (x - .06, 0.0, -1.1), "planks", (.8, .7, .6, 0))
        m.quad((x + .06, .75, -.35), (x - .06, .75, -.35), (x - .06, 0.0, -1.1), (x + .06, 0.0, -1.1), "planks", (.8, .7, .6, 0))
    # ---------------------------------------------------------------- ground floor units (opening 2.8 x 3.0)
    W, HH = 2.8, 3.0

    def shop(name, awning=None, fcol=DARK, goods=False, arch=False):
        m = new(name)
        glass(m, W, 2.35, -.30, .35, "glass_shop")
        m.box(-W / 2, -.34, 0, W / 2, -.22, .35, "ashlar", (.45, .43, .42, 0))
        frame(m, W, 2.7, -.22, .09, .1, "paint", fcol)
        for x in (-.45, .45):
            m.box(x - .04, -.32, 0, x + .04, -.2, 2.6, "paint", fcol)
        m.box(-.41, -.3, 0, .41, -.24, .3, "paint", fcol)
        m.tube([(.33, -.18, .9), (.33, -.18, 1.5)], .015, 6, "metal", (.75, .72, .65, 0))
        # fascia + signboard (atlas UV: x 0..1, y 0..1; the material picks the cell from the instance random)
        m.box(-W / 2, -.25, 2.7, W / 2, .0, HH, "paint", fcol)
        m.box(-1.32, 0, 2.62, 1.32, .10, 3.16, "paint", DARK, "s")
        m.quad((1.3, .105, 2.64), (-1.3, .105, 2.64), (-1.3, .105, 3.14), (1.3, .105, 3.14), "sign", (1, 1, 1, 0), uv=[(0, 0), (1, 0), (1, 1), (0, 1)])
        if awning:
            a, b, c, d = (1.4, .05, 2.6), (-1.4, .05, 2.6), (-1.4, 1.45, 2.15), (1.4, 1.45, 2.15)
            m.quad(a, b, c, d, "fabric", awning, uv=[(0, 0), (2.8, 0), (2.8, 1.5), (0, 1.5)])
            m.quad(d, c, b, a, "fabric", awning, uv=[(0, 0), (2.8, 0), (2.8, 1.5), (0, 1.5)])
            m.box(-1.4, 1.44, 1.93, 1.4, 1.455, 2.15, "fabric", awning)
            for x in (-1.36, 1.36):
                m.tube([(x, .05, 1.75), (x, 1.44, 2.14)], .015, 5, "metal", DARK)
        if goods:
            for i in range(4):
                x = -1.05 + i * .7 + (0.0 if i < 2 else 0.02)
                if abs(x) < .4:
                    continue
                m.box(x - .3, .1, .0, x + .3, .65, .45, "planks", (1, .85, .65, 0))
                r = np.random.default_rng(i)
                c = [(.85, .2, .1, 0), (.95, .6, .1, 0), (.4, .6, .15, 0), (.9, .8, .2, 0)][i]
                for a_ in range(4):
                    for b_ in range(3):
                        m.lathe([(0, -.075), (.055, -.055), (.075, 0), (.055, .055), (0, .075)], 8, "paint", c,
                                (x - .21 + a_ * .14, .2 + b_ * .15, .5 + r.uniform(-.01, .03)))
        return m
    shop("S_shop")
    shop("S_shop_wood", fcol=(.30, .19, .12, 0))
    shop("S_shop_green", fcol=(.10, .24, .19, 0), awning=(.12, .32, .25, 0))
    shop("S_shop_red", fcol=(.35, .08, .08, 0), awning=(.62, .12, .10, 0))
    shop("S_shop_cream", fcol=(.75, .70, .60, 0), awning=(.85, .78, .62, 0))
    shop("S_market", fcol=(.18, .30, .45, 0), awning=(.18, .38, .62, 0), goods=True)
    m = new("S_shutter")
    m.quad((W / 2, -.12, 0), (-W / 2, -.12, 0), (-W / 2, -.12, 2.7), (W / 2, -.12, 2.7), "shutter", (.75, .76, .76, 0))
    m.box(-W / 2, -.2, 2.7, W / 2, .05, HH, "metal", (.45, .45, .46, 0))
    m.quad((1.3, .056, 2.66), (-1.3, .056, 2.66), (-1.3, .056, 3.0), (1.3, .056, 3.0), "sign", (1, 1, 1, 0), uv=[(0, 0), (1, 0), (1, 1), (0, 1)])
    m = new("S_door")  # apartment entrance, opening 2.8 x 3.0
    m.box(-W / 2, -.25, 0, -.75, 0.03, HH, "marble", (.80, .78, .74, 0))
    m.box(.75, -.25, 0, W / 2, 0.03, HH, "marble", (.80, .78, .74, 0))
    m.box(-.75, -.25, 2.75, .75, 0.03, HH, "marble", (.80, .78, .74, 0))
    m.box(-.95, 0, 2.62, .95, .18, 2.75, "ashlar", STONE, "s")
    m.box(-.75, -.25, 0, .75, -.18, 2.2, "paint", (.16, .11, .09, 0))
    glass(m, 1.5, .55, -.2, 2.2)
    for x in (-.37, .37):
        m.box(x - .27, -.18, .25, x + .27, -.155, 1.0, "paint", (.21, .14, .11, 0))
        glass_x = Mesh()
        glass(glass_x, .5, .95, 0, 0)
        m.merge(glass_x, at=(x, -.165, 1.12))
        for k in range(5):
            xx = x - .2 + k * .1
            m.tube([(xx, -.15, 1.1), (xx, -.15, 2.08)], .008, 4, "metal", (.45, .36, .18, 0))
    m.box(-.8, -.2, -.02, .8, .35, .12, "marble", (.75, .74, .7, 0))
    m.box(1.0, .03, 1.25, 1.18, .05, 1.6, "metal", (.7, .7, .7, 0))
    # ---------------------------------------------------------------- facade / roof clutter
    K["P_ac"] = acunit()
    K["P_dish"] = dish()
    m = new("P_chimney")
    m.box(-.35, -.25, -1.0, .35, .25, 1.0, "brick", (1, .95, .9, 0))
    m.box(-.42, -.32, 1.0, .42, .32, 1.1, "concrete", (.8, .8, .8, 0))
    for x in (-.17, .17):
        m.lathe([(.09, 1.1), (.08, 1.45), (.11, 1.45), (.11, 1.5), (.0, 1.52)], 10, "rooftile", (1, 1, 1, 0), (x, 0, 0))
    m = new("P_tank")
    m.lathe([(0, .25), (.45, .25), (.45, 1.35), (.3, 1.5), (0, 1.52)], 18, "metal", (.72, .74, .76, 0))
    for x in (-.3, .3):
        for y in (-.3, .3):
            m.box(x - .03, y - .03, 0, x + .03, y + .03, .28, "metal", DARK)
    m = new("P_stairhouse")
    m.box(-1.5, -1.8, 0, 1.5, 1.8, 2.5, "plaster_old", (.86, .83, .76, 0), "b")
    m.box(-1.65, -1.95, 2.5, 1.65, 1.95, 2.62, "concrete", (.8, .8, .8, 0))
    m.box(-.45, 1.8, 0, .45, 1.83, 2.0, "paint", (.35, .33, .3, 0), "s")
    m = new("P_antenna")
    m.tube([(0, 0, 0), (0, 0, 2.6)], .02, 5, "metal", (.6, .6, .6, 0))
    m.tube([(-.6, 0, 2.4), (.6, 0, 2.4)], .012, 4, "metal", (.6, .6, .6, 0))
    for i in range(7):
        x = -.55 + i * .18
        m.tube([(x, -.3 + .02 * i, 2.4), (x, .3 - .02 * i, 2.4)], .007, 4, "metal", (.6, .6, .6, 0))
    street(K)
    return K


def street(K):
    def new(name):
        K[name] = Mesh()
        return K[name]
    GREEN = (.07, .14, .11, 0)
    m = new("ST_lamp")  # ornate double-arm lantern
    m.lathe([(.24, 0), (.24, .12), (.17, .2), (.16, .75), (.20, .8), (.10, .92), (.065, 1.1), (.05, 4.6), (.08, 4.65), (.05, 4.75), (.02, 5.3), (0, 5.42)], 12, "metal", GREEN)
    for s in (-1, 1):
        a = np.linspace(0, math.pi, 10)
        m.tube([(s * (.04 + .75 * (t / math.pi)), 0, 4.55 + .42 * math.sin(t)) for t in a], .022, 6, "metal", GREEN)
        c = (s * .79, 0, 4.55)
        m.lathe([(.05, -.62), (.12, -.58), (.17, -.12), (.17, -.1)], 6, "lampglass", (1, .85, .6, 0), c, smooth=False)
        m.lathe([(.20, -.12), (.20, -.09), (.11, .02), (.03, .08), (0, .1)], 6, "metal", GREEN, c, smooth=False)
        m.lathe([(0, -.68), (.04, -.66), (.055, -.6)], 6, "metal", GREEN, c)
    m = new("ST_lamp_road")
    m.lathe([(.16, 0), (.16, .4), (.09, .5), (.055, 8.6), (0, 8.65)], 10, "metal", (.45, .47, .48, 0))
    m.tube([(0, 0, 8.4), (.5, 0, 8.9), (1.9, 0, 9.05)], .04, 6, "metal", (.45, .47, .48, 0))
    m.box(1.5, -.14, 8.97, 2.35, .14, 9.09, "metal", (.4, .42, .43, 0), "b")
    m.box(1.55, -.11, 8.955, 2.3, .11, 8.97, "lampglass", (1, .9, .75, 0))
    m = new("ST_bench")
    for x in (-.75, .75):
        m.tube([(x, -.25, 0), (x, -.2, .42), (x, .22, .42), (x, .32, .85)], .025, 6, "metal", GREEN)
        m.tube([(x, .22, .42), (x, .26, 0)], .025, 6, "metal", GREEN)
    for i in range(4):
        m.box(-.9, -.22 + i * .115, .43, .9, -.125 + i * .115, .465, "planks", (1.0, .75, .5, 0))
    for i in range(3):
        m.box(-.9, .255 + i * .03, .53 + i * .12, .9, .28 + i * .03, .62 + i * .12, "planks", (1.0, .75, .5, 0))
    m = new("ST_bin")
    m.lathe([(.20, .06), (.24, .85), (.26, .86), (.26, .9), (.2, .92), (.19, .8)], 14, "metal", (.22, .25, .26, 0))
    m.lathe([(.05, 0), (.05, .1)], 8, "metal", DARK)
    m = new("ST_container")  # municipal wheeled container
    m.box(-.62, -.5, .2, .62, .5, 1.15, "metal", (.12, .28, .18, 0))
    m.lathe([(.5, -.66), (.5, .66)], 14, "metal", (.10, .23, .15, 0), (0, 0, 0), a0=0, a1=math.pi)
    lid = m.V[-1]
    lid2 = lid.copy()
    lid2[:, 0], lid2[:, 1], lid2[:, 2] = lid[:, 2], lid[:, 0], 1.15 + lid[:, 1] * .5
    m.V[-1] = lid2
    N = m.N[-1].copy()
    N[:, 0], N[:, 1], N[:, 2] = m.N[-1][:, 2], m.N[-1][:, 0], m.N[-1][:, 1]
    m.N[-1] = N
    for x in (-.5, .5):
        for y in (-.4, .4):
            m.cbox(x, y, .1, .06, .16, .2, "rubber", DARK)
    m = new("ST_bollard")
    m.lathe([(.09, 0), (.09, .08), (.055, .12), (.05, .75), (.08, .8), (.06, .9), (0, .95)], 10, "metal", (.12, .12, .13, 0))
    m = new("ST_mooring")
    m.lathe([(.26, 0), (.24, .05), (.15, .12), (.14, .3), (.24, .38), (.24, .46), (.1, .52), (0, .53)], 14, "metal", (.08, .08, .09, 0))
    m = new("ST_railing")  # 2 m quay railing segment along x
    for x in (-1, 0):
        m.lathe([(.04, 0), (.04, .1), (.022, .14), (.022, 1.02), (.035, 1.06), (0, 1.1)], 8, "metal", (.55, .57, .58, 0), (x, 0, 0))
    for z in (.3, .55, .8, 1.03):
        m.tube([(-1, 0, z), (1, 0, z)], .012 if z < 1 else .025, 6, "metal", (.6, .62, .63, 0))
    m = new("ST_signal")
    m.lathe([(.12, 0), (.12, .1), (.055, .15), (.05, 3.4), (0, 3.42)], 10, "metal", (.75, .62, .1, 0))
    m.box(-.16, .04, 2.45, .16, .3, 3.35, "paint", DARK)
    for i, c in enumerate(((.05, .9, .25, 0), (1, .6, .05, 0), (1, .05, .03, 0))):
        m.lathe([(.095, 0), (.0, .03)], 14, "siglight", c)
        V = m.V[-1].copy()
        m.V[-1] = np.column_stack([V[:, 0], .30 + V[:, 2], 2.6 + i * .29 - V[:, 1]])
        N = m.N[-1].copy()
        m.N[-1] = np.column_stack([N[:, 0], N[:, 2], -N[:, 1]])
        m.box(-.12, .3, 2.70 + i * .29, .12, .44, 2.715 + i * .29, "paint", DARK)
    m = new("ST_busstop")
    G = (.35, .37, .39, 0)
    for x in (-1.9, 0, 1.9):
        m.box(x - .04, .62, 0, x + .04, .7, 2.4, "metal", G)
    m.box(-2.1, -.7, 2.4, 2.1, .8, 2.5, "metal", G)
    m.box(-1.86, .65, .3, 1.86, .665, 2.2, "glass_clear", (.8, .9, .9, 0))
    m.box(-1.5, .25, .42, .6, .6, .47, "planks", (.9, .7, .5, 0))
    for x in (-1.3, .4):
        m.box(x - .03, .4, 0, x + .03, .46, .42, "metal", G)
    m.box(1.95, -.6, .35, 2.05, .6, 2.1, "metal", DARK)
    m.quad((2.055, -.55, .42), (2.055, .55, .42), (2.055, .55, 2.05), (2.055, -.55, 2.05), "poster", (1, 1, 1, 0), uv=[(0, 0), (1, 0), (1, 1), (0, 1)])
    m = new("ST_table")  # cafe table with two chairs
    m.lathe([(.22, 0), (.2, .03), (.03, .05), (.03, .70), (.05, .71)], 10, "metal", DARK)
    m.lathe([(0, .71), (.36, .71), (.36, .74), (0, .74)], 20, "marble", (.9, .9, .88, 0))
    for s in (-1, 1):
        y = s * .62
        for x in (-.18, .18):
            m.tube([(x, y - s * .16, .0), (x, y - s * .16, .44)], .014, 5, "planks", WOOD)
            m.tube([(x, y + s * .18, .0), (x, y + s * .20, .85)], .014, 5, "planks", WOOD)
        m.box(-.2, y - .2, .43, .2, y + .2, .46, "planks", (.8, .55, .35, 0))
        for z in (.6, .72, .82):
            m.box(-.18, y + s * .19 - .012, z, .18, y + s * .19 + .012, z + .05, "planks", (.8, .55, .35, 0))
    for x, y in ((-.12, -.1), (.12, .12)):  # tulip tea glasses
        m.lathe([(0, .745), (.045, .745), (.05, .755)], 10, "marble", (1, 1, 1, 0), (x, y, 0))
        m.lathe([(.018, .755), (.024, .775), (.016, .80), (.026, .84)], 10, "paint", (.55, .16, .04, 0), (x, y, 0))
    m = new("ST_umbrella")
    m.lathe([(.25, 0), (.25, .06), (.03, .08), (.025, 2.75), (0, 2.8)], 8, "metal", (.8, .8, .78, 0))
    m.lathe([(1.55, 2.12), (1.5, 2.3), (0, 2.78)], 8, "fabric", TINT, smooth=False)
    m.lathe([(0, 2.76), (1.49, 2.29), (1.54, 2.12)], 8, "fabric", TINT, smooth=False)
    m = new("ST_simit")  # red simit cart with glass case
    RED = (.72, .08, .06, 0)
    m.box(-.75, -.4, .45, .75, .4, 1.0, "paint", RED)
    m.box(-.8, -.45, 1.0, .8, .45, 1.04, "metal", (.8, .8, .8, 0))
    for x in (-.74, .74):
        for y in (-.39, .39):
            m.box(x - .02, y - .02, 1.04, x + .02, y + .02, 1.75, "metal", (.85, .8, .6, 0))
    m.box(-.74, -.39, 1.04, .74, .39, 1.74, "glass_clear", (.95, .97, .97, 0), "tb")
    m.box(-.95, -.6, 1.75, .95, .6, 1.82, "paint", RED)
    m.box(-.95, .6, 1.62, .95, .61, 1.82, "paint", (.95, .93, .85, 0))
    for x in (-.5, .5):
        a = np.linspace(0, 2 * math.pi, 17)
        for y in (-.46, .46):
            m.tube([(x + .3 * math.cos(t), y, .32 + .3 * math.sin(t)) for t in a], .022, 6, "rubber", DARK)
            for t in a[::2]:
                m.tube([(x, y, .32), (x + .3 * math.cos(t), y, .32 + .3 * math.sin(t))], .006, 4, "metal", (.7, .7, .7, 0))
    a = np.linspace(0, 2 * math.pi, 13)
    r = np.random.default_rng(3)
    for lvl in range(4):
        for i in range(5):
            for j in range(2):
                cx, cy, cz = -.55 + i * .27, -.17 + j * .33, 1.09 + lvl * .055
                m.tube([(cx + .1 * math.cos(t), cy + .1 * math.sin(t), cz + r.uniform(-.004, .004)) for t in a], .024, 6, "paint", (.62, .34, .12, 0))
    m = new("ST_fishrod")  # rod leaning over a railing + bucket
    m.tube([(0, 0, .2), (0, .5, 1.1), (0, 2.6, 3.6), (0, 3.6, 4.3)], [.016, .014, .007, .003], 5, "paint", (.12, .13, .15, 0))
    m.tube([(0, 3.6, 4.3), (0, 3.9, -6)], .0025, 3, "paint", (.8, .85, .9, 0))
    m.lathe([(.13, 0), (.16, .3), (.15, .3), (.12, .05), (0, .05)], 12, "paint", (.85, .87, .88, 0), (.45, -.25, 0))
    m = new("ST_kiosk")  # büfe
    BL = (.10, .26, .42, 0)
    m.box(-1.3, -1.0, 0, 1.3, 1.0, .95, "paint", BL)
    m.box(-1.3, -1.0, .95, 1.3, -.9, 2.4, "paint", BL)
    for x in (-1.3, 1.22):
        m.box(x, -1.0, .95, x + .08, 1.0, 2.4, "paint", BL)
    m.box(-1.22, -.6, .95, 1.22, -.2, 2.3, "poster", (1, 1, 1, 0))
    m.box(-1.6, -1.2, 2.4, 1.6, 1.6, 2.55, "paint", (.9, .9, .88, 0))
    m.box(-1.3, 1.0, .93, 1.3, 1.35, 1.0, "metal", (.75, .75, .75, 0))
    m.quad((1.4, 1.61, 2.25), (-1.4, 1.61, 2.25), (-1.4, 1.61, 2.75), (1.4, 1.61, 2.75), "sign", (1, 1, 1, 0), uv=[(0, 0), (1, 0), (1, 1), (0, 1)])
    m.box(-1.42, 1.5, 2.24, 1.42, 1.605, 2.76, "paint", DARK)
    m = new("ST_flag")
    m.lathe([(.14, 0), (.12, .2), (.07, .3), (.035, 9.8), (.07, 9.85), (.07, 9.95), (0, 10)], 10, "metal", (.85, .86, .87, 0))
    n = 24
    x = np.linspace(.06, 3.0, n)
    y = .16 * np.sin(x * 2.6) * (x / 3)
    for i in range(n - 1):
        u0, u1 = i / (n - 1), (i + 1) / (n - 1)
        A, B = (x[i], y[i], 7.7), (x[i + 1], y[i + 1], 7.7)
        C, D = (x[i + 1], y[i + 1], 9.7), (x[i], y[i], 9.7)
        m.quad(A, B, C, D, "flag", (1, 1, 1, 0), uv=[(u0, 0), (u1, 0), (u1, 1), (u0, 1)])
        m.quad(B, A, D, C, "flag", (1, 1, 1, 0), uv=[(u1, 0), (u0, 0), (u0, 1), (u1, 1)])
    m = new("ST_planter")
    m.box(-.6, -.6, 0, .6, .6, .55, "concrete", (.8, .79, .76, 0), "b")
    m.box(-.5, -.5, .5, .5, .5, .56, "grass", (.5, .4, .3, 0))
    m = new("ST_catenary")  # tram pole
    m.lathe([(.15, 0), (.15, .5), (.09, .6), (.07, 7.0), (0, 7.1)], 10, "metal", (.2, .24, .24, 0))
    m.tube([(0, 0, 6.3), (3.2, 0, 6.3)], .03, 6, "metal", (.2, .24, .24, 0))
    m.tube([(0, 0, 6.95), (2.9, 0, 6.35)], .012, 4, "metal", (.2, .24, .24, 0))


# opening sizes (w, h, sill height above floor) and vertical fit used by the facade generator
SIZES = {
    "W_sash": (1.1, 2.0, .75), "W_sash_wood": (1.1, 2.0, .75), "W_shutter": (1.0, 1.8, .85), "W_arch": (1.1, 2.2, .65),
    "W_french": (1.1, 2.4, .22), "W_pvc": (1.5, 1.45, 1.0), "W_wide": (2.1, 1.45, 1.0), "W_grille": (1.2, 1.4, 1.1),
    "W_balcony": (2.2, 2.25, .22), "W_balcony_solid": (2.2, 2.25, .22), "W_oriel": (2.3, 1.9, .55),
    "S": (2.8, 3.0, 0.0),
}

if __name__ == "__main__":
    import sys
    k = build_kit()
    print({n: m.tris for n, m in k.items()}, sum(m.tris for m in k.values()))
