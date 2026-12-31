"""Malt die Blätter für die Außenkarten: Tannenzweige, Palmwedel, Laub, Gras (je 512×512 mit Transparenz).
Aufruf: python3 models/build_leaves.py   Ergebnis: models/leaves.png (wird ins Spiel eingebettet)"""
import math, os, random
from PIL import Image, ImageDraw
N, K = 512, 3; Z = N * K
random.seed(7)
def mix(a, b, t): return tuple(round(x + (y - x) * t) for x, y in zip(a, b))
def tile(): im = Image.new('RGBA', (Z, Z), (0, 0, 0, 0)); return im, ImageDraw.Draw(im)
def blade(d, x, y, a, l, w, c):                                     # spitzes Blatt oder Nadel
    dx, dy = math.cos(a), math.sin(a); nx, ny = -dy * w, dx * w
    d.polygon([(x - nx * .5, y - ny * .5), (x + dx * l * .35 - nx, y + dy * l * .35 - ny), (x + dx * l, y + dy * l), (x + dx * l * .35 + nx, y + dy * l * .35 + ny), (x + nx * .5, y + ny * .5)], fill=c + (255,))
def fir():
    im, d = tile()
    def twig(x, y, a, l, dep, lum):
        n = int(l / (5.5 * K)); bend = random.uniform(-.25, .25)
        for i in range(n):
            t = i / n; a2 = a + bend * t
            if dep and i % 5 == 3 and t < .85:
                for s in (-1, 1): twig(x, y, a2 + s * random.uniform(.55, .85), l * (1 - t) * .55 + 14 * K, dep - 1, lum * random.uniform(.85, 1.1))
            for s in (-1, 1):
                for _ in range(2):
                    c = mix((22, 48, 26), (96, 140, 72), min(1, max(0, lum * (.25 + .6 * t) + random.uniform(-.15, .2))))
                    blade(d, x, y, a2 + s * random.uniform(.35, 1.0), random.uniform(11, 19) * K * (1 - .35 * t), 1.15 * K, c)
            x += math.cos(a2) * l / n; y += math.sin(a2) * l / n
    for row in range(3):
        for i in range(7 - row):
            twig(Z * (i + .5 + random.uniform(-.2, .2)) / (7 - row), Z * row * .17 - 8 * K, math.pi / 2 + random.uniform(-.2, .2), Z * random.uniform(.42, .6), 1, .45 + row * .22)
    return im
def palm():                                                         # Wedel: Ansatz oben, Spitze unten
    im, d = tile(); n = 62
    for i in range(n):
        t = (i + .5) / n; y = Z * (.03 + .9 * t); w = math.sin(math.pi * min(1, .12 + t * .93)) ** .7
        for s in (-1, 1):
            a = math.pi / 2 - s * (1.25 - .75 * t + random.uniform(-.07, .07)); c = mix((52, 92, 30), (128, 152, 66), min(1, .25 + .5 * random.random() + .25 * t))
            blade(d, Z / 2, y, a, Z * .46 * w * random.uniform(.88, 1.05), 5.5 * K, c)
    d.polygon([(Z / 2 - 7 * K, 0), (Z / 2 + 7 * K, 0), (Z / 2 + K, Z * .96), (Z / 2 - K, Z * .96)], fill=(168, 160, 84, 255))
    return im
def bush():
    im, d = tile(); P = []
    for i in range(1100):
        r = Z * .43 * math.sqrt(random.random()); a = random.uniform(0, 2 * math.pi); P.append((r, a))
    P.sort(key=lambda q: -q[0])
    for k, (r, a) in enumerate(P):
        x, y = Z / 2 + r * math.cos(a), Z / 2 + r * math.sin(a); l = random.uniform(26, 48) * K; t = k / len(P)
        b = a + random.uniform(-.9, .9); c = mix((30, 58, 22), (112, 140, 62), min(1, max(0, .15 + .6 * t + random.uniform(-.2, .2) - .25 * math.sin(a))))
        blade(d, x, y, b, l, l * .2, c); d.line([(x, y), (x + math.cos(b) * l * .85, y + math.sin(b) * l * .85)], fill=mix(c, (190, 205, 120), .35) + (255,), width=K)
    return im
def grass():                                                        # Halme wachsen von unten
    im, d = tile()
    for i in range(150):
        x = Z * random.gauss(.5, .15); h = Z * random.uniform(.35, .95) * (1 - abs(x / Z - .5) * 1.1); ln = (x / Z - .5) * 1.5 + random.uniform(-.25, .25); t0 = random.random(); L = []; R = []
        for k in range(9):
            t = k / 8; px = x + ln * h * .55 * t * t; py = Z - h * t; w = (1 - t) * 3.6 * K + .4; L.append((px - w, py)); R.append((px + w, py))
        d.polygon(L + R[::-1], fill=mix((58, 84, 30), (160, 160, 88), .2 + .7 * t0) + (255,))
    return im
out = Image.new('RGBA', (N * 4, N), (0, 0, 0, 0))
for i, f in enumerate((fir, palm, bush, grass)): out.paste(f().resize((N, N), Image.LANCZOS), (i * N, 0))
out.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'leaves.png'), optimize=True)
