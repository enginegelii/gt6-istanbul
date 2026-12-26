"""Generated (original) textures: shop-sign atlas, posters, Turkish flag, leaf cards, licence-free noise. Output: Tools/City/out/tex/*.png"""
import math
import random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

from geodata import OUT

F = "C:/Windows/Fonts/"
FONTS = ["arialbd.ttf", "georgiab.ttf", "impact.ttf", "bahnschrift.ttf", "trebucbd.ttf", "verdanab.ttf", "cambriab.ttf", "timesbd.ttf", "calibrib.ttf", "segoeuib.ttf"]
NAMES = [
    ("BALIK EKMEK", "taze • ızgara"), ("GALATA KAHVECİSİ", "1987'den beri"), ("SİMİT SARAYI DEĞİL", "sıcak simit"), ("ŞİFA ECZANESİ", "nöbetçi"), ("BERBER SALİH", "saç • sakal"),
    ("NUR TUHAFİYE", "düğme • iplik"), ("YILDIZ BAKKAL", "gazete • tekel dışı"), ("BEREKET LOKANTASI", "ev yemekleri"), ("ÇINARALTI ÇAY EVİ", "tavşan kanı"), ("HAS FIRIN", "odun ateşi"),
    ("KARAKÖY BÖREKÇİSİ", "su böreği"), ("USTA DÖNER", "yaprak döner"), ("KOKOREÇÇİ ASIM", "yarım • çeyrek"), ("KUMPİR EVİ", "Ortaköy usulü"), ("LALE ÇİÇEKÇİLİK", "buket • çelenk"),
    ("PERA KİTABEVİ", "sahaf"), ("TERZİ HÜSEYİN", "tadilat"), ("KUAFÖR AYŞE", "bay • bayan"), ("HALİÇ NALBURİYE", "boya • hırdavat"), ("ANTİKACI", "eski eşya alınır"),
    ("ŞEKERCİ HACI", "lokum • akide"), ("MAHALLE TURŞUCUSU", "şıra"), ("İNCİ PASTANESİ", "profiterol"), ("MANAV", "günlük taze"), ("KASAP MEHMET", "dana • kuzu"),
    ("PİDECİ", "Karadeniz usulü"), ("MEYHANE", "rakı • balık"), ("KURUYEMİŞ", "kavrulmuş"), ("ELEKTRİKÇİ", "tamir • montaj"), ("AYAKKABICI", "lostra"),
    ("GÖZLÜKÇÜ", "optik"), ("HEDİYELİK", "nazar boncuğu"), ("HALI • KİLİM", "el dokuması"), ("SAATÇİ", "tamir yapılır"), ("KIRTASİYE", "fotokopi"),
    ("TEKEL DEĞİL BÜFE", "tost • ayran"), ("ÇORBACI", "24 saat açık"), ("MANTI EVİ", "Kayseri mantısı"), ("TATLICI", "baklava • künefe"), ("BALIKÇI", "günlük"),
    ("NARGİLE KAFE", "çay • oralet"), ("DÖVİZ", "altın • gümüş"), ("OTEL GALATA PALAS", "hotel"), ("PANSİYON", "oda var"), ("EMLAK", "satılık • kiralık"),
    ("MÜZİK EVİ", "saz • ud"), ("FOTOĞRAFÇI", "vesikalık"), ("KAHVALTI SALONU", "serpme"), ("LOKMACI", "sıcak lokma"), ("MİDYECİ", "dolma • tava"),
    ("ÇİĞ KÖFTE", "acılı • acısız"), ("DONDURMACI", "Maraş usulü"), ("ÇAY BAHÇESİ", "manzaralı"), ("BİSİKLETÇİ", "kiralık"), ("OYUNCAKÇI", ""),
    ("ZÜCCACİYE", "cam • porselen"), ("BAHARATÇI", "Mısır Çarşısı"), ("KUYUMCU", "altın"), ("DERİ • ÇANTA", ""), ("ÇAMAŞIRHANE", "kuru temizleme"),
    ("TOST & AYRAN", ""), ("BALIK LOKANTASI", "meze çeşitleri"), ("SANAT GALERİSİ", ""), ("VAPUR İSKELESİ", "gişe"),
]
PAL = [((142, 22, 28), (250, 240, 220)), ((18, 52, 86), (245, 245, 240)), ((240, 232, 210), (60, 30, 20)), ((24, 70, 48), (240, 220, 150)), ((30, 30, 32), (235, 190, 80)),
       ((205, 150, 40), (40, 25, 15)), ((90, 40, 25), (245, 225, 190)), ((235, 235, 232), (160, 25, 30)), ((60, 90, 110), (250, 250, 245)), ((120, 30, 70), (250, 235, 220))]


def font(name, size):
    return ImageFont.truetype(F + name, size)


def signs():
    W, H = 512, 128
    A = Image.new("RGB", (W * 8, H * 8))
    rnd = random.Random(1453)
    for i, (name, sub) in enumerate(NAMES[:64]):
        bg, fg = PAL[rnd.randrange(len(PAL))]
        im = Image.new("RGB", (W, H), bg)
        d = ImageDraw.Draw(im)
        d.rectangle((5, 5, W - 6, H - 6), outline=fg, width=2)
        fn = FONTS[rnd.randrange(len(FONTS))]
        size = 64
        while size > 18 and d.textlength(name, font=font(fn, size)) > W - 46:
            size -= 2
        f1 = font(fn, size)
        y = 42 if sub else 58
        d.text((W / 2, y), name, font=f1, fill=fg, anchor="mm")
        if sub:
            d.text((W / 2, 98), sub, font=font("georgiab.ttf", 22), fill=fg, anchor="mm")
        n = np.asarray(im).astype(np.float32)
        yy, xx = np.mgrid[0:H, 0:W]
        grime = 1 - .16 * (yy / H) ** 2 - .08 * np.random.default_rng(i).random((H, W))
        im = Image.fromarray(np.clip(n * grime[..., None] * rnd.uniform(.82, 1.0), 0, 255).astype(np.uint8))
        A.paste(im, ((i % 8) * W, (i // 8) * H))
    A.save(OUT / "tex" / "T_Signs.png")


def flag():
    G = 512
    im = Image.new("RGB", (int(G * 1.5) * 2, G * 2), (227, 10, 23))
    d = ImageDraw.Draw(im)
    s = 2 * G

    def circ(cx, r, col):
        d.ellipse(((cx - r) * s, (.5 - r) * s, (cx + r) * s, (.5 + r) * s), fill=col)
    circ(.5, .25, (255, 255, 255))
    circ(.5625, .2, (227, 10, 23))
    cx, r = .8208, .125
    pts = []
    for k in range(10):
        a = math.pi + k * math.pi / 5
        rr = r if k % 2 == 0 else r * .381966
        pts.append(((cx + rr * math.cos(a)) * s, (.5 + rr * math.sin(a)) * s))
    d.polygon(pts, fill=(255, 255, 255))
    im.resize((int(G * 1.5), G), Image.LANCZOS).save(OUT / "tex" / "T_Flag.png")


def leaves():
    S = 1024
    rng = np.random.default_rng(7)
    im = Image.new("RGBA", (S, S), (70, 100, 40, 0))
    for cell in range(4):
        ox, oy = (cell % 2) * S // 2, (cell // 2) * S // 2
        layer = Image.new("RGBA", (S // 2, S // 2), (0, 0, 0, 0))
        d = ImageDraw.Draw(layer)
        c = S // 4
        for k in range(150):
            a = rng.uniform(0, 6.283)
            r = c * .86 * math.sqrt(rng.uniform(0, 1))
            x, y = c + r * math.cos(a), c + r * math.sin(a)
            L, w = rng.uniform(34, 58), rng.uniform(13, 22)
            th = a + rng.uniform(-.9, .9)
            ca, sa = math.cos(th), math.sin(th)
            pts = []
            for t in np.linspace(0, math.pi, 9):
                pts.append((math.cos(t) * L / 2, math.sin(t) * w / 2 * (1 + .25 * math.cos(t))))
            pts += [(px, -py) for px, py in pts[::-1]]
            pts = [(x + px * ca - py * sa, y + px * sa + py * ca) for px, py in pts]
            g = rng.uniform(.55, 1.0) * (.55 + .45 * k / 150)
            col = (int(70 * g + rng.uniform(0, 30)), int(150 * g + rng.uniform(0, 25)), int(48 * g), 255)
            d.polygon(pts, fill=col)
            d.line([(x - ca * L / 2, y - sa * L / 2), (x + ca * L / 2, y + sa * L / 2)], fill=(int(col[0] * 1.25), int(min(255, col[1] * 1.15)), col[2], 255), width=1)
        im.paste(layer, (ox, oy), layer)
    a = np.asarray(im).copy()
    rgb = Image.fromarray(a[..., :3]).filter(ImageFilter.GaussianBlur(.6))
    solid = np.asarray(rgb).copy()
    mask = a[..., 3] > 0
    fill = np.array([62, 118, 40])
    solid[~mask] = fill
    out = np.dstack([solid, a[..., 3]])
    Image.fromarray(out, "RGBA").save(OUT / "tex" / "T_Leaves.png")


def posters():
    W, H = 256, 384
    A = Image.new("RGB", (W * 4, H * 2), (200, 200, 200))
    rnd = random.Random(5)
    T = [("KONSER", "Cumartesi 21:00", "Haliç Sahnesi"), ("KİRALIK", "DAİRE", "sahibinden"), ("TİYATRO", "Bir Şehir Masalı", "her akşam"), ("KAYIP KEDİ", "sarman • Pamuk", "görenlerin"),
         ("SERGİ", "Boğaz'ın Renkleri", "giriş ücretsiz"), ("HALK PAZARI", "her salı", "meydanda"), ("YÜZME KURSU", "kayıtlar başladı", ""), ("FESTİVAL", "sokak lezzetleri", "Karaköy")]
    for i, (a, b, c) in enumerate(T):
        bg, fg = PAL[rnd.randrange(len(PAL))]
        im = Image.new("RGB", (W, H), bg)
        d = ImageDraw.Draw(im)
        d.rectangle((10, 10, W - 11, H - 11), outline=fg, width=3)
        size = 54
        while d.textlength(a, font=font("impact.ttf", size)) > W - 40:
            size -= 2
        d.text((W / 2, 100), a, font=font("impact.ttf", size), fill=fg, anchor="mm")
        d.ellipse((88, 150, 168, 230), outline=fg, width=4)
        d.text((W / 2, 270), b, font=font("georgiab.ttf", 22), fill=fg, anchor="mm")
        d.text((W / 2, 320), c, font=font("arialbd.ttf", 18), fill=fg, anchor="mm")
        n = np.asarray(im).astype(np.float32) * (0.78 + .18 * np.random.default_rng(i).random((H, W, 1)))
        A.paste(Image.fromarray(n.clip(0, 255).astype(np.uint8)), ((i % 4) * W, (i // 4) * H))
    A.save(OUT / "tex" / "T_Posters.png")


def noise():
    rng = np.random.default_rng(3)
    S = 512
    acc = np.zeros((S, S))
    for o in range(1, 7):
        n = 2 ** (o + 1)
        g = rng.random((n, n))
        t = np.asarray(Image.fromarray((g * 255).astype(np.uint8)).resize((S, S), Image.BICUBIC), float) / 255
        acc += t / 2 ** (o - 1) if False else t * (.5 ** o)
    acc = (acc - acc.min()) / (acc.max() - acc.min())
    # tileable by mirrored blend
    a = acc
    w = np.linspace(0, 1, S)
    wx = np.minimum(w, 1 - w)[None, :] * 2
    wy = np.minimum(w, 1 - w)[:, None] * 2
    b = np.roll(np.roll(a, S // 2, 0), S // 2, 1)
    k = np.clip(wx * wy * 1.6, 0, 1)
    t = a * k + b * (1 - k)
    g2 = rng.random((S, S))
    hi = np.asarray(Image.fromarray((g2 * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2)), float) / 255
    hi = (hi - hi.min()) / (hi.max() - hi.min())
    streak = np.asarray(Image.fromarray((rng.random((S, S // 16)) * 255).astype(np.uint8)).resize((S, S), Image.BICUBIC).filter(ImageFilter.GaussianBlur(2)), float) / 255
    Image.fromarray((np.dstack([t, hi, streak]) * 255).astype(np.uint8)).save(OUT / "tex" / "T_Noise.png")


if __name__ == "__main__":
    (OUT / "tex").mkdir(parents=True, exist_ok=True)
    signs(); flag(); leaves(); posters(); noise()
    print("ok")
