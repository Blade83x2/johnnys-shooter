"""Malt die Airbrush-Schriftzüge für die Figuren -> models/labels.png (wird ins Spiel eingebettet).
Aufruf: python3 models/build_labels.py    Braucht: python3-pil, python3-numpy, python3-scipy"""
import os, math, numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import gaussian_filter as blur, distance_transform_edt as edt, map_coordinates, zoom
HERE = os.path.dirname(os.path.abspath(__file__)); W, SS = 1024, 2; w = W * SS
# Text, Schrift, Farbverlauf der Füllung (oben -> unten), Sprühnebel, Randlinie, Neigung, Bogen
LABELS = [
    ('Johnnys Killa', 'Lobster', [(0, (255, 250, 170)), (.35, (255, 196, 20)), (.62, (255, 92, 10)), (1, (190, 10, 40))], (255, 70, 0), (255, 235, 150), .10, 46),
    ('JohnDEAD', 'RubikWetPaint', [(0, (235, 255, 150)), (.4, (120, 235, 30)), (.75, (20, 140, 40)), (1, (0, 60, 40))], (60, 255, 40), (220, 255, 190), .0, 0),
    ('Krämer inc', 'Knewave', [(0, (40, 90, 190)), (.3, (150, 215, 255)), (.47, (255, 255, 255)), (.5, (40, 30, 50)), (.6, (120, 80, 60)), (.8, (235, 200, 140)), (1, (255, 250, 225))], (40, 150, 255), (235, 248, 255), .12, 30),
    ('Killa Johnny', 'SedgwickAveDisplay', [(0, (120, 255, 255)), (.35, (60, 150, 255)), (.62, (190, 60, 255)), (1, (255, 40, 150))], (255, 30, 170), (255, 215, 250), .06, -34)]
sm = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
def noise(rng, cell, h): n = rng.random((h // cell + 3, w // cell + 3)); return zoom(n, cell, order=1)[:h, :w]
def paint(k, H, lines, font, stops, mist, line, slant, arc):         # lines: eine oder zwei Zeilen
    h = H * SS; yy, xx = np.mgrid[0:h, 0:w].astype(np.float32); two = len(lines) > 1; arc *= .7
    rng = np.random.default_rng(k + 5); rgb = np.zeros((h, w, 3)); al = np.zeros((h, w))
    def over(c, a):                                                 # Farbschicht auftragen
        nonlocal rgb, al
        a = np.clip(a, 0, 1); c = np.asarray(c, float) / 255; c = c if c.ndim == 3 else c[None, None]; rgb = rgb * (1 - a[..., None]) + c * a[..., None]; al = al * (1 - a) + a
    size = 900                                                      # Schrift einpassen
    while True:
        f = ImageFont.truetype(f'{HERE}/fonts/{font}-Regular.ttf', size); bb = [f.getbbox(t) for t in lines]; lead = .80 * max(q[3] - q[1] for q in bb)
        if max(q[2] - q[0] for q in bb) < w * .88 and bb[0][3] - bb[0][1] + lead * (len(lines) - 1) < h * (.80 if two else .66): break
        size -= 6
    u = (xx - w / 2) / (w / 2); bend = arc * (1 - u * u) - arc * .5; ms, vs = [], []
    for q, t in enumerate(lines):
        im = Image.new('L', (w, h)); mid = h * (.49 if two else .46) + (q - (len(lines) - 1) / 2) * lead; ImageDraw.Draw(im).text((w / 2 - (bb[q][0] + bb[q][2]) / 2, mid - (bb[q][1] + bb[q][3]) / 2), t, font=f, fill=255)
        m = map_coordinates(np.asarray(im, np.float32) / 255, [yy + bend, xx + (yy - h / 2) * slant], order=1); ms.append(m); vs.append((yy + bend - mid) / (bb[q][3] - bb[q][1]) + .5)
    M = np.maximum.reduce(ms); V = vs[0] if not two else np.where(edt(ms[0] <= .5) <= edt(ms[1] <= .5), vs[0], vs[1])
    din, dout = edt(M > .5), edt(M <= .5); rows = np.where(M.max(1) > .5)[0]; y0, y1 = rows[0], rows[-1]
    n1, n2 = noise(rng, 48, h), noise(rng, 7, h); edge = np.minimum(np.minimum(xx, w - xx) / 130, np.minimum(yy, h - yy) / 90); fade = sm(0, 1, edge)
    over(mist, sm(.02, .75, blur(sm(60, 0, dout), 46) * (.55 + .9 * n1)) * (.72 + .28 * n2) * .8 * fade)      # farbiger Sprühnebel
    over((8, 6, 14), blur(sm(46, 8, dout), 13) * .92 * fade)                                                 # dunkler Schatten
    t = np.linspace(-1, 1, 500); sx = w / 2 + t * w * .40; sy = min(y1 + 30, h - 44) - 22 * t + 10 * t * t; sw = 15 * np.sqrt(1 - t * t) * (1 - .55 * t)  # Schwung darunter
    s = Image.new('L', (w, h)); ImageDraw.Draw(s).polygon([*zip(sx, sy - sw), *zip(sx[::-1], (sy + sw)[::-1])], fill=255); s = np.asarray(s, np.float32) / 255
    over((8, 6, 14), blur(sm(16, 2, edt(s < .5)), 5) * .9 * fade); over(mist, blur(s, 2.2) * fade); over(line, blur(np.roll(s, -5, 0) * s, 4) * .55 * fade)
    over(line, blur(sm(23, 19, dout), 2) * fade); over((10, 8, 16), blur(sm(14, 11, dout), 1.3))              # Randlinie, schwarze Kontur
    v = np.clip(V + .03 * (n1 - .5), 0, 1); fill = np.stack([np.interp(v, [q[0] for q in stops], [q[1][i] for q in stops]) for i in range(3)], -1)
    over(fill * (.93 + .14 * n2[..., None]), sm(.3, .7, blur(M, .8)))
    D = blur(np.minimum(din, 26), 4); gy, gx = np.gradient(D); L = -(gy * .85 + gx * .5); L = np.where(M > .5, L, 0); ins = sm(.4, .8, blur(M, 1))
    over((20, 0, 30), np.clip(L * -1, 0, 1) * np.exp(-din / 16) * .8 * ins); over((255, 255, 255), np.clip(-L * -1, 0, 1) * np.exp(-din / 13) * .55 * ins)   # plastische Kanten
    over((255, 255, 255), blur(sm(5, 7, din) * sm(14, 11, din) * (np.where(gy > .45, 1., 0)), 1.6) * 1.0 * ins)                                             # Glanzstrich
    dots = np.zeros((h, w))                                          # Farbspritzer
    for _ in range(420):
        a = rng.random() * 6.283; q = rng.normal(0, 1, 2); x, y = w / 2 + q[0] * w * .25, (y0 + y1) / 2 + q[1] * h * .23; r = 1.2 + rng.exponential(1.9)
        if 40 < x < w - 40 and 30 < y < h - 30:
            X0, X1, Y0, Y1 = int(x - 14), int(x + 15), int(y - 14), int(y + 15); dots[Y0:Y1, X0:X1] = np.maximum(dots[Y0:Y1, X0:X1], sm(r + 1.2, r - .8, np.hypot(xx[Y0:Y1, X0:X1] - x, yy[Y0:Y1, X0:X1] - y)))
    over(np.where(n1[..., None] > .5, np.array(line, float), np.array(mist, float)), dots * .85 * (M < .5) * fade)
    ys, xs = np.where((din > 7) & (din < 13) & (gy > .5) & (yy < y0 + (y1 - y0) * .5))                        # Sternblitze auf den Kanten
    for fx in (.16, .55, .86):
        c = np.argmin(abs(xs - w * fx) + (ys - y0) * .8); x, y = xs[c], ys[c]; X, Y = abs(xx - x), abs(yy - y); R = 78 if fx != .55 else 54
        ray = np.exp(-Y / 2.2) * np.clip(1 - X / R, 0, 1) ** 2 + np.exp(-X / 2.2) * np.clip(1 - Y / R, 0, 1) ** 2; X2, Y2 = abs(X - Y), X + Y
        over((255, 255, 255), ray * 1.5 + np.exp(-X2 / 2) * np.clip(1 - Y2 / (R * .7), 0, 1) ** 2 * .7 + np.exp(-(X * X + Y * Y) / 110) + .4 * np.exp(-(X * X + Y * Y) / 900))
    o = np.concatenate([rgb, al[..., None]], -1).reshape(H, SS, W, SS, 4).mean((1, 3)); a = np.maximum(o[..., 3:], 1e-6)
    return Image.fromarray((np.clip(np.concatenate([o[..., :3] / a, o[..., 3:]], -1), 0, 1) * 255 + .5).astype(np.uint8), 'RGBA')
def nike():                                                         # schlichter Schuhaufdruck: vier kräftige, schräge Buchstaben
    L = {'N': [[(0, 0), (.3, 0), (.3, 1), (0, 1)], [(.7, 0), (1, 0), (1, 1), (.7, 1)], [(0, 0), (.32, 0), (1, 1), (.68, 1)]], 'I': [[(0, 0), (.3, 0), (.3, 1), (0, 1)]],
         'K': [[(0, 0), (.3, 0), (.3, 1), (0, 1)], [(.22, .55), (.66, 0), (1.02, 0), (.5, .64)], [(.36, .42), (.6, .3), (1.05, 1), (.69, 1)]], 'E': [[(0, 0), (.3, 0), (.3, 1), (0, 1)]] + [[(0, y), (.86, y), (.86, y + .22), (0, y + .22)] for y in (0, .39, .78)]}
    S = 4; im = Image.new('L', (W * S, 320 * S)); d = ImageDraw.Draw(im); x = 130
    for t, adv in zip('NIKE', (1.17, .47, 1.12, 1)):
        for P in L[t]: d.polygon([((x + u * 205 + (1 - v) * 62) * S, (52 + v * 216) * S) for u, v in P], fill=255)
        x += adv * 205
    a = im.resize((W, 320), Image.LANCZOS); o = Image.new('RGBA', (W, 320), (14, 14, 18, 0)); o.putalpha(a); return o
def balken(text, col, rand=None):                                   # klare Druckbuchstaben aus Balken und Bögen, auf Wunsch mit Rand (Serverschild, Hosenbein)
    S = 4; adv = {'F': 134, 'r': 98, 'e': 152, 'd': 156, 'l': 60, 'i': 60, 'x': 140, 'K': 152, 'n': 150, 'u': 150, 's': 132}; adv = {k: v + 8 * bool(rand) for k, v in adv.items()}; V = max(W, sum(adv[t] for t in text) + 40); im = Image.new('L', (V * S, 320 * S)); d = ImageDraw.Draw(im); H, B, T = 236, 30 if rand else 44, 40; X = H * .68; x = 0       # Höhe, Strichbreite, Oberkante, Höhe der Kleinbuchstaben
    def bar(a, b, c, e): d.rectangle((a * S, (T + b) * S, c * S - 1, (T + e) * S - 1), fill=255)
    def arc(a, r, w0, w1): d.arc((a * S, (T + H - X) * S, (a + r) * S, (T + H) * S), w0, w1, fill=255, width=B * S)
    x = (V - sum(adv[t] for t in text) + 12) / 2
    for t in text:
        if t in 'FliK': bar(x, H - X if t == 'i' else 0, x + B, H)
        if t == 'F': bar(x, 0, x + 122, B); bar(x, 92, x + 106, 92 + B)
        if t == 'i': bar(x, 0, x + B, B)
        if t == 'r': bar(x, H - X, x + B, H); arc(x, 130, 180, 292)
        if t == 'e': arc(x, 140, 40, 360); bar(x + 20, H - X / 2 - B * .32, x + 140, H - X / 2 + B * .36)
        if t == 'd': arc(x, 140, 0, 360); bar(x + 140 - B, 0, x + 140, H)
        if t == 'K':
            for P in (((B - 8, 138), (104, 0), (142, 0), (B - 8, 178)), ((52, 118), (76, 88), (148, H), (110, H))): d.polygon([((x + a) * S, (T + b) * S) for a, b in P], fill=255)
        if t == 'n': bar(x, H - X, x + B, H); arc(x, 136, 180, 360); bar(x + 136 - B, H - X / 2, x + 136, H)
        if t == 'u': bar(x, H - X, x + B, H - X / 2); arc(x, 136, 0, 180); bar(x + 136 - B, H - X, x + 136, H)
        if t == 's':
            h = (X + B - 6) / 2
            for y, w0, w1 in ((H - X, 90, 335), (H - h, 270, 515)): d.arc((x * S, (T + y) * S, (x + 120) * S, (T + y + h) * S), w0, w1, fill=255, width=(B - 6 * (not rand)) * S)
        if t == 'x':
            for p, q in ((0, 128), (128, 0)): h = 26 * (1 if q > p else -1); d.polygon([((x + a) * S, (T + b) * S) for a, b in ((min(p, 128 - 52) if p else 0, H - X), ((52 if not p else 128), H - X), ((128 if q else 52), H), ((76 if q else 0), H))], fill=255)
        x += adv[t]
    a = im.resize((W, 320), Image.LANCZOS)
    if rand: a = Image.new('L', (W, 320)); a.paste(im.crop(im.getbbox()).resize((W - 40, 230), Image.LANCZOS), (20, 45))      # volle Länge, schmales Band
    o = Image.new('RGBA', (W, 320), (*col, 0)); o.putalpha(a)
    if rand:                                                        # Rand: Schrift um 13 Bildpunkte verbreitert und unterlegt
        m = np.asarray(a, np.float32) / 255; r = np.clip(14 - edt(m < .5), 0, 1); al = np.maximum(m, r)[..., None]; c = np.array(rand, np.float32) * (1 - m[..., None]) + np.array(col, np.float32) * m[..., None]
        o = Image.fromarray(np.concatenate([c, al * 255], -1).astype(np.uint8), 'RGBA')
    return o
from concurrent.futures import ProcessPoolExecutor
if __name__ == '__main__':                                          # oben die einzeiligen (320 hoch), darunter die zweizeiligen (768 hoch), zuletzt Schuhaufdruck, Serverschild und Hosenbein
    jobs = [(k, 320, [l[0]], *l[1:]) for k, l in enumerate(LABELS)] + [(k + 9, 768, l[0].replace('nD', 'n D').split(), *l[1:]) for k, l in enumerate(LABELS)]
    with ProcessPoolExecutor(4) as ex: ims = [f.result() for f in [ex.submit(paint, *j) for j in jobs]] + [nike(), balken('FredFlix', (232, 18, 28)), balken('Knuddels', (255, 255, 255), (12, 14, 34))]
    out = Image.new('RGBA', (W, sum(i.height for i in ims))); y = 0
    for i in ims: out.paste(i, (0, y)); y += i.height
    out.save(f'{HERE}/labels.png', optimize=True)
