"""Malt die Airbrush-Schriftzüge für die Roboter -> models/labels.png (wird ins Spiel eingebettet).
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
from concurrent.futures import ProcessPoolExecutor
if __name__ == '__main__':                                          # oben die einzeiligen (320 hoch), darunter die zweizeiligen (768 hoch)
    jobs = [(k, 320, [l[0]], *l[1:]) for k, l in enumerate(LABELS)] + [(k + 9, 768, l[0].replace('nD', 'n D').split(), *l[1:]) for k, l in enumerate(LABELS)]
    with ProcessPoolExecutor(4) as ex: ims = [f.result() for f in [ex.submit(paint, *j) for j in jobs]]
    out = Image.new('RGBA', (W, sum(i.height for i in ims))); y = 0
    for i in ims: out.paste(i, (0, y)); y += i.height
    out.save(f'{HERE}/labels.png', optimize=True)
