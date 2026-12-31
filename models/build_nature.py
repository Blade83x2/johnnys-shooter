"""Baut Landschaft und Gebäude der Außenkarten.
Aufruf:  blender --background --python models/build_nature.py
Ergebnis: models/nature.bin (wird ins Spiel eingebettet) und models/landschaft.blend
Einheit: 1 = ein Kartenfeld, eine Spielfigur ist rund 0,9 hoch. x, y = Boden, z = oben.
Wände, Türen und Fenster müssen zu house_shapes() in main.c passen."""
import os
HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, 'build_models.py'), encoding='utf-8').read().split('# ------------------------------------------------------------------ Sturmgewehr')[0])   # gemeinsame Werkzeuge
import random
from mathutils import noise
# Materialarten: 8 Tanne, 9 Palme, 10 Laub, 11 Gras (Blattkarten, Farbe = u, v, Tönung), 12 Fels, 13 Rinde, 14 Lehm, 15 Bretter, 16 Stroh, 17 glatt
MATS.update({'rock': ((.56, .55, .53), 12, (.68, .67, .64)), 'sandrock': ((.80, .58, .38), 12, (.90, .70, .48)), 'bark': ((.46, .36, .27), 13, (.55, .44, .33)), 'log': ((.66, .47, .29), 18, (.74, .56, .36)), 'logend': ((.78, .62, .42), 15, (.84, .70, .50)),
    'palmbark': ((.72, .60, .45), 19, (.7, .6, .46)), 'adobe': ((.86, .68, .48), 14, (.95, .80, .62)), 'adobe2': ((.93, .84, .70), 14, (1, .93, .82)), 'plank': ((.62, .44, .27), 15, (.74, .56, .37)), 'plankd': ((.36, .25, .16), 15, (.48, .35, .24)), 'plankg': ((.55, .52, .47), 15, (.66, .63, .58)),
    'thatch': ((.80, .66, .38), 16, (.88, .75, .48)), 'cactus': ((.27, .44, .20), 17, (.42, .58, .30)), 'bamboo': ((.80, .68, .40), 17, (.88, .78, .5)), 'iron': ((.24, .23, .23), 1, (.45, .42, .40)), 'coconut': ((.35, .22, .12), 17, (.4, .28, .16)), 'bluep': ((.18, .42, .58), 15, (.70, .72, .68)), 'whitep': ((.85, .85, .8), 15, (.6, .5, .4)),
    'moss': ((.34, .42, .20), 12, (.42, .50, .26)), 'lamp': ((1, .78, .40), 5, (1, .78, .40))})
CARDS = {}                                                          # Blattkarten: (4 Punkte, 4 uv, Normale je Punkt, Kachel, Tönung, Verdeckung je Punkt)
def card(part, pts, uvs, tile, tint=.5, nrm=None, ao=(1, 1, 1, 1)):
    P = [Vector(p) for p in pts]; n = (P[1] - P[0]).cross(P[2] - P[0]).normalized()
    CARDS.setdefault(part, []).append((P, uvs, [Vector(q).normalized() for q in nrm] if nrm else [n] * 4, tile, tint, ao)); PARTS.setdefault(part, [])
def rock(part, seed, size, mat='rock', sub=3, flat=.1, rough=.5, top=None, sink=.12):
    bm = bmesh.new(); bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1); o = Vector((seed * 7.3, seed * 3.1, seed * 5.7)); rnd = random.Random(seed)
    planes = [(Vector((rnd.gauss(0, 1), rnd.gauss(0, 1), rnd.gauss(0, .7))).normalized(), rnd.uniform(.62, .85)) for _ in range(11)]
    for v in bm.verts:
        d = v.co.normalized(); r = 1 + rough * .5 * noise.fractal(d * 1.3 + o, 1, 2, 4)
        for n, h in planes:                                         # Bruchflächen: geben dem Stein Kanten
            k = d.dot(n)
            if k > .05: r = min(r, h / k * (1 + .06 * noise.noise(d * 6 + o)))
        q = d * r; v.co = Vector((q.x * size[0], q.y * size[1], (q.z + 1) * .5 * size[2] * 1.12 - sink * size[2]))
        if v.co.z < -.05: v.co.z = -.05
    return add(part, bm, mat)
for i, (n, s) in enumerate((('rock_a', (.56, .52, .98)), ('rock_b', (.6, .5, .8)), ('rock_c', (.5, .56, 1.25)))): rock(n, i + 1, s, 'rock'); rock('sand' + n, i + 11, s, 'sandrock')
for i, (n, s) in enumerate((('cliff_a', (.8, .74, 2.6)), ('cliff_b', (.78, .8, 1.9)))): rock(n, i + 21, s, 'rock', 3, rough=.8); rock('sand' + n, i + 31, s, 'sandrock', 3, rough=.8)
for k in range(3):
    a = k * 2.1; rock('stones', 40 + k, (.11, .09, .12), 'rock', 2); o = PARTS['stones'][-1]; o.location = G((.2 * math.cos(a), .2 * math.sin(a), 0))

def trunk(part, pts, rs, mat, seg=9):
    bm = bmesh.new(); rings = []
    for (x, y, z), r in zip(pts, rs): rings.append([bm.verts.new(G((x + r * math.cos(w), y + r * math.sin(w), z))) for w in [2 * math.pi * i / seg for i in range(seg)]])
    for a, b in zip(rings, rings[1:]):
        for i in range(seg): bm.faces.new((a[i], a[(i + 1) % seg], b[(i + 1) % seg], b[i]))
    bm.faces.new(rings[-1]); return add(part, bm, mat, ang=80)
def fir(part, h, R, z0, layers, seg, seed):                         # Zweige beginnen über Kopfhöhe: Deckung gibt nur der Stamm
    rnd = random.Random(seed); trunk(part, [(0, 0, -.05), (0, 0, .12), (0, 0, h * .5), (0, 0, h * .97)], [.17, .115, .075, .012], 'bark')
    for k in range(layers):
        t = k / layers; z = z0 + (h - z0) * t ** .92; r = R * (1 - t) ** .85 + .1; dz = r * rnd.uniform(.62, .8) + .12; ph = rnd.uniform(0, 7); up = min(h, z + dz); L = []
        for i in range(seg * 2 + 1):
            w = ph + math.pi * i / seg; q = rnd.uniform(.82, 1.12) if i < seg * 2 else L[0][2]; L.append((w, i % 2, q))
        for (a, ua, qa), (b, ub, qb) in zip(L, L[1:]):
            def pt(w, rr, zz): return (rr * math.cos(w), rr * math.sin(w), zz)
            lo = z - .1 * r; tint = rnd.uniform(.36, .6)
            card(part, [pt(a, .02, up), pt(b, .02, up), pt(b, r * qb, lo + (1 - qb) * .3), pt(a, r * qa, lo + (1 - qa) * .3)], [(ua, 0), (ub, 0), (ub, .98), (ua, .98)], 8, tint,
                 [(math.cos(a) * .3, math.sin(a) * .3, .6), (math.cos(b) * .3, math.sin(b) * .3, .6), (math.cos(b), math.sin(b), .55), (math.cos(a), math.sin(a), .55)], (.35, .35, 1, 1))
fir('fir_a', 4.6, 1.12, 1.02, 11, 7, 1); fir('fir_b', 3.6, .85, 1.0, 9, 6, 2); fir('fir_far', 4.4, 1.05, .5, 6, 4, 3)
def palm(part, h, lean, seed):
    rnd = random.Random(seed); n = 9; pts = []; rs = []
    for i in range(n): t = i / (n - 1); pts.append((lean * t ** 2.2, .12 * math.sin(t * 2.5) * lean, -.04 + h * t)); rs.append(.13 - .06 * t + (.05 if i == 0 else 0))
    trunk(part, pts, rs, 'palmbark'); top = Vector(pts[-1])
    for i in range(15):
        w = i * 2.4 + rnd.uniform(-.2, .2); el = 1.0 - 1.25 * (i / 14) + rnd.uniform(-.1, .1); L = rnd.uniform(1.25, 1.6); q = top.copy(); d = Vector((math.cos(w), math.sin(w), 0)); s = Vector((-math.sin(w), math.cos(w), 0)); row = []; m = 6
        for k in range(m + 1):
            t = k / m; e = el - 1.75 * t; row.append((q.copy(), t)); q += (d * math.cos(e) + Vector((0, 0, math.sin(e)))) * L / m
        tint = rnd.uniform(.38, .62)
        for (a, ta), (b, tb) in zip(row, row[1:]):
            for side in (-1, 1):
                def ed(p, t): return p + s * side * .36 + Vector((0, 0, -.13 - .1 * t))
                u = .5 + side * .5; N1 = Vector((0, 0, 1)) + d * .25 + s * side * .35; card(part, [a, b, ed(b, tb), ed(a, ta)], [(.5, ta), (.5, tb), (u, tb), (u, ta)], 9, tint, [N1] * 4, (.6 + .4 * ta, .6 + .4 * tb, 1, 1))
    for i in range(4): ball(part, (top.x + .1 * math.cos(i * 1.6), top.y + .1 * math.sin(i * 1.6), top.z - .09), .062, 'coconut', 10)
palm('palm_a', 2.7, .5, 1); palm('palm_b', 2.1, -.28, 2)
def bush(part, r, h, n, tile, seed, z=0):
    rnd = random.Random(seed)
    for i in range(n):
        a = math.pi * i / n + rnd.uniform(-.2, .2); c, s = math.cos(a), math.sin(a); ox, oy = rnd.uniform(-.12, .12) * r, rnd.uniform(-.12, .12) * r; q = r * rnd.uniform(.85, 1.1); t = rnd.uniform(.38, .62)
        card(part, [(ox - c * q, oy - s * q, z), (ox + c * q, oy + s * q, z), (ox + c * q, oy + s * q, z + h), (ox - c * q, oy - s * q, z + h)], [(0, 1), (1, 1), (1, 0), (0, 0)], tile, t, [(-c * .4, -s * .4, 1), (c * .4, s * .4, 1), (c * .4, s * .4, 1), (-c * .4, -s * .4, 1)], (.45, .45, 1, 1))
bush('grass', .2, .24, 3, 11, 1); bush('grass_b', .3, .36, 4, 11, 2); bush('bush', .36, .5, 5, 10, 3, -.06)
def cactus(part, h, arms):
    def rib(o, ax, l, r):                                           # gerippte Säule mit rundem Ende
        ax = Vector(ax).normalized(); u = ax.orthogonal().normalized(); v = ax.cross(u); bm = bmesh.new(); R = []; seg = 20
        for t, k in [(0, .9), (l * .3, 1), (l * .85, .98), (l * .95, .75), (l, .3)]: R.append([bm.verts.new(G(Vector(o) + ax * t + (u * math.cos(w) + v * math.sin(w)) * r * k * (1 if i % 2 else .8))) for i, w in enumerate([2 * math.pi * i / seg for i in range(seg)])])
        for a, b in zip(R, R[1:]):
            for i in range(seg): bm.faces.new((a[i], a[(i + 1) % seg], b[(i + 1) % seg], b[i]))
        bm.faces.new(R[-1]); add(part, bm, 'cactus')
    rib((0, 0, -.03), (0, 0, 1), h, .13)
    for a, z, l, up in arms:
        c, s = math.cos(a), math.sin(a); rib((0, 0, z), (c, s, .25), l, .075); rib((c * (l - .05), s * (l - .05), z + l * .18), (0, 0, 1), up, .08)
cactus('cactus_a', 1.9, [(.4, .75, .38, .7), (3.3, 1.0, .34, .5)]); cactus('cactus_b', 1.25, [(2, .6, .3, .4)])

# ------------------------------------------------------------------ Gebäude: 3 × 3 Felder, Türen in ±x, Fenster in ±y
D, T, WX, WZ0, WZ1, DZ, WH = .36, .08, .35, .45, .9, 1.05, 1.2       # halbe Türbreite, halbe Wandstärke, halbes Fenster, Brüstung, Sturz, Türhöhe, Wandhöhe
def logx(p, x0, x1, y, z, r=.078): cyl(p, (x0, y, z), (x1, y, z), r, 'log', 9)
def logy(p, x, y0, y1, z, r=.078): cyl(p, (x, y0, z), (x, y1, z), r, 'log', 9)
p = 'cabin'; e = 1.72
for i in range(8):
    z = .075 + .15 * i
    for s in (-1, 1):
        if WZ0 < z < WZ1: logx(p, -e, -WX, s * 1.5, z); logx(p, WX, e, s * 1.5, z)
        else: logx(p, -e, e, s * 1.5, z)
        zz = z + .02
        if zz < DZ: logy(p, s * 1.5, -e, -D, zz); logy(p, s * 1.5, D, e, zz)
        else: logy(p, s * 1.5, -e, e, zz)
for s in (-1, 1):
    for q in (-1, 1): box(p, (s * 1.5 - .1, q * D - .03, 0), (s * 1.5 + .1, q * D + .03, DZ), 'plank', .008); box(p, (q * WX - .03, s * 1.5 - .1, WZ0), (q * WX + .03, s * 1.5 + .1, WZ1), 'plank', .008)
    box(p, (s * 1.5 - .11, -D - .05, DZ - .02), (s * 1.5 + .11, D + .05, DZ + .05), 'plank', .008); box(p, (-WX - .06, s * 1.5 - .13, WZ0 - .04), (WX + .06, s * 1.5 + .13, WZ0), 'plank', .008); box(p, (-WX - .04, s * 1.5 - .1, WZ1), (WX + .04, s * 1.5 + .1, WZ1 + .05), 'plank', .008)
    for q in (-1, 1): box(p, (q * (WX + .22) - .17, s * 1.6, WZ0), (q * (WX + .22) + .17, s * 1.625, WZ1), 'plankd', .006)      # Fensterläden
    prof(p, [(0, 0), (0, 0)] and [(s * 1.46, 1.2), (s * 1.54, 1.2), (s * 1.54, 1.21), (s * 1.46, 1.21)], -1.5, 1.5, 'plank', 0)
    for k in range(11):                                             # Giebelbretter
        y0 = -1.5 + k * 3 / 11; y1 = y0 + 3 / 11 - .012; ym = max(abs(y0), abs(y1)); h0 = 1.2 + (1.5 - abs(y0)) * .56; h1 = 1.2 + (1.5 - abs(y1)) * .56
        bm = bmesh.new(); a = [bm.verts.new(G((s * 1.5 - .02, y, z))) for y, z in ((y0, 1.18), (y1, 1.18), (y1, h1), (y0, h0))]; b = [bm.verts.new(G((s * 1.5 + .02, y, z))) for y, z in ((y0, 1.18), (y1, 1.18), (y1, h1), (y0, h0))]
        bm.faces.new(a); bm.faces.new(b[::-1]); [bm.faces.new((a[i], b[i], b[(i + 1) % 4], a[(i + 1) % 4])) for i in range(4)]; add(p, bm, 'plank')
    for k in range(9):                                              # Schindelreihen
        t0, t1 = k / 9, (k + 1.25) / 9; ya, yb = 1.92 * (1 - t0), 1.92 * max(0, 1 - t1); za, zb_ = 2.1 - ya * .56, 2.1 - yb * .56; bm = bmesh.new()
        pr = [(ya, za + .035), (yb, zb_ + .02), (yb, zb_ - .012), (ya, za - .005)]; a = [bm.verts.new(G((-1.85, s * y, z))) for y, z in pr]; b = [bm.verts.new(G((1.85, s * y, z))) for y, z in pr]
        bm.faces.new(a); bm.faces.new(b[::-1]); [bm.faces.new((a[i], b[i], b[(i + 1) % 4], a[(i + 1) % 4])) for i in range(4)]; add(p, bm, 'plankd')
cyl(p, (-1.86, 0, 2.11), (1.86, 0, 2.11), .05, 'log', 8); [cyl(p, (x, -1.5, 1.24), (x, 1.5, 1.24), .055, 'log', 8) for x in (-.75, .75)]
box(p, (.55, .35, 1.6), (.9, .7, 2.45), 'rock', .03); box(p, (.51, .31, 2.42), (.94, .74, 2.5), 'rock', .02)
cyl(p, (0, 0, 1.24), (0, 0, 1.9), .008, 'iron', 6); box(p, (-.05, -.05, 1.1), (.05, .05, 1.2), 'lamp', .01); box(p, (-.06, -.06, 1.2), (.06, .06, 1.24), 'iron', .01); box(p, (-1.42, -1.42, -.03), (1.42, 1.42, .012), 'plankg', 0)

p = 'adobe'; o = 1.5 + T; i_ = 1.5 - T
for s in (-1, 1):
    for q in (-1, 1): box(p, (s * i_, q * D, -.05), (s * o, q * o, WH), 'adobe', .012); box(p, (q * WX, s * i_, -.05), (q * i_, s * o, WH), 'adobe', .012)
    box(p, (s * i_, -D - .02, DZ), (s * o, D + .02, WH), 'adobe', .01); box(p, (-WX - .02, s * i_, -.05), (WX + .02, s * o, WZ0), 'adobe', .012); box(p, (-WX - .02, s * i_, WZ1), (WX + .02, s * o, WH), 'adobe', .012)
    box(p, (s * (i_ - .015), -D - .1, DZ - .045), (s * (o + .02), D + .1, DZ + .02), 'plankd', .008); box(p, (-WX - .08, s * (i_ - .015), WZ1 - .02), (WX + .08, s * (o + .02), WZ1 + .04), 'plankd', .008)
    for k in range(5): cyl(p, (-1.2 + k * .6, s * 1.35, 1.27), (-1.2 + k * .6, s * 1.78, 1.27), .035, 'log', 8)
    box(p, (s * 1.44, -o - .02, WH), (s * (o + .03), o + .02, 1.5), 'adobe', .03, seg=3); box(p, (-o - .02, s * 1.44, WH), (o + .02, s * (o + .03), 1.5), 'adobe', .03, seg=3)
    for k in (-1, 1): box(p, (s * 1.42, k * 1.42, 1.46), (s * 1.64, k * 1.64, 1.64), 'adobe2', .03, seg=2)
box(p, (-1.5, -1.5, WH), (1.5, 1.5, WH + .08), 'adobe', 0)
bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=28, v_segments=14, radius=1); bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < -.01], context='VERTS'); bmesh.ops.transform(bm, matrix=Matrix.Translation((0, 0, WH + .06)) @ Matrix.Diagonal((1.05, 1.05, .82, 1)), verts=bm.verts); add(p, bm, 'adobe2')
cyl(p, (0, 0, 2.05), (0, 0, 2.3), .02, 'brass', 8); ball(p, (0, 0, 2.18), .05, 'brass', 10); box(p, (-.05, -.05, 1.08), (.05, .05, 1.16), 'lamp', .01); box(p, (-1.42, -1.42, -.03), (1.42, 1.42, .01), 'adobe', 0)

p = 'hut'; rnd = random.Random(4)
def pole(x, y, z0, z1, r=.041): cyl(p, (x, y, z0), (x, y, z1), r * rnd.uniform(.9, 1.08), 'bamboo', 6)
n = 34
for s in (-1, 1):
    for k in range(n):
        t = -1.5 + 3 * (k + .5) / n; z1 = WH + rnd.uniform(-.02, .04)
        if abs(t) > D: pole(s * 1.5, t, 0, z1)
        else: pole(s * 1.5, t, DZ, z1)
        if abs(t) > WX: pole(t, s * 1.5, 0, z1)
        else: pole(t, s * 1.5, 0, WZ0); pole(t, s * 1.5, WZ1, z1)
    for q in (-1, 1): cyl(p, (s * 1.5, q * 1.5, -.03), (s * 1.5, q * 1.5, 1.32), .085, 'palmbark', 9); cyl(p, (s * 1.5, q * D, 0), (s * 1.5, q * D, WH), .05, 'log', 8)
    for z in (.25, 1.12):
        for side in (-1, 1): cyl(p, (-1.55, s * 1.5 + side * .055, z), (1.55, s * 1.5 + side * .055, z), .02, 'log', 6)
    box(p, (-WX - .05, s * 1.5 - .1, WZ0 - .03), (WX + .05, s * 1.5 + .1, WZ0), 'plankg', .006); box(p, (-WX - .05, s * 1.5 - .07, WZ1), (WX + .05, s * 1.5 + .07, WZ1 + .04), 'plankg', .006); box(p, (s * 1.5 - .07, -D - .05, DZ - .02), (s * 1.5 + .07, D + .05, DZ + .04), 'plankg', .006)
for k, (r0, z0, r1, z1) in enumerate(((2.05, 1.14, 1.3, 1.72), (1.5, 1.52, .72, 2.12), (.92, 1.92, .04, 2.62))):   # Strohdach in drei Stufen
    bm = bmesh.new(); C = ((-1, -1), (1, -1), (1, 1), (-1, 1)); a = [bm.verts.new(G((x * r0, y * r0, z0))) for x, y in C]; b = [bm.verts.new(G((x * r1, y * r1, z1))) for x, y in C]; a2 = [bm.verts.new(G((x * (r0 - .06), y * (r0 - .06), z0 - .05))) for x, y in C]; b2 = [bm.verts.new(G((x * max(.02, r1 - .06), y * max(.02, r1 - .06), z1 - .1))) for x, y in C]
    for i in range(4): j = (i + 1) % 4; bm.faces.new((a[i], a[j], b[j], b[i])); bm.faces.new((a2[i], b2[i], b2[j], a2[j])); bm.faces.new((a[i], a2[i], a2[j], a[j]))
    bm.faces.new(b); bm.faces.new(b2); add(p, bm, 'thatch')
    for i in range(4):
        (x0, y0), (x1, y1) = C[i], C[(i + 1) % 4]; m = 4 - k; nx, ny = (x0 + x1) / 2, (y0 + y1) / 2
        for q in range(m):                                          # ausgefranste Traufe
            A = [r0 * (u0 + (u1 - u0) * t) for t in (q / m, (q + 1) / m) for u0, u1 in ((x0, x1), (y0, y1))]; card(p, [(A[0], A[1], z0 + .03), (A[2], A[3], z0 + .03), (A[2] + nx * .1, A[3] + ny * .1, z0 - .2), (A[0] + nx * .1, A[1] + ny * .1, z0 - .2)], [(q % 2, 1), (1 - q % 2, 1), (1 - q % 2, .42), (q % 2, .42)], 11, .8, [(nx, ny, .6)] * 4, (1, 1, .8, .8))
box(p, (-1.42, -1.42, -.03), (1.42, 1.42, .015), 'plankg', 0); box(p, (-.05, -.05, 1.1), (.05, .05, 1.2), 'lamp', .01); cyl(p, (0, 0, 1.2), (0, 0, 1.7), .008, 'iron', 6)

# ------------------------------------------------------------------ Deckung und Kleinteile
def crate(p, w, h, m):
    k = .035; box(p, (-w + .02, -w + .02, .02), (w - .02, w - .02, h - .02), m, .004)
    for a in (-1, 1):
        for b in (-1, 1): box(p, (a * w - a * k * 2, b * w - b * k * 2, 0), (a * w, b * w, h), 'plankd', .006); box(p, (-w, a * w - a * k * 1.2, (0, h - 2 * k)[b > 0]), (w, a * (w + .004), (2 * k, h + .004)[b > 0]), 'plankd', .006); box(p, (a * w - a * k * 1.2, -w, (0, h - 2 * k)[b > 0]), (a * (w + .004), w, (2 * k, h + .004)[b > 0]), 'plankd', .006)
crate('crate', .4, .76, 'plank'); crate('crate_s', .3, .36, 'plank')
p = 'barrel'; lathe(p, (0, 0, 0), (0, 0, 1), [(0, .17), (.18, .215), (.36, .17), (.355, .15), (.335, .15)], 'plankd', 18); [lathe(p, (0, 0, z), (0, 0, 1), [(0, r), (.03, r + .003)], 'iron', 18) for z, r in ((.03, .182), (.12, .207), (.24, .205), (.32, .184))]
p = 'woodpile'
for z in range(6):
    for k in range(5 - z % 2): y = (k - (4 - z % 2) / 2) * .165; c = (0, y, .075 + z * .125); r = random.Random(z * 9 + k); cyl(p, (-.38 + r.uniform(-.03, .03), y, c[2]), (.38 + r.uniform(-.03, .03), y, c[2]), .08, 'log', 9); [cyl(p, (sx * .38, y, c[2]), (sx * (.415), y, c[2]), .074, 'logend', 9) for sx in (-1, 1)]
p = 'fallen'; cyl(p, (-.46, 0, .15), (.46, .05, .16), .17, 'bark', 12, r2=.15); [cyl(p, (sx * .46, .025 + sx * .025, .155), (sx * .475, .025 + sx * .025, .155), .14, 'logend', 12) for sx in (-1, 1)]; cyl(p, (.1, 0, .2), (.18, .1, .42), .035, 'bark', 7, r2=.02)
p = 'stump'; trunk(p, [(0, 0, -.03), (0, 0, .08), (0, 0, .32)], [.28, .2, .18], 'bark', 12); cyl(p, (0, 0, .31), (0, 0, .335), .172, 'logend', 14)
p = 'ruin'; rnd = random.Random(6)
for z in range(5):
    q = .5 - .012 * z; box(p, (-q, -q, -.03 + z * .27), (q * rnd.uniform(.0, .3) - .01, q, .235 + z * .27), 'sandrock', .02, seg=2); box(p, (q * .02, -q, -.03 + z * .27), (q, q * rnd.uniform(.5, 1), .235 + z * .27 - (.1 if z == 4 else 0)), 'sandrock', .02, seg=2)
p = 'jar'; lathe(p, (0, 0, 0), (0, 0, 1), [(0, .09), (.1, .165), (.2, .175), (.3, .11), (.33, .08), (.36, .1), (.355, .075), (.3, .06)], 'adobe', 18)
p = 'boat'; bm = bmesh.new(); R = []
for k in range(9):
    t = k / 8 * 2 - 1; w = .25 * (1 - abs(t) ** 2.6) + .012; zk = .03 + .1 * t * t; h = .27 + .1 * t * t; R.append([bm.verts.new(G((t * .62, y * w, z))) for y, z in ((-1, h), (-.8, zk + .08), (0, zk), (.8, zk + .08), (1, h), (.86, h), (.66, zk + .1), (0, zk + .04), (-.66, zk + .1), (-.86, h))])
for a, b in zip(R, R[1:]):
    for i in range(10): bm.faces.new((a[i], a[(i + 1) % 10], b[(i + 1) % 10], b[i]))
bm.faces.new(R[0]); bm.faces.new(R[-1]); add(p, bm, 'bluep'); box(p, (-.22, -.2, .2), (-.1, .2, .225), 'plankg', .004); box(p, (.16, -.2, .2), (.28, .2, .225), 'plankg', .004)

# ------------------------------------------------------------------ Auswerten und Export (Format wie models.bin)
bpy.context.view_layer.update(); dg = bpy.context.evaluated_depsgraph_get(); DIRS = []
for i in range(32): z = 1 - (i + .5) / 32; a = i * 2.39996; r = math.sqrt(1 - z * z); DIRS.append(Vector((r * math.cos(a), r * math.sin(a), z)))
def pk(co, no, art, c, ao): return struct.pack('<3f3bB4B', *co, *[max(-127, min(127, round(x * 127))) for x in no], art, *[max(0, min(255, round(255 * x))) for x in c], max(0, min(255, round(255 * ao))))
out = []; total = 0
for n, obs in PARTS.items():
    T = []; loose = n in ('rock_a', 'rock_b', 'rock_c', 'sandrock_a', 'sandrock_b', 'sandrock_c', 'cliff_a', 'cliff_b', 'sandcliff_a', 'sandcliff_b', 'stones'); lim = .45 if loose else .6
    for o in obs:
        e = o.evaluated_get(dg); me = e.to_mesh(); M = o.matrix_world; me.calc_loop_triangles(); names = [s.material.name for s in o.material_slots]; vf = [[] for _ in me.vertices]; nf = {}
        for q in me.polygons:
            nf[q.index] = (q.normal.copy(), q.area)
            for v in q.vertices: vf[v].append(q.index)
        for t in me.loop_triangles:
            N = nf[t.polygon_index][0]; vs = []
            for v in t.vertices:
                a = Vector((0, 0, 0))
                for g in vf[v]:
                    if nf[g][0].dot(N) > lim: a += nf[g][0] * nf[g][1]
                vs.append((M @ me.vertices[v].co, a.normalized() if a.length > 1e-12 else N))
            T.append((vs, names[min(me.polygons[t.polygon_index].material_index, len(names) - 1)]))
        e.to_mesh_clear()
    vv = [q[0] for vs, _ in T for q in vs] + [G(v) for v in ((-6, -6, -.02), (6, -6, -.02), (0, 9, -.02))]; bvh = BVHTree.FromPolygons(vv, [(i, i + 1, i + 2) for i in range(0, len(vv), 3)]); rad = .5 if n in ('cabin', 'adobe', 'hut') else .3; index = {}; verts = []; idx = []
    for vs, mat in T:
        base = mat[:-5] if mat.endswith('_edge') else mat; col, art, edge = MATS[base]; c = edge if mat.endswith('_edge') else col; tr = []
        for co, no in vs:
            k = (*[round(x * 1e4) for x in co], *[round(x * 40) for x in no], mat)
            if k not in index:
                X = no.orthogonal().normalized(); B = no.cross(X); hit = w = 0
                for d in DIRS:
                    h = bvh.ray_cast(co + no * .004, X * d.x + B * d.y + no * d.z, rad); w += d.z
                    if h[0] is not None: hit += d.z * (1 - h[3] / rad)
                index[k] = len(verts); verts.append(pk((co.x, -co.y, co.z), (no.x, -no.y, no.z), art, c, 1 if art == 5 else max(.2, 1 - 1.05 * hit / w)))
            tr.append(index[k])
        idx += [tr[0], tr[2], tr[1]]
    for P, uv, N, tile_, tint, ao in CARDS.get(n, []):
        b = len(verts); verts += [pk(P[i], N[i], tile_, (uv[i][0], uv[i][1], tint), ao[i]) for i in range(4)]; idx += [b, b + 1, b + 2, b, b + 2, b + 3]
    out.append((n, verts, idx)); total += len(idx) // 3; print(f'{n:14s} {len(verts):6d} Punkte {len(idx)//3:6d} Dreiecke')
with open(os.path.join(HERE, 'nature.bin'), 'wb') as f:
    f.write(struct.pack('<4sI', b'JSM1', len(out)))
    for n, v, i in out: f.write(struct.pack('<16sII', n.encode(), len(v), len(i))); f.write(b''.join(v)); f.write(struct.pack(f'<{len(i)}I', *i))
print('Gesamt', total, 'Dreiecke')
# Übersicht: alles nebeneinander (die Blätter malt erst das Spiel, hier sind sie einfache Flächen)
for k, (n, obs) in enumerate(PARTS.items()):
    if n in CARDS:
        bm = bmesh.new()
        for P, *_ in CARDS[n]: bm.faces.new([bm.verts.new(G(q)) for q in P])
        obs.append(add(n, bm, 'cactus'))
    for o in obs: o.location += Vector((k % 7 * 4.5, k // 7 * 4.5, 0))
bpy.context.preferences.filepaths.save_version = 0; bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, 'landschaft.blend'), compress=True)
