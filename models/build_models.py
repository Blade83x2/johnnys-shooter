"""Baut alle 3D-Modelle für Johnnys Shooter.
Aufruf:  blender --background --python models/build_models.py
Ergebnis: models/models.bin (wird ins Spiel eingebettet) und models/johnnys_shooter.blend
Koordinaten wie im Spiel: x = vorn, y = rechts, z = oben."""
import bpy, bmesh, math, os, struct, sys
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
HERE = os.path.dirname(os.path.abspath(__file__))
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

# Materialarten im Spiel: 0 Lack, 1 blankes Metall, 2 Gummi/Stoff, 3 Teamfarbe, 4 Augenfarbe (leuchtet), 5 leuchtet, 6 Holz, 7 Glas, 20 Haut und glatter Stoff, 21 glatter Lack
MATS = {  # Name: (Farbe, Art, Farbe abgenutzter Kanten)
    'gun':    ((.17, .18, .20), 0, (.42, .43, .46)), 'gun2':  ((.26, .27, .30), 1, (.55, .56, .60)), 'steel': ((.55, .57, .62), 1, (.80, .82, .86)),
    'poly':   ((.12, .125, .13), 2, (.21, .215, .22)), 'rubber': ((.07, .07, .075), 2, (.12, .12, .125)), 'tan': ((.46, .37, .25), 0, (.62, .53, .40)),
    'olive':  ((.24, .29, .17), 0, (.42, .46, .33)), 'wood': ((.40, .20, .085), 6, (.55, .32, .16)), 'brass': ((.80, .58, .22), 1, (.95, .78, .42)),
    'red':    ((.62, .08, .05), 0, (.75, .20, .15)), 'cyan': ((.15, .85, 1), 5, (.15, .85, 1)), 'green': ((.3, 1, .4), 5, (.3, 1, .4)), 'orange': ((1, .5, .1), 5, (1, .5, .1)), 'redl': ((1, .12, .06), 5, (1, .12, .06)),
    'glass':  ((.10, .22, .42), 7, (.10, .22, .42)), 'armor': ((.30, .33, .37), 0, (.58, .61, .65)), 'hazard': ((.92, .68, .08), 0, (.95, .8, .35)), 'carbon': ((.085, .095, .115), 0, (.26, .29, .34)), 'bone': ((.76, .71, .58), 0, (.88, .84, .72)), 'tooth': ((.88, .85, .74), 0, (.93, .9, .8)),
    'cloth2': ((.115, .10, .13), 2, (.18, .16, .2)), 'tin': ((.60, .64, .67), 1, (.82, .85, .88)),
    'glove': ((.10, .105, .11), 2, (.15, .15, .15)), 'cloth': ((.23, .28, .20), 2, (.28, .33, .25)), 'strap': ((.15, .15, .14), 2, (.2, .2, .2)),
    'white':  ((.60, .62, .65), 0, (.82, .83, .85)), 'dark': ((.13, .14, .16), 1, (.34, .35, .38)), 'team': ((1, 1, 1), 3, (1, 1, 1)), 'eye': ((1, 1, 1), 4, (1, 1, 1)),
    'c4':     ((.70, .62, .44), 2, (.78, .71, .54)), 'black': ((.03, .03, .035), 2, (.05, .05, .05)), 'wire1': ((.75, .08, .06), 0, (.75, .08, .06)), 'wire2': ((.1, .25, .75), 0, (.1, .25, .75)), 'wire3': ((.85, .7, .1), 0, (.85, .7, .1)),
    # Figuren: Haut, Haare, Fell, Kleidung
    'skin': ((.86, .62, .48), 20), 'hut': ((.36, .205, .10), 20), 'hut2': ((.15, .085, .045), 20), 'naht': ((.80, .52, .22), 20), 'dose': ((.05, .42, .17), 21), 'dose2': ((.90, .66, .12), 21), 'schirm': ((.10, .16, .42), 5), 'appg': ((.25, .85, .35), 5), 'appw': ((.92, .94, 1), 5), 'appd': ((.22, .30, .58), 5), 'blond': ((.235, .16, .095), 20), 'blond2': ((.43, .31, .17), 20), 'bart': ((.085, .085, .095), 20), 'bart2': ((.38, .39, .41), 20), 'silber': ((.74, .75, .78), 20), 'silberm': ((.50, .52, .56), 1), 'goldm': ((.66, .42, .11), 1), 'skinm': ((.60, .385, .245), 20), 'team2': ((.36, .36, .36), 3), 'dhl': ((1, .80, .02), 20), 'dhl2': ((.82, .03, .07), 20), 'jog': ((.70, .59, .43), 20), 'jog2': ((.50, .40, .27), 20), 'team1': ((.66, .66, .66), 3), 'faxe': ((.76, .05, .07), 21), 'smile': ((1, .84, .08), 21), 'skin2': ((.80, .56, .42), 20), 'skin3': ((.72, .48, .34), 20), 'zombie': ((.50, .64, .40), 20), 'lip': ((.58, .22, .20), 20), 'gore': ((.38, .04, .05), 20), 'bruise': ((.30, .28, .30), 20),
    'hair1': ((.30, .17, .09), 20), 'hair2': ((.15, .11, .09), 20), 'hair3': ((.17, .15, .19), 20), 'hair4': ((.26, .17, .11), 20), 'dread': ((.44, .28, .15), 20), 'grey': ((.55, .56, .58), 20),
    'fur': ((.88, .50, .18), 20), 'fur2': ((.52, .24, .08), 20), 'cream': ((.94, .88, .76), 20), 'catw': ((.88, .93, .55), 21), 'yell': ((.82, .78, .48), 21), 'pinkw': ((.95, .66, .64), 21),
    'pink': ((.97, .56, .70), 20), 'pink2': ((.86, .20, .47), 21), 'pink3': ((1, .74, .84), 20), 'egg': ((.95, .93, .87), 20), 'beak': ((.96, .62, .10), 21), 'comb': ((.84, .09, .08), 20), 'gold': ((.98, .70, .16), 21), 'sun': ((1, .85, .2), 5),
    'denim': ((.16, .27, .48), 20), 'denim2': ((.23, .36, .60), 20), 'leather': ((.34, .20, .11), 21), 'vest': ((.20, .22, .15), 20), 'navy': ((.12, .15, .25), 20), 'dark2': ((.15, .14, .17), 20), 'lapel': ((.09, .10, .13), 20), 'shirt': ((.93, .93, .95), 20), 'polish': ((.05, .045, .05), 21),
    'refl': ((.86, .88, .86), 1), 'pv': ((.05, .11, .36), 7), 'alu': ((.72, .74, .77), 1), 'cable': ((.95, .42, .05), 21), 'case': ((.42, .22, .10), 21), 'hemp': ((.70, .58, .38), 20), 'shell': ((.78, .52, .28), 21), 'shell2': ((.45, .24, .12), 21),
    'leaf': ((.30, .85, .28), 20), 'rgreen': ((.10, .52, .18), 20), 'ryel': ((.96, .78, .12), 20), 'rred': ((.78, .10, .10), 20),
}
MATS = {k: v if len(v) == 3 else (*v, v[0]) for k, v in MATS.items()}      # ohne Angabe: Kanten nicht abgenutzt
def material(name):
    m = bpy.data.materials.get(name)
    if m: return m
    base = name[:-5] if name.endswith('_edge') else name
    col, art, edge = MATS[base]; c = edge if name.endswith('_edge') else col
    m = bpy.data.materials.new(name); m.use_nodes = True; m.diffuse_color = (*c, 1)
    b = m.node_tree.nodes['Principled BSDF']; lin = [x ** 2.2 for x in c]
    show = {3: (.7, .12, .03), 4: (.05, .6, 1)}.get(art, lin)
    b.inputs['Base Color'].default_value = (*show, 1); b.inputs['Metallic'].default_value = {1: .9, 7: .3}.get(art, 0)
    b.inputs['Roughness'].default_value = {0: .45, 1: .32, 2: .8, 3: .35, 6: .5, 7: .05}.get(art, .4)
    if art in (4, 5): b.inputs['Emission Color'].default_value = (*show, 1); b.inputs['Emission Strength'].default_value = 4
    return m
PARTS = {}
def G(p): return Vector((p[0], -p[1], p[2]))                       # Spiel -> Blender
def add(part, bm, mat, bev=0, seg=2, ang=32):
    if part.endswith('_head'): bmesh.ops.translate(bm, vec=(0, 0, -.02), verts=bm.verts)      # kurzer Hals
    bm.normal_update(); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(part); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(f'{part}.{mat}', me); me.materials.append(material(mat)); me.materials.append(material(mat + '_edge'))
    col = bpy.data.collections.get(part)
    if not col: col = bpy.data.collections.new(part); scene.collection.children.link(col)
    col.objects.link(o); PARTS.setdefault(part, []).append(o)
    if bev:
        m = o.modifiers.new('Fase', 'BEVEL'); m.width = bev; m.segments = seg; m.limit_method = 'ANGLE'; m.angle_limit = math.radians(ang); m.material = 1; m.use_clamp_overlap = True
    return o
def box(part, a, b, mat, bev=.003, my=False, seg=1, rot=None):
    out = []
    for s in ((1, -1) if my else (1,)):
        bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1)
        c = [(a[i] + b[i]) / 2 for i in range(3)]; d = [abs(b[i] - a[i]) for i in range(3)]
        M = Matrix.Diagonal((*d, 1))
        if rot: M = Matrix.Rotation(rot[1], 4, rot[0]) @ M
        bmesh.ops.transform(bm, matrix=Matrix.Translation(G((c[0], c[1] * s, c[2]))) @ M, verts=bm.verts); out.append(add(part, bm, mat, bev, seg))
    return out[0]
def prof(part, pts, y0, y1, mat, bev=.004, seg=2, my=False):       # Seitenprofil (x, z), in y extrudiert
    out = []
    for s in ((1, -1) if my else (1,)):
        bm = bmesh.new(); a = [bm.verts.new(G((x, y0 * s, z))) for x, z in pts]; b = [bm.verts.new(G((x, y1 * s, z))) for x, z in pts]; n = len(pts)
        bm.faces.new(a); bm.faces.new(b[::-1])
        for i in range(n): bm.faces.new((a[i], b[i], b[(i + 1) % n], a[(i + 1) % n]))
        out.append(add(part, bm, mat, bev, seg))
    return out[0]
def lathe(part, o, axis, rs, mat, seg=20, bev=0, my=False, phase=0):   # Drehteil: rs = [(Strecke, Radius)]
    ax = Vector(axis).normalized(); u = ax.orthogonal().normalized(); v = ax.cross(u); out = []
    for s in ((1, -1) if my else (1,)):
        bm = bmesh.new(); rings = []
        for t, r in rs:
            rings.append([bm.verts.new(G([c * (s if k == 1 else 1) for k, c in enumerate(Vector(o) + ax * t + (u * math.cos(w) + v * math.sin(w)) * max(r, 1e-5))])) for w in [2 * math.pi * (i + phase) / seg for i in range(seg)]])
        for a, b in zip(rings, rings[1:]):
            for i in range(seg): bm.faces.new((a[i], a[(i + 1) % seg], b[(i + 1) % seg], b[i]))
        bm.faces.new(rings[0]); bm.faces.new(rings[-1]); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=2e-5)
        out.append(add(part, bm, mat, bev, 1))
    return out[0]
def cyl(part, a, b, r, mat, seg=16, bev=0, my=False, r2=None):
    d = Vector(b) - Vector(a); return lathe(part, a, d, [(0, r), (d.length, r2 if r2 is not None else r)], mat, seg, bev, my)
def ball(part, c, r, mat, seg=16, sc=(1, 1, 1), my=False):
    for s in ((1, -1) if my else (1,)):
        bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=seg // 2, radius=r)
        bmesh.ops.transform(bm, matrix=Matrix.Translation(G((c[0], c[1] * s, c[2]))) @ Matrix.Diagonal((*sc, 1)), verts=bm.verts); o = add(part, bm, mat)
    return o
def tube(part, pts, r, mat, res=5, my=False):                      # weiches Rohr durch Punkte (Kabel, Bügel)
    for s in ((1, -1) if my else (1,)):
        P = [Vector((p[0], p[1] * s, p[2])) for p in pts]; Q = []
        for i in range(len(P) - 1):
            p0, p1, p2, p3 = P[max(i - 1, 0)], P[i], P[i + 1], P[min(i + 2, len(P) - 1)]
            for k in range(res):
                t = k / res; Q.append(.5 * ((2 * p1) + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3))
        Q.append(P[-1]); bm = bmesh.new(); rings = []; ref = Vector((.31, .52, .8))
        for i, q in enumerate(Q):
            d = (Q[min(i + 1, len(Q) - 1)] - Q[max(i - 1, 0)]).normalized(); u = d.cross(ref).normalized(); v = d.cross(u)
            rings.append([bm.verts.new(G(q + (u * math.cos(w) + v * math.sin(w)) * r)) for w in [2 * math.pi * k / 8 for k in range(8)]])
        for a, b in zip(rings, rings[1:]):
            for i in range(8): bm.faces.new((a[i], a[(i + 1) % 8], b[(i + 1) % 8], b[i]))
        bm.faces.new(rings[0]); bm.faces.new(rings[-1]); o = add(part, bm, mat)
    return o
def loft(part, secs, mat, bev=.006, seg=2, c=.3, my=0):            # Körper aus Querschnitten: (z, x hinten, x vorn, y halb), Ecken um c gebrochen
    for s in ((1, -1) if my else (1,)):
        bm = bmesh.new(); rings = []
        for z, xb, xf, hy in secs:
            k = min(xf - xb, 2 * hy) * c * .5
            P = [(xf, hy - k), (xf - k, hy), (xb + k, hy), (xb, hy - k), (xb, -hy + k), (xb + k, -hy), (xf - k, -hy), (xf, -hy + k)]
            rings.append([bm.verts.new(G((x, (y + my) * s, z))) for x, y in P])
        for a, b in zip(rings, rings[1:]):
            for i in range(8): bm.faces.new((a[i], a[(i + 1) % 8], b[(i + 1) % 8], b[i]))
        bm.faces.new(rings[0]); bm.faces.new(rings[-1]); o = add(part, bm, mat, bev, seg, 25)
    return o
def cut(o, *boxes):                                                 # Ausschnitte (boolesch), vor der Fase
    for a, b in boxes:
        q = box('_cut', a, b, 'black', 0); q.hide_render = True; q.hide_set(True) if q.name in bpy.context.view_layer.objects else None
        m = o.modifiers.new('Schnitt', 'BOOLEAN'); m.object = q; m.operation = 'DIFFERENCE'; m.solver = 'EXACT'
        o.modifiers.move(len(o.modifiers) - 1, 0)
def screw(part, x, y, z, r=.0045, my=True):
    lathe(part, (x, y, z), (0, 1, 0), [(0, r), (.0022, r), (.003, r * .75), (.003, r * .45), (.0015, r * .4)], 'steel', 10, my=my)
def rail(part, x0, x1, z, hw=.0105, mat='gun'):
    box(part, (x0, -hw * .75, z), (x1, hw * .75, z + .005), mat, .001); n = int((x1 - x0) / .0135)
    for i in range(n): box(part, (x0 + i * .0135 + .002, -hw, z + .004), (x0 + i * .0135 + .0095, hw, z + .0105), mat, .0012)
def trigger(part, x, z, d=.055, h=.034):
    tube(part, [(x, 0, z), (x + .004, 0, z - h * .8), (x + .018, 0, z - h), (x + d - .012, 0, z - h), (x + d, 0, z - h * .7), (x + d + .002, 0, z)], .0032, 'gun')
    prof(part, [(x + .022, z + .002), (x + .032, z + .002), (x + .029, z - .012), (x + .034, z - .024), (x + .028, z - .024), (x + .022, z - .012)], -.0035, .0035, 'steel', .0012, 1)
def grip(part, x, z, mat='rubber', l=.12, w=.0165):
    prof(part, [(x, z), (x + .05, z), (x + .044, z - .03), (x + .036, z - .045), (x + .034, z - .06), (x + .02, z - l), (x - .03, z - l + .012), (x - .012, z - .055), (x - .012, z - .02)], -w, w, mat, .007, 3)
    for i in range(6): box(part, (x - .012 - i * .0025, -w - .0012, z - .05 - i * .0095), (x + .026 - i * .0028, w + .0012, z - .045 - i * .0095), 'poly', .001)
    prof(part, [(x - .031, z - l + .013), (x + .021, z - l + .001), (x + .02, z - l - .006), (x - .033, z - l + .006)], -w - .001, w + .001, 'gun', .002, 1)

# ------------------------------------------------------------------ Sturmgewehr
p = 'rifle'
o = prof(p, [(-.035, .004), (-.035, .04), (-.02, .052), (.33, .052), (.335, .046), (.335, -.002), (.0, -.004)], -.024, .024, 'gun', .005); cut(o, ((.15, .016, .014), (.235, .04, .038)))
box(p, (.153, .012, .016), (.232, .0195, .036), 'steel', .002); box(p, (.24, .022, .006), (.262, .031, .034), 'gun', .003)
box(p, (.145, .0235, .009), (.24, .0265, .013), 'gun2', .001); box(p, (-.05, -.013, .036), (-.03, .013, .047), 'gun2', .002)
rail(p, -.02, .325, .051)
o = lathe(p, (.335, 0, .02), (1, 0, 0), [(0, .037), (.262, .037), (.268, .033), (.268, .025), (.26, .025), (.01, .025)], 'poly', 8, .003, phase=.5)
for i in range(4): cut(o, ((.352 + i * .062, -.06, .013), (.396 + i * .062, .06, .027)), ((.352 + i * .062, -.007, -.03), (.396 + i * .062, .007, .0)))
rail(p, .34, .6, .053)
for i in range(4): box(p, (.35 + i * .062, .0335, .029), (.398 + i * .062, .0352, .0315), 'cyan', .0005, my=True)
lathe(p, (.33, 0, .02), (1, 0, 0), [(0, .013), (.26, .013), (.262, .010), (.335, .010), (.336, .0135), (.345, .0135)], 'gun2', 18)
o = lathe(p, (.672, 0, .02), (1, 0, 0), [(0, .0165), (.004, .018), (.06, .018), (.066, .0155), (.066, .008), (.04, .008)], 'gun', 18, .001)
for i in range(3): cut(o, ((.684 + i * .015, -.03, .015), (.692 + i * .015, .03, .025)))
lathe(p, (.53, 0, .0), (1, 0, 0), [(0, .006), (.05, .006)], 'steel', 10)
prof(p, [(.0, -.002), (.215, -.002), (.212, -.052), (.206, -.058), (.112, -.054), (.108, -.03), (.05, -.03), (.0, -.024)], -.0205, .0205, 'gun', .004)
for x, z in ((.012, -.012), (.1, -.015), (.202, -.012)): screw(p, x, .0205, z)
lathe(p, (.045, .02, -.014), (0, 1, 0), [(0, .007), (.004, .007), (.0045, .005)], 'gun2', 12, my=True); box(p, (.043, .024, -.016), (.064, .0275, -.011), 'steel', .001, my=True)
trigger(p, .05, -.028); grip(p, .0, -.018)
cyl(p, (-.035, 0, .022), (-.2, 0, .022), .0145, 'gun2', 16)
for i in range(5): box(p, (-.075 - i * .024, -.004, .0065), (-.065 - i * .024, .004, .01), 'gun', .001)
o = prof(p, [(-.1, .04), (-.115, .046), (-.235, .048), (-.24, -.07), (-.215, -.074), (-.165, -.02), (-.105, .0)], -.0165, .0165, 'poly', .006); cut(o, ((-.215, -.05, -.03), (-.19, .05, .005)))
prof(p, [(-.236, .05), (-.25, .046), (-.254, -.066), (-.238, -.073)], -.0165, .0165, 'rubber', .004)
# Holovisier
box(p, (.075, -.0165, .058), (.17, .0165, .074), 'gun', .003); o = prof(p, [(.085, .072), (.155, .072), (.15, .118), (.144, .124), (.098, .124), (.092, .118)], -.02, .02, 'gun', .004); cut(o, ((.06, -.0145, .078), (.2, .0145, .117)))
box(p, (.12, -.0145, .078), (.1215, .0145, .117), 'glass', 0); box(p, (.1185, -.0012, .0965), (.1195, .0012, .0989), 'redl', 0); lathe(p, (.14, .02, .098), (0, 1, 0), [(0, .007), (.006, .007), (.007, .005)], 'gun2', 12)
box(p, (.565, -.004, .064), (.575, .004, .086), 'gun', .001); box(p, (.56, -.009, .063), (.582, .009, .07), 'gun', .002)
p = 'rifle_mag'
pts = [(.119, -.03), (.194, -.03), (.197, -.075), (.206, -.115), (.223, -.158), (.151, -.182), (.134, -.13), (.122, -.08)]
prof(p, pts, -.0135, .0135, 'poly', .004); prof(p, [(.148, -.176), (.226, -.151), (.229, -.158), (.15, -.185)], -.0155, .0155, 'gun', .002, 1)
for i in range(5): t = i / 5; box(p, (.128 + t * .02 , -.0148, -.07 - i * .018), (.198 + t * .014, .0148, -.066 - i * .018), 'gun', .001)
box(p, (.125, -.0142, -.05), (.13, .0142, -.045), 'cyan', .0005)
# ------------------------------------------------------------------ Pistole
p = 'pistol'
o = prof(p, [(.025, .004), (.29, .004), (.292, -.018), (.285, -.024), (.12, -.026), (.112, -.03), (.03, -.03), (.016, -.012)], -.0165, .0165, 'poly', .003)
for i in range(3): box(p, (.2 + i * .024, -.0175, -.027), (.21 + i * .024, .0175, -.02), 'gun', .001)
trigger(p, .102, -.026, .052, .033)
prof(p, [(.022, -.02), (.1, -.024), (.096, -.05), (.082, -.075), (.066, -.15), (.008, -.142), (.02, -.09), (.018, -.05), (.004, -.026)], -.0165, .0165, 'poly', .007, 3)
for i in range(7): box(p, (.022 - i * .0012, -.0182, -.062 - i * .0108), (.076 - i * .002, .0182, -.0565 - i * .0108), 'rubber', .0012)
box(p, (.045, .0165, -.012), (.085, .0195, -.006), 'gun2', .001, my=True); screw(p, .055, .0165, -.034); screw(p, .12, .0165, -.013, .0035)
lathe(p, (.2, 0, .028), (1, 0, 0), [(0, .0105), (.115, .0105), (.118, .009), (.118, .006), (.1, .006)], 'steel', 16)
prof(p, [(.012, .012), (.022, .02), (.02, .04), (.008, .044), (.006, .034)], -.004, .004, 'gun2', .002, 1)
p = 'pistol_mag'
prof(p, [(.004, -.143), (.07, -.152), (.073, -.161), (.0, -.152)], -.0175, .0175, 'gun', .003, 1); prof(p, [(.03, -.05), (.075, -.055), (.062, -.15), (.014, -.142)], -.011, .011, 'steel', .002, 1)
p = 'pistol_move'
o = prof(p, [(.022, .005), (.3, .005), (.302, .038), (.292, .05), (.028, .05), (.02, .042)], -.0175, .0175, 'gun2', .0045, 2)
cut(o, ((.15, .004, .03), (.205, .03, .06)), *[((.034 + i * .0085, -.03, .008), (.0375 + i * .0085, -.0155, .043)) for i in range(7)], *[((.034 + i * .0085, .0155, .008), (.0375 + i * .0085, .03, .043)) for i in range(7)], *[((.25 + i * .0085, -.03, .008), (.2535 + i * .0085, -.0155, .043)) for i in range(4)], *[((.25 + i * .0085, .0155, .008), (.2535 + i * .0085, .03, .043)) for i in range(4)])
box(p, (.152, -.006, .03), (.203, .0125, .0465), 'steel', .003); box(p, (.275, -.003, .049), (.29, .003, .06), 'gun', .001); box(p, (.2745, -.0014, .055), (.2755, .0014, .0585), 'green', 0)
box(p, (.03, -.011, .049), (.044, -.0035, .06), 'gun', .001, my=True); box(p, (.0295, .0055, .0545), (.0302, .0085, .058), 'green', 0, my=True)
# ------------------------------------------------------------------ Maschinenpistole
p = 'smg'
o = prof(p, [(-.03, .0), (-.03, .04), (-.02, .052), (.25, .052), (.29, .042), (.3, .03), (.3, -.012), (.285, -.026), (.215, -.03), (.21, -.05), (.142, -.05), (.138, -.03), (.0, -.026)], -.023, .023, 'gun', .006, 2); cut(o, ((.12, .012, .018), (.185, .04, .038)), *[((.225 + i * .016, -.05, -.004), (.233 + i * .016, .05, .02)) for i in range(4)])
box(p, (.122, .009, .02), (.183, .0175, .036), 'steel', .002); box(p, (.0, .0225, .04), (.21, .0245, .0435), 'orange', .0005, my=True); rail(p, -.02, .27, .051)
lathe(p, (.29, 0, .015), (1, 0, 0), [(0, .014), (.03, .014), (.03, .021), (.036, .0235), (.2, .0235), (.206, .021), (.206, .007), (.19, .007)], 'poly', 20)
for i in range(6): lathe(p, (.335 + i * .025, 0, .015), (1, 0, 0), [(0, .0236), (.002, .025), (.008, .025), (.01, .0236)], 'gun', 20)
trigger(p, .052, -.026, .06, .034); grip(p, .0, -.018, 'rubber', .115)
tube(p, [(-.03, .015, .03), (-.12, .015, .03), (-.17, .015, .028)], .0045, 'steel', my=True); tube(p, [(-.03, .015, .008), (-.12, .015, .004), (-.17, .015, .0)], .0045, 'steel', my=True)
prof(p, [(-.165, .048), (-.182, .044), (-.185, -.06), (-.165, -.066), (-.158, -.01), (-.158, .03)], -.019, .019, 'rubber', .005)
prof(p, [(.225, -.026), (.268, -.024), (.262, -.05), (.258, -.092), (.236, -.092), (.23, -.05)], -.0125, .0125, 'rubber', .006, 3)
for x, z in ((.02, .01), (.1, -.014), (.205, .005), (.27, .036)): screw(p, x, .023, z)
box(p, (.045, -.012, .06), (.085, .012, .072), 'gun', .003); o = prof(p, [(.075, .068), (.09, .068), (.088, .102), (.078, .104)], -.0155, .0155, 'gun', .003); cut(o, ((.05, -.0115, .075), (.12, .0115, .098)))
box(p, (.082, -.0115, .075), (.083, .0115, .098), 'glass', 0); box(p, (.0805, -.0011, .0855), (.0812, .0011, .0877), 'redl', 0)
box(p, (.2, -.034, .026), (.222, -.021, .036), 'steel', .002)
p = 'smg_mag'
prof(p, [(.147, -.03), (.205, -.03), (.208, -.11), (.216, -.2), (.158, -.206), (.15, -.11)], -.0125, .0125, 'gun2', .003); prof(p, [(.155, -.2), (.22, -.194), (.222, -.207), (.156, -.214)], -.0155, .0155, 'poly', .003, 1)
for i in range(6): box(p, (.162, -.0132, -.075 - i * .02), (.167, .0132, -.07 - i * .02), 'brass', .0005)
box(p, (.19, -.0135, -.19), (.194, .0135, -.06), 'gun', .001)
# ------------------------------------------------------------------ Schrotflinte
p = 'shotgun'
o = prof(p, [(-.01, -.012), (-.02, .02), (-.005, .044), (.03, .054), (.25, .054), (.262, .046), (.262, -.022), (.25, -.03), (.03, -.032)], -.0215, .0215, 'gun2', .006, 3); cut(o, ((.12, .01, .012), (.21, .04, .036)))
box(p, (.123, .008, .014), (.207, .016, .034), 'steel', .002)
lathe(p, (.255, 0, .034), (1, 0, 0), [(0, .0185), (.02, .0165), (.51, .0155), (.525, .0165), (.525, .0115), (.48, .0115)], 'gun', 22)
lathe(p, (.255, 0, -.004), (1, 0, 0), [(0, .0155), (.43, .0155), (.432, .018), (.45, .018), (.455, .014)], 'gun', 20)
box(p, (.66, -.019, -.012), (.678, .019, .04), 'gun2', .005)
o = lathe(p, (.29, 0, .034), (1, 0, 0), [(0, .0205), (.33, .0205), (.33, .0185), (.0, .0185)], 'gun', 16)
for i in range(7): cut(o, ((.302 + i * .044, -.04, .045), (.33 + i * .044, .04, .05)), ((.302 + i * .044, -.007, .045), (.33 + i * .044, .007, .07)))
ball(p, (.768, 0, .053), .0045, 'brass', 10); box(p, (.76, -.002, .047), (.776, .002, .052), 'gun', .0008)
prof(p, [(-.012, .038), (-.004, -.02), (.028, -.034), (.0, -.05), (-.04, -.056), (-.075, -.05), (-.12, -.062), (-.26, -.105), (-.272, .0), (-.2, .012), (-.09, .022), (-.04, .022)], -.0195, .0195, 'wood', .009, 3)
prof(p, [(-.258, -.107), (-.27, .002), (-.284, -.0), (-.276, -.108)], -.0195, .0195, 'rubber', .004)
for i in range(5): box(p, (-.062 + i * .0095, -.0203, -.05), (-.058 + i * .0095, .0203, -.022), 'rubber', .0006)
trigger(p, .045, -.03, .06, .034)
for x, z in ((.03, .01), (.235, .0), (.08, -.018)): screw(p, x, .0215, z, .005)
box(p, (.055, -.031, -.012), (.21, -.0215, .012), 'poly', .002)
for i in range(5):
    x = .07 + i * .03; cyl(p, (x, -.033, -.014), (x, -.033, .034), .0098, 'red', 14, .001); cyl(p, (x, -.033, -.026), (x, -.033, -.012), .0104, 'brass', 14, .001)
p = 'shotgun_move'
lathe(p, (.395, 0, -.004), (1, 0, 0), [(0, .02), (.006, .027)] + [q for i in range(8) for q in ((.012 + i * .018, .029), (.022 + i * .018, .029), (.024 + i * .018, .0255), (.028 + i * .018, .0255))] + [(.158, .028), (.165, .02)], 'wood', 14)
box(p, (.26, -.012, -.006), (.4, -.008, .006), 'steel', .001); box(p, (.26, .008, -.006), (.4, .012, .006), 'steel', .001)
# ------------------------------------------------------------------ Scharfschützengewehr
p = 'sniper'
o = prof(p, [(-.05, -.03), (-.06, .02), (-.04, .036), (.4, .036), (.52, .03), (.525, -.005), (.5, -.022), (.27, -.034), (.265, -.045), (.15, -.045), (.145, -.034), (.02, -.034)], -.0245, .0245, 'olive', .006, 3); cut(o, *[((.3 + i * .05, -.06, -.012), (.332 + i * .05, .06, .006)) for i in range(4)])
lathe(p, (-.03, 0, .03), (1, 0, 0), [(0, .017), (.35, .0185), (.4, .0185)], 'gun2', 20); box(p, (.07, .008, .024), (.17, .0195, .042), 'dark', .002)
o = lathe(p, (.36, 0, .025), (1, 0, 0), [(0, .019), (.05, .017), (.1, .0145), (.57, .012), (.575, .0125)], 'gun', 24)
for i in range(6):
    a = math.pi * i / 3; cyl(p, (.5, math.cos(a) * .0127, .025 + math.sin(a) * .0127), (.86, math.cos(a) * .0113, .025 + math.sin(a) * .0113), .0016, 'gun2', 6)
o = lathe(p, (.93, 0, .025), (1, 0, 0), [(0, .0145), (.006, .021), (.09, .021), (.1, .0175), (.1, .0085), (.06, .0085)], 'gun', 20, .001); cut(o, *[((.945 + i * .024, -.04, .015), (.957 + i * .024, .04, .035)) for i in range(3)])
rail(p, -.01, .3, .046)
S = (0, 0, .1); lathe(p, (.02, 0, .1), (1, 0, 0), [(.004, .019), (0, .0225), (.0, .0245), (.05, .0245), (.062, .0165), (.13, .0155), (.132, .02), (.172, .02), (.174, .0155), (.235, .0155), (.27, .029), (.34, .029), (.342, .0275), (.342, .0255), (.33, .025)], 'gun', 28)
lathe(p, (.019, 0, .1), (1, 0, 0), [(.004, .001), (.0055, .0195), (.008, .0195)], 'glass', 24); lathe(p, (.345, 0, .1), (1, 0, 0), [(0, .001), (-.004, .0253), (-.008, .0253)], 'glass', 24)
for ax in ((0, 0, 1), (0, 1, 0), (0, -1, 0)): lathe(p, (.172, 0, .1), ax, [(.015, .011), (.024, .011), (.024, .0145), (.037, .0145), (.039, .012)], 'gun2', 16)
for i in range(7): lathe(p, (.026 + i * .006, 0, .1), (1, 0, 0), [(0, .0245), (.001, .0256), (.003, .0256), (.004, .0245)], 'rubber', 24)
for x in (.105, .22): lathe(p, (x, 0, .1), (1, 0, 0), [(0, .016), (0, .0205), (.018, .0205), (.018, .016)], 'gun2', 18); box(p, (x, -.0135, .056), (x + .018, .0135, .084), 'gun2', .003); screw(p, x + .009, .0135, .066, .004)
prof(p, [(-.055, .024), (-.06, -.02), (-.1, -.022), (-.19, -.045), (-.3, -.09), (-.315, .022), (-.3, .034), (-.1, .03)], -.018, .018, 'olive', .007, 3); prof(p, [(-.09, .028), (-.12, .046), (-.23, .05), (-.25, .03)], -.0155, .0155, 'rubber', .006, 3)
prof(p, [(-.302, -.095), (-.314, .026), (-.334, .024), (-.328, -.096)], -.0185, .0185, 'rubber', .005); grip(p, -.02, -.028, 'rubber', .12); trigger(p, .04, -.034, .065, .035)
for x, z in ((-.03, -.005), (.1, -.018), (.24, -.018), (.29, .015)): screw(p, x, .0245, z, .005)
tube(p, [(.47, .012, -.02), (.6, .02, -.026), (.7, .021, -.028)], .0055, 'gun', my=True); tube(p, [(.69, .021, -.028), (.725, .022, -.029)], .0085, 'rubber', my=True); box(p, (.455, -.02, -.034), (.49, .02, -.016), 'gun', .004)
p = 'sniper_mag'; prof(p, [(.16, -.03), (.255, -.03), (.255, -.095), (.165, -.1)], -.0155, .0155, 'gun', .004); prof(p, [(.158, -.096), (.258, -.09), (.258, -.1), (.16, -.107)], -.0175, .0175, 'poly', .003, 1)
p = 'sniper_move'; cyl(p, (-.05, 0, .03), (.06, 0, .03), .0125, 'steel', 16, .002); tube(p, [(.02, .012, .03), (.02, .03, .022), (.012, .05, .005), (.006, .058, -.008)], .0048, 'steel'); ball(p, (.004, .061, -.014), .0115, 'gun', 14)
# ------------------------------------------------------------------ Granate und C4
p = 'nade'
R = [(math.sin(a) * 1.0, math.cos(a)) for a in [math.pi * i / 14 for i in range(15)]]
o = lathe(p, (0, 0, 0), (0, 0, 1), [(-c * .042 * 1.08, s * .040) for s, c in R], 'olive', 24)
for i in range(3): lathe(p, (0, 0, -.018 + i * .018), (0, 0, 1), [(-.0012, .0375 if i != 1 else .0398), (-.0012, .0386 if i != 1 else .0412), (.0012, .0386 if i != 1 else .0412), (.0012, .0375 if i != 1 else .0398)], 'gun', 24)
lathe(p, (0, 0, .038), (0, 0, 1), [(0, .016), (.008, .016), (.01, .0125), (.022, .0125), (.024, .009), (.03, .009)], 'steel', 16, .001)
prof(p, [(-.012, .066), (.014, .068), (.03, .058), (.044, .03), (.0465, -.01), (.0435, -.01), (.041, .028), (.027, .053), (.012, .062), (-.012, .06)], -.0065, .0065, 'gun2', .001, 1)
tube(p, [(-.008, .012 + .013 * math.cos(a) + .012, .052 + .013 * math.sin(a)) for a in [2 * math.pi * i / 10 for i in range(11)]], .0016, 'steel', 2); lathe(p, (0, 0, .004), (0, 0, 1), [(-.002, .0405), (-.002, .0414), (.002, .0414), (.002, .0405)], 'wire3', 24)
p = 'c4'
box(p, (-.075, -.115, 0), (.075, .115, .012), 'poly', .003, seg=2)
for i in range(3): box(p, (-.068 + i * .034, -.105, .012), (-.037 + i * .034, .105, .046), 'c4', .006, seg=3)
for y in (-.075, 0.07): box(p, (-.071, y - .008, .01), (.038, y + .008, .0485), 'strap', .002); box(p, (-.02, y - .011, .047), (.0, y + .011, .052), 'steel', .0015)
box(p, (.036, -.1, .012), (.072, .1, .04), 'gun', .004, seg=2); box(p, (.041, -.088, .0395), (.062, -.02, .0425), 'black', .001); box(p, (.044, -.084, .0424), (.059, -.024, .0428), 'redl', 0)
for i in range(4):
    for j in range(3): box(p, (.0415 + j * .0088, .0 + i * .0135, .0395), (.0485 + j * .0088, .0105 + i * .0135, .0435), 'white', .0012)
cyl(p, (.055, .075, .038), (.055, .075, .0445), .007, 'steel', 12)
for k, (m, y) in enumerate((('wire1', -.05), ('wire2', -.03), ('wire3', .03))): tube(p, [(.05, y + .02, .036), (.03, y, .062), (-.005, y - .01, .06), (-.035, y + .01, .058), (-.052, y + .02, .044)], .0026, m)
cyl(p, (-.05, -.03, .05), (-.05, .04, .05), .006, 'brass', 12, .001)

# ------------------------------------------------------------------ Hände mit Handschuh (organisch: Kapseln, Voxel-Remesh, Glätten)
def fingers(part, chains, faces=2600):
    bm = bmesh.new()
    for pts, r in chains:
        for i, q in enumerate(pts):
            rr = r[i] if isinstance(r, (list, tuple)) else r; t = bmesh.ops.create_uvsphere(bm, u_segments=12, v_segments=8, radius=rr); bmesh.ops.translate(bm, vec=G(q), verts=t['verts'])
            if i:
                a, b = G(pts[i - 1]), G(q); r0 = r[i - 1] if isinstance(r, (list, tuple)) else r; d = b - a
                if d.length > 1e-5:
                    t = bmesh.ops.create_cone(bm, cap_ends=True, segments=12, radius1=r0, radius2=rr, depth=d.length)
                    bmesh.ops.transform(bm, matrix=Matrix.Translation((a + b) / 2) @ d.to_track_quat('Z', 'Y').to_matrix().to_4x4(), verts=t['verts'])
    o = add(part, bm, 'glove'); m = o.modifiers.new('Remesh', 'REMESH'); m.mode = 'VOXEL'; m.voxel_size = .0028; m.use_smooth_shade = True
    m = o.modifiers.new('Glatt', 'SMOOTH'); m.factor = .5; m.iterations = 4; m = o.modifiers.new('Weniger', 'DECIMATE'); m.ratio = .16
p = 'hand_r'
ch = [([(-.022, .02, -.045), (-.03, .016, -.07), (-.04, .016, -.095)], [.019, .021, .02]), ([(-.012, .026, -.04), (-.03, .024, -.1)], .015), ([(-.036, .014, -.075), (-.062, .02, -.095), (-.09, .032, -.115)], [.021, .022, .024])]
for i in range(3): z = -.062 - i * .021; x = -.0 - i * .006; ch.append(([(x - .012, .031, z), (x + .026, .031, z + .002), (x + .046, .012, z + .001), (x + .042, -.017, z), (x + .016, -.0285, z - .001)], [.0118, .0112, .0108, .0102, .0094]))
ch.append(([(-.008, .031, -.042), (.034, .034, -.036), (.066, .032, -.033), (.088, .0265, -.034)], [.0122, .0112, .0102, .0092])); ch.append(([(-.028, .004, -.045), (-.016, -.024, -.036), (.012, -.031, -.03), (.036, -.0305, -.028)], [.015, .0128, .0112, .0098]))
fingers(p, ch)
box(p, (-.052, .036, -.088), (-.016, .043, -.05), 'poly', .004, seg=2)
p = 'hand_l'
ch = [([(-.03, -.004, -.043), (.0, .0, -.046), (.034, .002, -.045)], [.018, .019, .017]), ([(-.03, -.016, -.036), (.028, -.016, -.037)], .0155), ([(-.03, -.006, -.046), (-.058, -.016, -.055), (-.09, -.03, -.066)], [.02, .022, .024])]
for i in range(4): x = -.03 + i * .0215; ch.append(([(x, .008, -.049), (x + .003, .036, -.04), (x + .005, .0465, -.014), (x + .005, .043, .012), (x + .004, .034, .026)], [.0122, .0114, .0108, .01, .009]))
ch.append(([(-.026, -.022, -.036), (-.004, -.041, -.018), (.018, -.045, .004), (.036, -.041, .02)], [.0145, .0125, .0112, .0098]))
fingers(p, ch)

# ------------------------------------------------------------------ Figuren (einzelne Glieder; Drehpunkt im Ursprung, Glieder hängen nach -z)
# Alle teilen sich das Skelett: Oberarm, Unterarm, Oberschenkel, Unterschenkel. Links wird im Spiel gespiegelt, Einzelstücke gehören an Becken, Rumpf oder Kopf.
L1, L2, L3, L4 = .15, .17, .175, .155
def ell(p, c, r, mat, my=False, seg=18):                            # Ellipsoid mit drei Halbachsen
    return ball(p, c, 1, mat, seg, r, my)
def spline(a, sub):                                                 # weiche Zwischenwerte für beliebige Tupel
    o = []
    for i in range(len(a) - 1):
        q = [a[max(i - 1, 0)], a[i], a[i + 1], a[min(i + 2, len(a) - 1)]]
        for k in range(sub):
            t = k / sub; o.append(tuple(.5 * (2 * q[1][j] + (q[2][j] - q[0][j]) * t + (2 * q[0][j] - 5 * q[1][j] + 4 * q[2][j] - q[3][j]) * t * t + (3 * q[1][j] - q[0][j] - 3 * q[2][j] + q[3][j]) * t ** 3) for j in range(len(a[0]))))
    return o + [tuple(a[-1])]
def oval(p, secs, mat, seg=20, sub=3, off=0):                       # weicher Körper aus Ellipsen: (z, x-Mitte, Halbachse x, Halbachse y)
    bm = bmesh.new(); rings = [[bm.verts.new(G((cx + (max(rx, 0) + off) * math.cos(w), (max(ry, 0) + off) * math.sin(w), z))) for w in [2 * math.pi * i / seg for i in range(seg)]] for z, cx, rx, ry in spline(secs, sub)]
    for a, b in zip(rings, rings[1:]):
        for i in range(seg): bm.faces.new((a[i], a[(i + 1) % seg], b[(i + 1) % seg], b[i]))
    bm.faces.new(rings[0]); bm.faces.new(rings[-1]); return add(p, bm, mat)
def band(p, secs, z0, z1, mat, off=.002, seg=24):                   # Streifen rund um einen Körper aus oval()
    oval(p, [at(secs, z0), at(secs, (z0 + z1) / 2), at(secs, z1)], mat, seg, 1, off)
def plaid(p, secs, n, dz, off=0, mats=('team', 'team2', 'black')):    # Holzfällerkaro aus drei Farben im Wechsel
    z0, z1 = min(q[0] for q in secs), max(q[0] for q in secs); m = max(2, round((z1 - z0) / dz)); bm = bmesh.new(); S = 2 * n
    rings = [[bm.verts.new(G((cx + (rx + off) * math.cos(w), (ry + off) * math.sin(w), z))) for w in [2 * math.pi * i / S for i in range(S)]] for z, cx, rx, ry in [at(secs, z0 + (z1 - z0) * k / m) for k in range(m + 1)]]
    for k, (a, b) in enumerate(zip(rings, rings[1:])):
        for i in range(S): f = bm.faces.new((a[i], a[(i + 1) % S], b[(i + 1) % S], b[i])); f.material_index = (0, 2, 3)[(i // 2) % 2 + k % 2]
    bm.faces.new(rings[0]); bm.faces.new(rings[-1]); o = add(p, bm, mats[0]); [o.data.materials.append(material(m)) for m in mats[1:]]
def at(secs, z):
    s = sorted(spline(sorted(secs), 4))
    for a, b in zip(s, s[1:]):
        if a[0] <= z <= b[0]: t = (z - a[0]) / (b[0] - a[0] + 1e-9); return (z, *[a[j] + (b[j] - a[j]) * t for j in (1, 2, 3)])
    q = s[0] if z < s[0][0] else s[-1]; return (z, *q[1:])
def fr(secs, y, z, s=1): _, cx, rx, ry = at(secs, z); return cx + s * rx * math.sqrt(max(.02, 1 - (y / ry) ** 2))     # Oberfläche vorn (s = 1) oder hinten (-1)
def plate(p, secs, pts, mat, th=.004, s=1, my=False):               # Aufnäher (y, z), fein unterteilt, schmiegt sich an den Körper
    for m in ((1, -1) if my else (1,)):
        bm = bmesh.new(); bmesh.ops.triangulate(bm, faces=[bm.faces.new([bm.verts.new((0, y, z)) for y, z in pts])])
        for _ in range(6):
            e = [e for e in bm.edges if e.calc_length() > .013]
            if not e: break
            bmesh.ops.subdivide_edges(bm, edges=e, cuts=1); bmesh.ops.triangulate(bm, faces=bm.faces)
        top = set(bm.verts); bmesh.ops.extrude_face_region(bm, geom=list(bm.faces), use_keep_orig=True)
        for v in bm.verts: _, y, z = v.co; v.co = G((fr(secs, y, z, s) + s * (th if v in top else -.004), y * m, z))
        add(p, bm, mat)
def disc(p, secs, y, z, r, mat, th=.004, s=1, seg=20): plate(p, secs, [(y + r * math.cos(2 * math.pi * i / seg), z + r * math.sin(2 * math.pi * i / seg)) for i in range(seg)], mat, th, s)
def blob(p, mat, ells=(), chains=(), vox=.0042, ratio=.22, it=5):   # Kugeln und Kapseln zu einer weichen Form verschmelzen
    bm = bmesh.new()
    for c, r in ells:
        t = bmesh.ops.create_uvsphere(bm, u_segments=20, v_segments=12, radius=1); bmesh.ops.transform(bm, matrix=Matrix.Translation(G(c)) @ Matrix.Diagonal((*r, 1)), verts=t['verts'])
    for pts, r in chains:
        r = r if isinstance(r, (list, tuple)) else [r] * len(pts); q = spline([(*a, b) for a, b in zip(pts, r)], 3)
        for i, a in enumerate(q):
            t = bmesh.ops.create_uvsphere(bm, u_segments=12, v_segments=8, radius=a[3]); bmesh.ops.translate(bm, vec=G(a), verts=t['verts'])
            if i:
                A, B = G(q[i - 1]), G(a); d = B - A
                if d.length > 1e-5: t = bmesh.ops.create_cone(bm, cap_ends=True, segments=12, radius1=q[i - 1][3], radius2=a[3], depth=d.length); bmesh.ops.transform(bm, matrix=Matrix.Translation((A + B) / 2) @ d.to_track_quat('Z', 'Y').to_matrix().to_4x4(), verts=t['verts'])
    o = add(p, bm, mat); m = o.modifiers.new('Remesh', 'REMESH'); m.mode = 'VOXEL'; m.voxel_size = vox; m.use_smooth_shade = True
    m = o.modifiers.new('Glatt', 'SMOOTH'); m.factor = .5; m.iterations = it; m = o.modifiers.new('Weniger', 'DECIMATE'); m.ratio = ratio; return o
def sym(*e): return [((c[0], c[1] * s, c[2]), r) for c, r in e for s in (1, -1)]
def ring(p, o, ax, r, t, mat, seg=22): lathe(p, o, ax, [(-t, r - t), (-t, r), (t, r), (t, r - t), (-t, r - t)], mat, seg)
def torus(p, c, r, t, mat, ax=0, n=20): u = [(math.cos(2 * math.pi * i / n) * r, math.sin(2 * math.pi * i / n) * r) for i in range(n + 1)]; tube(p, [(c[0], c[1] + a, c[2] + b) if ax == 0 else (c[0] + a, c[1] + b, c[2]) for a, b in u], t, mat, 2)
def cape(p, secs, mat, a=1.25, th=.005, n=14, zig=0):               # Umhang hinter dem Rücken: (z, x-Mitte, Tiefe, halbe Breite)
    bm = bmesh.new(); S = spline(secs, 3); O, I = [], []
    for k, (z, cx, rx, ry) in enumerate(S):
        f = k / (len(S) - 1); w = [-a + 2 * a * i / n for i in range(n + 1)]; fold = [math.cos(v * 9) * .006 * f for v in w]; zz = [z - (zig * (i % 2) if k == len(S) - 1 else 0) for i in range(n + 1)]
        O.append([bm.verts.new(G((cx - (rx + q) * math.cos(v), (ry + q) * math.sin(v), h))) for v, q, h in zip(w, fold, zz)]); I.append([bm.verts.new(G((cx - (rx + q - th) * math.cos(v), (ry + q - th) * math.sin(v), h))) for v, q, h in zip(w, fold, zz)])
    for A in (O, I):
        for r, s in zip(A, A[1:]):
            for i in range(n): bm.faces.new((r[i], r[i + 1], s[i + 1], s[i]))
    for k in (0, -1):
        for i in range(n): bm.faces.new((O[k][i], O[k][i + 1], I[k][i + 1], I[k][i]))
    for k in (0, -1):
        for r in range(len(S) - 1): bm.faces.new((O[r][k], O[r + 1][k], I[r + 1][k], I[r][k]))
    add(p, bm, mat)

# ---- Bausteine für Menschen
HEAD = [((-.006, 0, .09), (.064, .059, .06)), ((.008, 0, .05), (.054, .049, .046))]
def fx(y, z, E=HEAD):                                               # Gesichtsoberfläche vorn
    return max([c[0] + r[0] * math.sqrt(q) for c, r in E for q in [1 - ((y - c[1]) / r[1]) ** 2 - ((z - c[2]) / r[2]) ** 2] if q > 0] or [0])
def head(p, sk, brow, lip='lip', lid=0, mood=0, nose=1.0, E=HEAD, ears=True, white='tooth', neck=(-.01, 0, -.03)):
    blob(p, sk, E + [((fx(0, .06, E) + .004, 0, .062), (.013 * nose, .0105 * nose, .013 * nose)), ((fx(0, .02, E) - .012, 0, .02), (.017, .02, .014))] + (sym(((-.006, .061, .072), (.013, .009, .019))) if ears else []) + sym(((.034, .028, .052), (.02, .017, .016))), [([(-.008, 0, .03), neck], .026), ([(fx(0, .085, E) - .003, 0, .088), (fx(0, .065, E) + .003, 0, .066)], .007)], .0038, .3, 4)
    eyes(p, sk, brow, lid, mood, .024, .082, .0145, E, white); tube(p, [(fx(y, .031 + abs(y) * .22 * (1 if mood >= 0 else -1), E) + .0035, y, .033 + abs(y) * .22 * (1 if mood >= 0 else -1)) for y in (-.019, -.01, 0, .01, .019)], .0028, lip, 3)
def eyes(p, sk, brow, lid, mood, y, z, r, E=HEAD, white='tooth'):   # Iris leuchtet in Augenfarbe: zeigt im Spiel den Zustand der KI
    x = fx(y, z, E) - r * .42; ell(p, (x, y, z), (r, r, r), white, True, 16)
    lathe(p, (x + r * .72, y, z), (1, 0, 0), [(0, r * .62), (r * .2, r * .56), (r * .3, r * .3)], 'eye', 16, my=True); lathe(p, (x + r * .95, y, z), (1, 0, 0), [(0, r * .3), (r * .14, r * .2)], 'black', 12, my=True)
    ell(p, (x - r * .02, y, z + r * (.62 - lid)), (r * 1.13, r * 1.16, r * .62), sk, True, 16)
    if brow: tube(p, [(fx(q, z + r * 1.6, E) + .003, q, z + r * (1.5 + h)) for q, h in ((y - .012, -.35 * mood if mood < 0 else 0), (y, .22), (y + .014, .05))], .0042, brow, 3, True)
def glasses(p, mat='black', y=.024, z=.081, r=.0195):
    x = fx(y, z) + .013; torus(p, (x, y, z), r, .0024, mat); torus(p, (x, -y, z), r, .0024, mat); tube(p, [(x, -y + r, z + .003), (x + .003, 0, z + .007), (x, y - r, z + .003)], .0022, mat); tube(p, [(x, y + r, z + .004), (.03, .064, z + .004), (-.01, .067, z)], .0022, mat, my=True)
def fist(p, mat, k=1.0):                                            # Greifhand am Ende des Unterarms
    blob(p, mat, [((.002, 0, -.158), (.017 * k, .024 * k, .024))], [([(0, 0, -.128), (0, 0, -.15)], [.0155, .018])] + [([(.0, y, -.172), (.01, y, -.195), (.028, y, -.193), (.032, y, -.175)], .0074 * k) for y in (-.0195 * k, -.0065 * k, .0065 * k, .0195 * k)] + [([(.004, -.022 * k, -.148), (.018, -.031 * k, -.163), (.032, -.024 * k, -.176)], .0078 * k)], .0034, .3, 3)
UA, FA = [(.034, 0, .012, .012), (.024, 0, .029, .029), (.0, 0, .036, .036), (-.05, 0, .031, .032), (-.1, 0, .0275, .0275), (-.15, 0, .025, .025), (-.168, 0, .016, .016)], [(.018, 0, .015, .015), (.0, 0, .0255, .0255), (-.045, .001, .029, .028), (-.1, 0, .0225, .0225), (-.136, 0, .018, .018)]
TH, SH = [(.036, 0, .016, .016), (.02, 0, .036, .036), (-.03, .002, .045, .045), (-.1, .002, .041, .04), (-.175, .002, .033, .033), (-.196, .002, .02, .02)], [(.022, .002, .018, .018), (.0, .002, .033, .033), (-.05, -.003, .035, .034), (-.11, 0, .03, .03), (-.15, 0, .03, .03)]
def wide(s, k): return [(z, x, rx * k, ry * k) for z, x, rx, ry in s]
def arm(n, up, lo, hnd, k=1.0, short=False, cuff=None):             # short: Unterarm und unterer Oberarm aus Haut
    a, b = wide(UA, k), wide(FA, k); p = n + '_uparm'; oval(p, a, hnd if short else up)
    if short: oval(p, [q for q in a if q[0] > -.04] + [at(a, -.075), at(a, -.088)], up, off=.005)
    p = n + '_forearm'; oval(p, b, lo)
    if cuff: band(p, b, -.132, -.114, cuff, .0035)
    fist(n + '_hand', hnd, .95 + .1 * (k - 1))
def leg(n, up, lo, k=1.0, hem=None, bare=None):                     # bare: kurze Hose, Unterschenkel aus Haut
    a, b = wide(TH, k), wide(SH, k); oval(n + '_thigh', a, up); oval(n + '_shin', wide(SH, .86 * k) if bare else b, bare or lo)
    if bare: band(n + '_thigh', a, -.17, -.135, up, .006)
    if hem: band(n + '_shin', b, -.152, -.136, hem, .003)
def shoe(n, mat, sole='rubber', top=None, k=1.0):
    p = n + '_foot'; blob(p, mat, [((.05, 0, -.026), (.05, .034 * k, .021)), ((-.018, 0, -.022), (.036, .03 * k, .024)), ((.012, 0, -.012), (.04, .028 * k, .022))], [([(-.004, 0, .014), (-.004, 0, -.02)], .027)], .004, .25, 4)
    loft(p, [(-.05, -.052, .1, .034 * k), (-.043, -.055, .104, .037 * k), (-.034, -.052, .1, .035 * k)], sole, .003, 1, .75)
    if top: oval(p, [(-.004, -.004, .03, .03), (.01, -.004, .034, .034), (.024, -.004, .031, .031)], top)
    for i in range(3): tube(p, [(.02 + i * .013, -.017, .003 - i * .0065), (.022 + i * .013, 0, .0085 - i * .0065), (.02 + i * .013, .017, .003 - i * .0065)], .0022, 'white')
PV = [(-.045, 0, .036, .046), (-.025, 0, .052, .072), (.005, 0, .057, .083), (.034, 0, .053, .077), (.05, 0, .046, .068)]
def hips(n, mat, belt='leather', k=1.0, buckle='brass', ky=1.0):    # ky: nur die Breite
    p = n + '_pelvis'; s = [(z, x, rx, ry * ky) for z, x, rx, ry in wide(PV, k)]; oval(p, s, mat); band(p, s, .018, .036, belt, .004); x = fr(s, 0, .027)
    if buckle: box(p, (x + .002, -.014, .017), (x + .0075, .014, .037), buckle, .002); box(p, (x + .006, -.009, .0215), (x + .0085, .009, .0325), belt, .001)
    return s
TO = [(-.012, 0, .044, .066), (.02, 0, .051, .075), (.07, .002, .056, .085), (.12, .004, .062, .098), (.158, .002, .06, .106), (.184, -.002, .05, .098), (.202, -.005, .037, .066), (.214, -.006, .03, .036)]
def chest(n, mat, sk=None, k=1.0, S=TO):
    p = n + '_torso'; s = wide(S, k); oval(p, s, mat, 24)
    if sk: cyl(p, (-.006, 0, .2), (-.004, 0, .262), .0265, sk, 18)
    return s
def crown(p, x, z, r, mat='gold', gem='red', h=.03, n=8):
    bm = bmesh.new(); A = [bm.verts.new(G((x + r * math.cos(math.pi * i / n), r * math.sin(math.pi * i / n), z))) for i in range(2 * n)]; B = [bm.verts.new(G((x + (r + .006) * math.cos(math.pi * i / n), (r + .006) * math.sin(math.pi * i / n), z + (h if i % 2 == 0 else h * .42)))) for i in range(2 * n)]
    C = [bm.verts.new(G((x + (r - .004) * math.cos(math.pi * i / n), (r - .004) * math.sin(math.pi * i / n), z))) for i in range(2 * n)]; D = [bm.verts.new(G((x + (r + .002) * math.cos(math.pi * i / n), (r + .002) * math.sin(math.pi * i / n), z + (h if i % 2 == 0 else h * .42)))) for i in range(2 * n)]
    for i in range(2 * n): j = (i + 1) % (2 * n); bm.faces.new((A[i], A[j], B[j], B[i])); bm.faces.new((D[i], D[j], C[j], C[i])); bm.faces.new((B[i], B[j], D[j], D[i])); bm.faces.new((C[i], C[j], A[j], A[i]))
    add(p, bm, mat); torus(p, (x, 0, z + .001), r + .001, .003, mat, 1, 24)
    for i in range(n): a = 2 * math.pi * i / n; ball(p, (x + (r + .006) * math.cos(a), (r + .006) * math.sin(a), z + h + .002), .0042, mat, 8); ball(p, (x + (r + .003) * math.cos(a), (r + .003) * math.sin(a), z + h * .36), .0042, gem, 8)

# ---- CHRIS: der bärtige Bombenleger
n = 'chris'; h = hips(n, 'jog', 'jog2', 1.1, None); p = n + '_pelvis'      # Bierdosenbombe links, iPhone rechts am Hosenbund
box(p, (-.004, .088, .012), (.024, .114, .03), 'leather', .003); box(p, (-.0095, .112, -.05), (.0295, .1185, .026), 'steel', .0028, seg=3); box(p, (-.0082, .118, -.0487), (.0282, .1194, .0247), 'black', .001)
box(p, (-.0065, .119, -.047), (.0265, .1198, .023), 'schirm', 0); box(p, (.0045, .1194, .0175), (.0155, .1203, .0205), 'black', .0006)
for k in range(12): X, Z = -.0042 + k % 4 * .0078, .0095 - k // 4 * .0105; box(p, (X, .1195, Z - .0052), (X + .0052, .1204, Z), ('appg', 'orange', 'redl', 'cyan', 'appw', 'appg', 'cyan', 'orange', 'redl', 'appw', 'appg', 'cyan')[k], 0)
box(p, (-.005, .1195, -.0445), (.025, .1202, -.0365), 'appd', 0)
for k in range(4): X = -.0035 + k * .0078; box(p, (X, .1199, -.0432), (X + .0052, .1206, -.038), ('green', 'appw', 'cyan', 'orange')[k], 0)
C = (-.012, -.126, -.084)                                            # Literdose mit Zündschnur, dreimal rundum FAXE
lathe(p, C, (0, 0, 1), [(0, .026), (.003, .0285), (.009, .034), (.091, .034), (.099, .0275), (.1015, .0285), (.1015, .0262), (.098, .025)], 'tin', 28); lathe(p, C, (0, 0, 1), [(.012, .0336), (.012, .0344), (.088, .0344), (.088, .0336)], 'cream', 28)
lathe(p, C, (0, 0, 1), [(.032, .034), (.032, .0349), (.068, .0349), (.068, .034)], 'faxe', 28)
for z in (.0275, .0705): lathe(p, C, (0, 0, 1), [(z, .034), (z, .0349), (z + .002, .0349), (z + .002, .034)], 'gold', 28)
box(p, (C[0] - .004, C[1] - .012, .0145), (C[0] + .008, C[1] + .008, .0165), 'steel', .001); tube(p, [(-.018, -.13, .013), (-.022, -.134, .032), (-.012, -.143, .042), (-.018, -.149, .052)], .0026, 'tan'); ball(p, (-.018, -.15, .055), .006, 'orange', 10)
torus(p, (C[0], C[1], .0115), .0325, .0026, 'leather', 1, 24); tube(p, [(-.012, -.07, .027), (-.012, -.088, .024), (-.012, -.0945, .012)], .0045, 'leather')
I = ((0, 0), (.3, 0), (.3, 1), (0, 1)); Q = lambda y: ((.2, y), (.86, y), (.86, y + .22), (.2, y + .22))       # Buchstaben: Vielecke, v von oben nach unten
FAXE = ((0, (I, Q(0), Q(.41))), (.94, (((.36, 0), (.7, 0), (.31, 1), (0, 1)), ((.36, 0), (.7, 0), (1.06, 1), (.75, 1)), ((.25, .6), (.8, .6), (.8, .8), (.25, .8)))), (2.1, (((0, 0), (.36, 0), (1.04, 1), (.68, 1)), ((.68, 0), (1.04, 0), (.36, 1), (0, 1)))), (3.26, (I, Q(0), Q(.39), Q(.78))))
for w0 in (-90, 30, 150):
    for k, (x0, L) in enumerate(FAXE):
        for j, P in enumerate(L):
            bm = bmesh.new(); bmesh.ops.triangulate(bm, faces=[bm.faces.new([bm.verts.new((0, (x0 + u - 2.06) * .0148, .0605 - v * .021)) for u, v in P])])
            for _ in range(4):
                e = [e for e in bm.edges if abs(e.verts[0].co.y - e.verts[1].co.y) > .006]
                if not e: break
                bmesh.ops.subdivide_edges(bm, edges=e, cuts=1); bmesh.ops.triangulate(bm, faces=bm.faces)
            top = set(bm.verts); bmesh.ops.extrude_face_region(bm, geom=list(bm.faces), use_keep_orig=True)
            for v in bm.verts: w = math.radians(w0) - v.co.y / .035; q = .0359 + .0001 * j if v in top else .034; v.co = G((C[0] + q * math.cos(w), C[1] + q * math.sin(w), C[2] + v.co.z))
            add(p, bm, 'tooth')
p = n + '_torso'; s = wide(TO, 1.1); plaid(p, s, 14, .0175, mats=('team', 'team1', 'team2')); cyl(p, (-.006, 0, .2), (-.004, 0, .262), .0265, 'skinm', 18)
plate(p, s, [(-.0085, -.005), (.0085, -.005), (.0085, .185), (-.0085, .185)], 'team2', .003); [disc(p, s, 0, z, .0036, 'tooth', .0055, 1, 10) for z in (.02, .125, .148, .17)]      # Knopfleiste
for q in (1, -1): plate(p, s, [(q * .004, .186), (q * .03, .205), (q * .05, .192), (q * .034, .158)], 'team', .007)                      # Kragen
oval(p, [(.2, -.006, .037, .046), (.212, -.006, .036, .041), (.224, -.006, .032, .035)], 'team')
band(p, s, .05, .066, 'leather', .0045); band(p, s, .096, .11, 'leather', .0045)
for i in range(4):                                                  # Dynamitgürtel, links hängt der Schal
    y = -.022 + i * .022; x = fr(s, y, .08) + .017; cyl(p, (x, y, .04), (x, y, .115), .0098, 'red', 12, .0015); cyl(p, (x, y, .115), (x, y, .118), .0085, 'tooth', 12); tube(p, [(x, y, .117), (x + .003, y + .003, .128), (x - .006, y + .007, .138)], .0016, 'tan')
Y = .093                                                            # gelber Smiley auf dem Rücken
disc(p, s, 0, Y, .056, 'black', .0125, -1, 32); disc(p, s, 0, Y, .0525, 'smile', .0145, -1, 32)
for q in (1, -1): plate(p, s, [(q * .0175 + .0068 * math.cos(w), Y + .0165 + .0115 * math.sin(w)) for w in [math.pi * k / 8 for k in range(16)]], 'black', .0165, -1)
A = [math.radians(-160 + 14 * k) for k in range(11)]; plate(p, s, [(.035 * math.cos(w), Y + .001 + .035 * math.sin(w)) for w in A] + [(.0285 * math.cos(w), Y + .003 + .0285 * math.sin(w)) for w in A[::-1]], 'black', .0165, -1)
for z0, z1, rx, ry, r in ((.19, .222, .045, .063, .017), (.214, .236, .038, .055, .0145)):      # Schal: zwei Wickel um den Hals, seitlich geknotet
    blob(p, 'dhl', (), [([(.003 + rx * math.cos(w), ry * math.sin(w), (z0 + z1) / 2 - (z1 - z0) / 2 * math.cos(w) + .003 * math.sin(3 * w)) for w in [2 * math.pi * k / 14 for k in range(15)]], [r + .002 * math.sin(k * 2.1) for k in range(15)])], .0045, .3, 3)
def ende(S, E, hw, th, text):                                       # herabhängendes Ende von S nach E (y, z) mit Rollkanten und Fransen
    l = math.hypot(S[0] - E[0], S[1] - E[1]); U = ((S[0] - E[0]) / l, (S[1] - E[1]) / l); M = lambda u, d: (S[0] - U[0] * d - U[1] * u, S[1] - U[1] * d + U[0] * u); X = lambda q, t: (fr(s, *q) + t, *q)
    N = 7; wob = lambda d: 1 + .1 * math.sin(d * 75) - .25 * max(0, 1 - d / .03); L = [l * k / N for k in range(N + 1)]
    plate(p, s, [M(-hw * wob(d), d) for d in L] + [M(hw * wob(d), d) for d in L[::-1]], 'dhl', th)
    for q in (1, -1): tube(p, [X(M(q * hw * wob(d), d), th - .003) for d in L], .0052, 'dhl', 3)
    for d in (l - .02, l - .01): plate(p, s, [M(-hw * 1.05, d), M(hw * 1.05, d), M(hw * 1.05, d + .005), M(-hw * 1.05, d + .005)], 'dhl2', th + .0012)
    for k in range(7): u = -hw + 2 * hw * k / 6; tube(p, [X(M(u, l - .003), th - .002), X(M(u * 1.05 + .001 * (k % 2), l + .01), th), X(M(u * 1.12, l + .02 + .003 * (k % 3)), th - .001)], .002, 'dhl2' if k % 2 else 'dhl', 2)
    for k, t in enumerate(text):
        for P in {'D': (((-1, -1), (-.45, -1), (-.45, 1), (-1, 1)), ((-.6, .6), (.4, .6), (.6, 1), (-.6, 1)), ((-.6, -1), (.6, -1), (.4, -.6), (-.6, -.6)), ((.4, -.62), (.6, -1), (1, -.55), (1, .55), (.6, 1), (.4, .62))), 'H': (((-1, -1), (-.45, -1), (-.45, 1), (-1, 1)), ((.45, -1), (1, -1), (1, 1), (.45, 1)), ((-.5, -.22), (.5, -.22), (.5, .22), (-.5, .22))), 'L': (((-1, -1), (-.45, -1), (-.45, 1), (-1, 1)), ((-.5, -1), (1, -1), (1, -.55), (-.5, -.55)))}[t]: plate(p, s, [M(u * .0125, .034 + k * .0275 - v * .0115) for u, v in P], 'dhl2', th + .002)
ende((-.044, .19), (-.086, .1), .014, .007, ''); ende((-.036, .192), (-.05, .038), .0185, .013, 'DHL'); blob(p, 'dhl', [((fr(s, -.036, .186) + .01, -.037, .187), (.016, .021, .017))], (), .004, .3, 3)
band(p, s, .0, .022, 'strap', .003)                                 # Gürtel aus Bierdosen, verkabelt mit Zeitzünder
_, cx, rx, ry = at(s, .011); W2 = [2 * math.pi * (k + .5) / 16 for k in range(16)]; O = [(cx + (rx + .0155) * math.cos(w), (ry + .0155) * math.sin(w)) for w in W2]
for k, (x, y) in enumerate(O):
    lathe(p, (x, y, -.012), (0, 0, 1), [(0, .0095), (.003, .0125), (.04, .0125), (.0435, .0098), (.0445, .0104), (.0445, .009), (.043, .0085)], 'tin', 14); lathe(p, (x, y, -.012), (0, 0, 1), [(.0045, .0121), (.0045, .0129), (.0385, .0129), (.0385, .0121)], ('dose', 'dose2')[k % 2], 14)
    lathe(p, (x, y, -.012), (0, 0, 1), [(.022, .0125), (.022, .0133), (.032, .0133), (.032, .0125)], 'cream', 14); ring(p, (x, y, .003), (0, 0, 1), .0142, .0022, 'strap', 14); box(p, (x - .003, y - .0045, .031), (x + .003, y + .0045, .0328), 'steel', .0005)
    if k < 15: X, Y = O[k + 1]; f = 1.07; tube(p, [(x, y, .032), ((x + X) / 2 * f, (y + Y) / 2 * f, .042), (X, Y, .032)], .0014, ('wire1', 'wire2', 'wire3')[k % 3], 3)
x = cx + rx + .012; box(p, (x, -.0125, -.004), (x + .016, .0125, .026), 'black', .002); box(p, (x + .0155, -.0098, .009), (x + .0168, .0098, .021), 'dark', .0005)
for y in (.0062, .0022, -.0022, -.0062): box(p, (x + .0165, y - .0013, .0115), (x + .0174, y + .0013, .0185), 'redl', 0)
for y, m in ((.005, 'red'), (-.005, 'green')): ball(p, (x + .016, y, .003), .0026, m, 8)
p = n + '_head'; head(p, 'skinm', 'blond', mood=-1, nose=1.25)
BA = [((.022, 0, .014), (.05, .053, .03)), ((.04, 0, -.012), (.034, .042, .034)), ((.047, 0, -.042), (.022, .026, .03)), ((.05, 0, -.066), (.012, .013, .02))] + sym(((.01, .05, .038), (.024, .011, .03)), ((.062, .013, .043), (.011, .016, .007)), ((.056, .028, .036), (.01, .01, .008)))
blob(p, 'bart', BA, (), .004, .3, 3)                                # Bart: schwarz mit silbernen und grauen Strähnen
for k in range(23):
    u = (k - 11) / 11; P = [(u * w, z - .006 * math.sin(k * 2.3)) for z, w in ((.022, .047), (.004, .046), (-.016, .037), (-.036, .025), (-.056, .015), (-.072, .008))][k % 3 == 1:(6, 5, 6, 4)[k % 4]]
    P = [(fx(y, z, BA) - .002, y + .0015 * math.sin(z * 260 + k), z) for y, z in P if fx(y, z, BA) > .012]
    if len(P) > 2: tube(p, P, (.0034, .0026, .003)[k % 3], ('silber', 'bart2', 'silber', 'bart', 'bart2')[k % 5], 4)
for q in (1, -1):
    for z, m in ((.0465, 'silber'), (.0425, 'bart2')): tube(p, [(fx(q * y, z - y * .16, BA) - .0014, q * y, z - y * .16) for y in (.004, .012, .02, .027)], .0024, m, 4)
    for d, m in ((0, 'silber'), (.008, 'bart2')): tube(p, [(.018 + d, q * (.0572 - d * .1), .056), (.02 + d, q * (.0578 - d * .12), .04), (.026 + d, q * (.0535 - d * .15), .02)], .0028, m, 4)
tube(p, [(.071, -.014, .029), (.0745, 0, .0265), (.071, .014, .029)], .0032, 'lip')
HC, HR = (-.012, 0, .1), (.0645, .063, .061)                          # Haare nach oben gekämmt und auf dem Kopf zum Knubel gebunden
blob(p, 'blond', [(HC, HR), ((-.034, 0, .072), (.0385, .0555, .046)), ((-.03, 0, .04), (.032, .043, .03))], (), .004, .3, 3)
for k in range(26):                                                 # Strähnen laufen vom Haaransatz zum Knubel, wenige davon blond
    w = 2 * math.pi * k / 26; f = math.radians(28 * max(0, math.cos(w)) ** .7 + 4 + 6 * math.sin(k * 2.4)) if math.cos(w) > -.2 else math.radians(6 * math.sin(k * 1.7))
    tube(p, [(HC[0] + (HR[0] + o) * math.cos(v) * math.cos(w), (HR[1] + o) * math.cos(v) * math.sin(w), HC[2] + (HR[2] + o) * math.sin(v)) for v, o in [(f + (math.radians(80) - f) * t / 6, (-.0042, -.0012)[t] if t < 2 else .0002) for t in range(7)]], .0032 if k % 5 else .0027, 'blond' if k % 5 else 'blond2', 3)
B = (-.018, 0, .182); torus(p, (B[0], 0, .161), .0175, .0042, 'dhl2', 1, 18)      # Haargummi und Knubel
blob(p, 'blond', [(B, (.0285, .0285, .024))], [([(B[0] + (.024 - .0011 * k) * math.cos(k * .62), (.024 - .0011 * k) * math.sin(k * .62), B[2] - .008 + .0019 * k) for k in range(19)], [.0095 - .00015 * k for k in range(19)])], .0036, .35, 2)
tube(p, [(B[0] + (.0318 - .0012 * k + (-.004 if k in (0, 11) else 0)) * math.cos(k * .62 + .3), (.0318 - .0012 * k + (-.004 if k in (0, 11) else 0)) * math.sin(k * .62 + .3), B[2] - .006 + .0021 * k) for k in range(12)], .0026, 'blond2', 3)
plaid(n + '_uparm', wide(UA, 1.12), 6, .0145, .001, mats=('team', 'team1', 'team2')); A = wide(FA, 1.12); oval(n + '_forearm', A, 'skinm'); band(n + '_forearm', A, -.132, -.114, 'leather', .0035); fist(n + '_hand', 'skinm', .96)      # Ärmel hochgekrempelt
plaid(n + '_forearm', [at(A, z) for z in (.012, -.01, -.03, -.045)], 6, .0175, .003, mats=('team', 'team1', 'team2')); band(n + '_forearm', A, -.056, -.043, 'team2', .0055); p = n + '_pelvis'      # Jogginghose: weit, Kordel, Bündchen
for q in (1, -1): x = fr(h, 0, .02) + .005; tube(p, [(x, q * .006, .026), (x + .007, q * .012, .004), (x + .004, q * .015, -.03 - q * .006)], .0026, 'tooth'); cyl(p, (x + .004, q * .015, -.03 - q * .006), (x + .003, q * .0155, -.038 - q * .006), .0032, 'jog2', 8)
oval(n + '_thigh', [(.04, 0, .018, .018), (.022, 0, .04, .04), (-.03, .002, .051, .051), (-.1, .003, .049, .047), (-.15, .003, .044, .043), (-.18, .003, .038, .038), (-.198, .002, .024, .024)], 'jog')
oval(n + '_shin', [(.024, .002, .022, .022), (.0, .002, .039, .039), (-.03, .0, .0415, .041), (-.06, -.002, .0405, .04), (-.085, -.001, .0415, .041), (-.095, 0, .038, .0375), (-.108, 0, .0415, .041), (-.117, 0, .037, .0365), (-.127, 0, .04, .0395), (-.137, 0, .031, .031), (-.152, 0, .029, .029)], 'jog')
p = n + '_foot'                                                     # Turnschuhe in Silber und Gold, der Schriftzug kommt aus labels.png (LAB in main.c)
blob(p, 'silberm', [((.05, 0, -.021), (.052, .036, .023)), ((-.018, 0, -.016), (.038, .032, .027)), ((.012, 0, -.006), (.04, .029, .024))], [([(-.004, 0, .012), (-.004, 0, -.02)], .028)], .004, .28, 4)
loft(p, [(-.05, -.054, .102, .036), (-.045, -.06, .107, .0395), (-.031, -.06, .106, .039), (-.027, -.056, .1, .036)], 'silberm', .004, 2, .8); loft(p, [(-.0505, -.05, .1, .036), (-.045, -.057, .1085, .041), (-.0435, -.057, .1085, .041)], 'goldm', .001, 1, .8)
blob(p, 'goldm', [((.078, 0, -.024), (.029, .0335, .0175))], (), .004, .3, 3); ell(p, (-.048, 0, -.004), (.012, .017, .022), 'goldm'); ell(p, (.018, 0, .012), (.014, .017, .02), 'jog2')
for x, z in ((.032, .016), (.042, .0105), (.052, .0045), (.062, .001)): tube(p, [(x - .003, -.019, z - .0075), (x, -.01, z - .0012), (x + .001, 0, z), (x, .01, z - .0012), (x - .003, .019, z - .0075)], .0028, 'goldm', 3)
oval(p, [(.004, -.004, .029, .029), (.016, -.004, .033, .033), (.027, -.004, .031, .031)], 'jog2')

def bauch(S, k):                                                    # Bauch nach vorn (k) und etwas zur Seite wölben, der Rücken bleibt
    o = []
    for z in (-.012, .004, .02, .036, .052, .07, .088, .105, .122, .14, .158, .184, .202, .214):
        _, cx, rx, ry = at(S, z); b = math.sin(math.pi * min(1, max(0, (z + .03) / .17))) ** 1.3 if z < .14 else 0; o.append((z, cx + k * b * .5, rx + k * b * .5, ry + k * b * .32))
    return o
# ---- FRED: der KI PromtMaster, ein Cowboy mit Headset, Laptop und Serverschrank
n = 'fred'; s = hips(n, 'denim', 'leather', 1.22, ky=1.265); p = n + '_pelvis'; n0 = len(PARTS[p])
box(p, (-.02, .078, .012), (.024, .09, .04), 'leather', .003)      # aufgeklappter Laptop am Gürtel
box(p, (-.038, .088, -.006), (.042, .0925, .054), 'steel', .0015); box(p, (-.0355, .092, -.001), (.0395, .0932, .0515), 'black', .0005); box(p, (-.033, .093, .003), (.037, .0936, .049), 'schirm', 0)
for k, (x, l, m) in enumerate(((0, .03, 'appg'), (.006, .036, 'appw'), (.006, .022, 'orange'), (.012, .034, 'cyan'), (.012, .018, 'appg'), (.006, .028, 'appw'), (0, .012, 'orange'))): box(p, (x - .029, .0934, .0435 - k * .0058), (x + l - .029, .0941, .0463 - k * .0058), m, 0)
box(p, (-.038, .09, -.0095), (.042, .138, -.005), 'steel', .0015); box(p, (-.012, .1235, -.0052), (.016, .1355, -.0044), 'gun2', 0)
for k in range(4):
    for i in range(10): box(p, (-.0335 + i * .0072, .0965 + k * .0062, -.0052), (-.0277 + i * .0072, .1015 + k * .0062, -.0036), 'black', 0)
box(p, (-.018, -.108, -.012), (.024, -.084, .058), 'hazard', .005, seg=2); box(p, (-.01, -.1105, .024), (.017, -.107, .05), 'cyan', .001); lathe(p, (.003, -.107, .006), (0, -1, 0), [(0, .009), (.005, .008)], 'black', 14)
for o in PARTS[p][n0:]:                                             # Laptop und Messgerät sitzen außen an der breiten Hüfte
    d = math.copysign(.0455, sum(v.co.y for v in o.data.vertices))
    for v in o.data.vertices: v.co.y += d
for q in (1, -1):                                                   # Jeans: Gesäßtaschen, Eingriffe und Hosenstall mit Ziernähten
    Z = [(q * .018, .012), (q * .06, .012), (q * .0585, -.022), (q * .039, -.033), (q * .0195, -.022)]; plate(p, s, Z, 'denim2', .0045, -1); tube(p, [(fr(s, y, z, -1) - .0045, y, z) for y, z in Z + Z[:1]], .0012, 'naht', 2)
    tube(p, [(fr(s, q * y, z) + .0008, q * y, z) for y, z in ((.044, .016), (.049, .004), (.065, -.005), (.081, -.008))], .0013, 'naht', 3)
tube(p, [(fr(s, y, z) + .0008, y, z) for y, z in ((.012, .016), (.012, -.008), (.008, -.022), (.001, -.03))], .0013, 'naht', 3)
p = n + '_torso'; s = bauch(TO, .061); plaid(p, s, 12, .019, mats=('team', 'team1', 'team2')); cyl(p, (-.006, 0, .2), (.03, 0, .268), .0265, 'skin2', 18)       # kariertes Hemd, Hals nach vorn gestreckt
plate(p, s, [(-.008, -.005), (.008, -.005), (.008, .185), (-.008, .185)], 'team2', .003); [disc(p, s, 0, z, .0036, 'tooth', .0055, 1, 10) for z in (.03, .06, .09, .12, .15, .176)]
for q in (1, -1):
    plate(p, s, [(q * .004, .186), (q * .03, .205), (q * .05, .192), (q * .032, .156)], 'team', .007)
    plate(p, s, [(q * .026, .138), (q * .062, .138), (q * .062, .108), (q * .044, .1), (q * .026, .108)], 'team1', .0045); plate(p, s, [(q * .025, .142), (q * .063, .142), (q * .063, .131), (q * .044, .123), (q * .025, .131)], 'team2', .0065); disc(p, s, q * .044, .13, .0032, 'tooth', .0085, 1, 10)
oval(p, [(.2, -.006, .034, .042), (.212, -.006, .033, .038), (.222, -.006, .03, .033)], 'team')
for i, m in enumerate(('red', 'wire2', 'steel')): x = fr(s, -.05, .13) + .0055; cyl(p, (x, -.052 - i * .0045, .128), (x, -.052 - i * .0045, .154), .0019, m, 8)
box(p, (-.096, -.045, .1), (-.045, .045, .175), 'black', .012, seg=3)                                                      # Rückenpolster
for q in (1, -1): tube(p, [(-.104, q * .058, .19), (-.05, q * .061, .214), (.005, q * .065, .206), (fr(s, .068, .168) + .003, q * .068, .168), (fr(s, .07, .12) + .003, q * .07, .12), (fr(s, .073, .095) + .003, q * .073, .095), (fr(s, .077, .068) + .003, q * .077, .068), (.012, q * (at(s, .048)[3] + .004), .048), (-.08, q * .06, .03)], .0065, 'leather', 4)
n0 = len(PARTS[p])                                                  # mannshoher Serverschrank, Schild FredFlix aus labels.png
box(p, (-.15, -.077, -.318), (-.078, .077, .4), 'gun', .004); box(p, (-.1545, -.073, .3525), (-.148, .073, .3985), 'black', .0015)
for q in (1, -1):
    box(p, (-.1545, q * .071 - .005, -.314), (-.148, q * .071 + .005, .3525), 'gun2', .001)
    for k in range(20): box(p, (-.137, q * .0772 - .001, -.28 + k * .032), (-.09, q * .0772 + .001, -.27 + k * .032), 'black', 0)
    for x in (-.138, -.09): cyl(p, (x, q * .062 - .005, -.326), (x, q * .062 + .005, -.326), .0095, 'rubber', 12)
    tube(p, [(-.125, q * .04, .398), (-.125, q * .04, .413), (-.1, q * .04, .413), (-.1, q * .04, .398)], .0032, 'steel', 3)
for k in range(17):                                                 # Einschübe im Wechsel: Festplatten, Lüftung, Netzwerk
    z = -.311 + k * .0388; t = (0, 1, 0, 2)[k % 4]; box(p, (-.1532, -.0645, z), (-.146, .0645, z + .0355), 'dark', .0012)
    if t == 0:
        for i in range(5): y = -.029 + i * .0182; box(p, (-.1552, y, z + .005), (-.152, y + .0162, z + .0305), 'steel', .0008); box(p, (-.1559, y + .002, z + .008), (-.1548, y + .0142, z + .011), 'black', 0); box(p, (-.1559, y + .011, z + .025), (-.1548, y + .0142, z + .0282), ('appg', 'cyan', 'appg', 'orange')[(i + k) % 4], 0)
    elif t == 1:
        for i in range(3): box(p, (-.1542, -.028, z + .006 + i * .009), (-.152, .06, z + .0105 + i * .009), 'black', 0)
    else:
        for i in range(8): y = -.029 + i * .0113; box(p, (-.1542, y, z + .012), (-.152, y + .0085, z + .0205), 'black', 0); box(p, (-.1542, y + .002, z + .0245), (-.152, y + .006, z + .0275), ('appg', 'orange')[i * 5 % 3 == 0], 0)
        for i in range(0, 8, 2): y = -.025 + i * .0113; tube(p, [(-.153, y, z + .016), (-.166, y, z + .012), (-.165, y + .008, z - .004 - i * .0012), (-.166, y + .02, z + .004), (-.153, y + .0226, z + .016)], .0019, ('wire1', 'wire2', 'wire3', 'orange')[i // 2], 4)
    for i, m in enumerate((('cyan', 'appg', 'redl'), ('appg', 'orange', 'cyan'), ('redl', 'cyan', 'appg'))[t]): box(p, (-.1545, -.059 + i * .0085, z + .02), (-.152, -.0535 + i * .0085, z + .0255), m, 0)
    box(p, (-.1545, -.059, z + .008), (-.152, -.036, z + .011), 'cyan' if t else 'appg', 0)
for o in PARTS[p][n0:]:                                             # Schrank steht steiler als der gebeugte Rücken
    for v in o.data.vertices: X, Z = v.co.x + .078, v.co.z; v.co.x = -.078 + X * math.cos(.12) - Z * math.sin(.12); v.co.z = Z * math.cos(.12) + X * math.sin(.12)
p = n + '_head'; head(p, 'skin2', 'hair2', mood=1, neck=(-.052, 0, -.008)); blob(p, 'hair2', [((-.022, 0, .078), (.053, .063, .05))], (), .005, .25)
N = 40; W = [2 * math.pi * i / N for i in range(N)]; X0 = -.004      # brauner Cowboyhut: Krempe seitlich hochgebogen, Krone mit Längskniff
def krempe(k, w, d): return G((X0 + (.066 + .062 * k) * math.cos(w), (.062 + .05 * k) * math.sin(w), .106 + d + .04 * k * k * abs(math.sin(w)) ** 2.5 - .012 * k * math.cos(w) ** 2))
bm = bmesh.new(); O = [[bm.verts.new(krempe(k / 6, w, d)) for w in W] for k, d in [(k, .0022) for k in range(7)] + [(k, -.0022) for k in range(6, -1, -1)]]
for A, B in zip(O, O[1:] + O[:1]):
    for i in range(N): bm.faces.new((A[i], A[(i + 1) % N], B[(i + 1) % N], B[i]))
add(p, bm, 'hut'); tube(p, [(v[0], -v[1], v[2]) for v in [krempe(1, w, 0) for w in W + W[:1]]], .0032, 'hut2', 1)
bm = bmesh.new(); O = []
for z, rx, ry, t in spline([(.1, .0705, .067, 0), (.125, .069, .065, 0), (.15, .066, .061, 0), (.172, .061, .054, .1), (.185, .052, .044, .5), (.189, .038, .031, 1), (.19, .02, .016, 1), (.19, .002, .002, 1)], 3):
    P = [(X0 + rx * math.cos(w), ry * math.sin(w)) for w in W]; O.append([bm.verts.new(G((x, y * (1 - .28 * max(0, min(1, (z - .14) / .04)) * max(0, (x - X0) / .06)), z - t * (.02 * math.exp(-(y / .015) ** 2) + .1 * max(0, x - X0 - .02) * .8)))) for x, y in P])
for A, B in zip(O, O[1:]):
    for i in range(N): bm.faces.new((A[i], A[(i + 1) % N], B[(i + 1) % N], B[i]))
bm.faces.new(O[-1]); bm.faces.new(O[0]); add(p, bm, 'hut')
oval(p, [(.109, X0, .0715, .068), (.116, X0, .0713, .0675), (.123, X0, .0707, .0668)], 'hut2', 32, 1); lathe(p, (X0 + .069, 0, .1165), (1, 0, .05), [(0, .0095), (.003, .0095), (.005, .006)], 'brass', 5)
A = Vector((-.022, .034, .17)); D = Vector((-.1, .16, 1)).normalized()      # Teleskopantenne auf dem Hut
lathe(p, A, D, [(0, .0125), (.014, .0125), (.018, .009), (.026, .0075), (.03, .004)], 'black', 16); lathe(p, A + D * .0155, D, [(0, .0118), (.0022, .0118)], 'cyan', 16)
for z0, z1, r in ((.026, .075, .0034), (.073, .112, .0026), (.11, .146, .0018)): cyl(p, tuple(A + D * z0), tuple(A + D * z1), r, 'steel', 10)
ball(p, tuple(A + D * .15), .0075, 'redl', 12)
tube(p, [(.0, -.07, .075), (.035, -.07, .045), (.06, -.04, .032)], .0025, 'black'); ball(p, (.063, -.034, .032), .006, 'black', 10); lathe(p, (-.006, -.064, .074), (0, -1, 0), [(0, .017), (.01, .016), (.013, .01)], 'black', 16)
K = ('team', 'team1', 'team2'); plaid(n + '_uparm', UA, 6, .016, mats=K); plaid(n + '_forearm', FA, 6, .016, mats=K); band(n + '_forearm', FA, -.134, -.112, 'team2', .004); fist(n + '_hand', 'glove', .95)
leg(n, 'denim', 'denim', 1.3); oval(n + '_shin', wide([(-.106, -.002, .0315, .0315), (-.112, -.004, .037, .035), (-.13, -.005, .0385, .036), (-.15, -.005, .0385, .036), (-.153, -.004, .034, .033)], 1.3), 'denim2', 24, 2); shoe(n, 'tan', k=1.2)

# ---- ELFI: das Haustier (eine Katze auf zwei Beinen)
n = 'elfi'; p = n + '_pelvis'; s = wide(PV, .94); oval(p, s, 'fur');
blob(p, 'fur', (), [([(-.045, 0, .0), (-.1, 0, -.03), (-.15, .01, .01), (-.165, .03, .08), (-.15, .045, .15), (-.165, .05, .2)], [.015, .016, .016, .0155, .015, .013])], .0045, .3)
for a, b, r in (((-.128, .005, -.018), (-.138, .007, -.007), .0185), ((-.164, .024, .057), (-.166, .029, .073), .018), ((-.156, .039, .115), (-.151, .043, .131), .0175)): cyl(p, a, b, r, 'fur2', 14, .002)
ell(p, (-.166, .05, .2), (.016, .016, .02), 'cream')
s = chest(n, 'fur', 'fur', .95); p = n + '_torso'; plate(p, s, [(-.03, .0), (.03, .0), (.043, .06), (.045, .11), (.03, .16), (-.03, .16), (-.045, .11), (-.043, .06)], 'cream', .003)
for z in (.04, .08, .12): plate(p, s, [(-.05, z - .006), (0, z + .002), (.05, z - .006), (.05, z + .008), (0, z + .016), (-.05, z + .008)], 'fur2', .002, -1)
band(p, s, .172, .19, 'team', .007); oval(p, [(.19, -.004, .046, .06), (.205, -.004, .043, .05), (.22, -.004, .036, .04)], 'team', 22); plate(p, s, [(-.055, .176), (.055, .176), (.022, .13), (0, .096), (-.022, .13)], 'team', .008); ball(p, (.068, 0, .152), .0115, 'brass', 14); box(p, (.0755, -.007, .147), (.08, .007, .15), 'black', 0)
p = n + '_head'; E = [((-.004, 0, .082), (.062, .068, .056)), ((.026, 0, .05), (.044, .046, .03))]
blob(p, 'fur', E + sym(((.02, .046, .058), (.03, .024, .024))), [([(-.008, 0, .03), (-.008, 0, -.02)], .027)], .004, .3, 4)
blob(p, 'cream', sym(((.062, .0125, .05), (.017, .016, .0135))) + [((.056, 0, .032), (.015, .018, .012))], (), .0032, .4, 3); ell(p, (.079, 0, .0605), (.006, .0085, .0055), 'pink'); tube(p, [(.079, 0, .055), (.0785, 0, .044)], .0015, 'black'); tube(p, [(.074, .014, .038), (.0775, .006, .0375), (.0785, 0, .044)], .0015, 'black', my=True)
eyes(p, 'fur', None, .02, 0, .029, .085, .0165, E, 'catw')
for q in (1, -1):
    for m, k, o in (('fur', 1, 0), ('pink', .62, .006)):
        bm = bmesh.new(); t = bm.verts.new(G((-.008 + o * .3, q * .056, .122 + .06 * (.55 + .45 * k)))); b = [bm.verts.new(G((-.006 + o * 1.5 + x * k, q * (.044 + y * k), .118))) for x, y in ((.014, 0), (.006, .024), (-.014, .02), (-.016, -.004), (-.006, -.026), (.008, -.02))]
        bm.faces.new(b)
        for i in range(6): bm.faces.new((b[i], b[(i + 1) % 6], t))
        add(p, bm, m, .002, 2, 20)
    for i in range(3): tube(p, [(.064, q * .024, .05 - i * .005), (.066, q * .055, .055 - i * .011), (.058, q * .085, .056 - i * .017)], .0009, 'tooth', 3)
for y in (-.02, 0, .02): tube(p, [(fx(y, .108, E) + .001, y, .11), (fx(y, .122, E) + .002, y * .9, .124), (.0, y * .8, .1385)], .0042, 'fur2', 3)
arm(n, 'fur', 'fur', 'cream', .92); band(n + '_uparm', wide(UA, .92), -.07, -.055, 'fur2', .0015); band(n + '_uparm', wide(UA, .92), -.105, -.09, 'fur2', .0015); band(n + '_forearm', wide(FA, .92), -.06, -.045, 'fur2', .0015); band(n + '_forearm', wide(FA, .92), -.095, -.08, 'fur2', .0015); band(n + '_forearm', wide(FA, .92), -.13, -.112, 'team', .003)
leg(n, 'fur', 'fur', .92); band(n + '_thigh', wide(TH, .92), -.09, -.072, 'fur2', .0015); band(n + '_thigh', wide(TH, .92), -.135, -.118, 'fur2', .0015); band(n + '_shin', wide(SH, .92), -.075, -.058, 'fur2', .0015)
p = n + '_foot'; blob(p, 'cream', [((.03, 0, -.026), (.055, .036, .024)), ((-.01, 0, -.02), (.036, .03, .028))] + [((.076, y, -.032), (.018, .0125, .016)) for y in (-.023, 0, .023)], [([(-.004, 0, .012), (-.004, 0, -.02)], .026)], .004, .3, 3); band(p, [(-.004, -.004, .026, .026), (.02, -.004, .026, .026)], -.002, .016, 'fur', .003)

# ---- CLAUDIA: der Zombie
n = 'claudia'; p = n + '_pelvis'; s = [(-.085, 0, .08, .112), (-.05, 0, .074, .107), (-.01, 0, .067, .1), (.02, 0, .054, .08), (.034, 0, .048, .07), (.05, 0, .043, .064)]; oval(p, s, 'team', 24)
for i in range(14):                                                 # zerfetzter Rocksaum
    a = 2 * math.pi * i / 14; b = a + .42; l = (.035, .012, .05, .022, .03, .008, .044)[i % 7]; P = [(.08 * math.cos(w), .112 * math.sin(w)) for w in (a, b, (a + b) / 2)]; bm = bmesh.new(); O = [bm.verts.new(G((x, y, z))) for (x, y), z in zip(P, (-.08, -.08, -.085 - l))]; I = [bm.verts.new(G((x * .93, y * .93, z))) for (x, y), z in zip(P, (-.08, -.08, -.085 - l))]
    bm.faces.new(O); bm.faces.new(I[::-1]); [bm.faces.new((O[k], I[k], I[(k + 1) % 3], O[(k + 1) % 3])) for k in range(3)]; add(p, bm, 'team')
band(p, s, .02, .034, 'black', .003)
W = [(-.012, 0, .04, .06), (.03, 0, .042, .062), (.08, .003, .05, .076), (.12, .008, .06, .087), (.155, .003, .054, .092), (.182, -.002, .044, .084), (.2, -.005, .033, .056), (.212, -.006, .026, .032)]
s = chest(n, 'team', 'zombie', 1, W); p = n + '_torso'; plate(p, s, [(-.04, .194), (.04, .194), (.028, .168), (.01, .176), (0, .158), (-.014, .172), (-.026, .165)], 'zombie', .003)
plate(p, s, [(.006, .034), (.03, .026), (.05, .04), (.046, .07), (.054, .095), (.034, .102), (.018, .088), (.01, .064)], 'gore', .003)        # Riss mit Rippen
for i in range(4): z = .042 + i * .015; tube(p, [(fr(s, y, z) + .004, y, z + (y - .03) * .25) for y in (.014, .03, .046)], .0034, 'bone', 3)
for z, y in ((.12, -.05), (.06, -.04)): plate(p, s, [(y - .014, z - .008), (y + .016, z - .012), (y + .012, z + .012), (y - .01, z + .008)], 'gore', .002)
for i in range(4): plate(p, s, [(-.03 + i * .02, .06 + i * .02), (-.012 + i * .02, .055 + i * .02), (-.02 + i * .02, .07 + i * .02)], 'gore', .002, -1) if i in (0, 3) else None
p = n + '_head'; head(p, 'zombie', 'hair3', 'gore', .12, -1, .85, white='yell')
for q in (1, -1): torus(p, (fx(.024, .08) - .002, q * .024, .08), .0165, .0038, 'bruise')
box(p, (fx(0, .03) - .006, -.017, .021), (fx(0, .03) + .003, .017, .034), 'gore', .003)
for i in range(5): box(p, (fx(0, .03), -.0145 + i * .006, .028 - (i % 2) * .003), (fx(0, .03) + .0045, -.0095 + i * .006, .0345), 'yell', .001)
tube(p, [(fx(-.036, .1) + .001, -.036, .112), (fx(-.04, .06) + .001, -.04, .058)], .0022, 'gore')
for i in range(4): z = .105 - i * .012; tube(p, [(fx(-.032, z) + .002, -.031, z), (fx(-.042, z) + .002, -.043, z - .002)], .0016, 'black', 2)
blob(p, 'hair3', [((-.02, 0, .1), (.067, .069, .062)), ((-.046, 0, .055), (.04, .062, .06))], [([(.0, q * .058, .12), (.012, q * .068, .07), (.006, q * .066, .01), (.016, q * .07, -.035 - o)], [.016, .015, .012, .005]) for q, o in ((1, 0), (-1, .02))] + [([(-.055, y, .06), (-.066, y * 1.15, .0), (-.06 - abs(y) * .1, y * 1.3, -.06 - o)], [.02, .017, .005]) for y, o in ((-.045, .01), (-.022, .03), (0, .015), (.022, .035), (.045, .0))] + [([(.02, .02, .148), (.052, .034, .13), (.06, .044, .098)], [.012, .009, .003]), ([(.0, -.02, .155), (.03, -.05, .16), (.05, -.06, .15)], [.01, .006, .002]), ([(-.02, .02, .155), (-.02, .05, .172), (-.01, .07, .175)], [.01, .006, .002])], .004, .25, 2)
arm(n, 'team', 'zombie', 'zombie', .84, True); band(n + '_forearm', wide(FA, .84), -.11, -.05, 'cream', .003); band(n + '_forearm', wide(FA, .84), -.09, -.078, 'gore', .0036)
leg(n, 'zombie', 'zombie', .84); band(n + '_thigh', wide(TH, .84), -.15, -.105, 'cream', .003); plate(n + '_shin', wide(SH, .84), [(-.012, -.09), (.006, -.1), (.014, -.06), (0, -.045)], 'gore', .003); shoe(n, 'black', k=.9)

# ---- EIERMANN: der Hühnerkönig
n = 'eiermann'; p = n + '_pelvis'; s = [(-.055, 0, .04, .05), (-.03, 0, .066, .083), (.01, 0, .078, .098), (.05, 0, .078, .098)]; oval(p, s, 'egg', 24)
S = [(-.03, .003, .078, .098), (.01, .006, .085, .107), (.05, .008, .084, .108), (.1, .006, .074, .1), (.15, .002, .058, .088), (.185, -.002, .045, .072), (.21, -.004, .035, .045), (.225, -.004, .03, .034)]
s = chest(n, 'egg', 'egg', 1, S); p = n + '_torso'
for z, m in ((.03, 0), (.058, 1), (.086, 0), (.114, 1)):            # Brustfedern
    for i in range(5 - m): y = (i - (4 - m) / 2) * .026; plate(p, s, [(y - .013, z + .014), (y - .012, z), (y, z - .011), (y + .012, z), (y + .013, z + .014)], 'cream' if (i + m) % 2 else 'egg', .004)
cape(p, [(.205, -.004, .05, .062), (.17, -.004, .075, .112), (.08, -.01, .098, .125), (-.04, -.02, .118, .13), (-.2, -.03, .14, .14)], 'team', 1.35); cape(p, [(-.19, -.03, .142, .142), (-.215, -.03, .146, .146)], 'cream', 1.36, .01)
for i in range(16):
    a = 2 * math.pi * i / 16; ell(p, (-.004 + .05 * math.cos(a), .066 * math.sin(a), .195 - .01 * math.cos(a)), (.0165, .0165, .0145), 'cream', seg=10)
    if i % 2: ell(p, (-.004 + .064 * math.cos(a), .08 * math.sin(a), .198 - .01 * math.cos(a)), (.004, .004, .006), 'black', seg=8)
tube(p, [(fr(s, .04, .175) + .008, y, z) for y, z in ((-.045, .18), (-.025, .15), (0, .138), (.025, .15), (.045, .18))], .0035, 'brass'); ell(p, (fr(s, 0, .12) + .012, 0, .118), (.009, .017, .022), 'brass')
p = n + '_head'; E = [((0, 0, .058), (.058, .056, .058)), ((-.002, 0, .088), (.05, .048, .066))]; blob(p, 'egg', E, [([(-.006, 0, .02), (-.006, 0, -.03)], .028)], .0042, .28, 5); eyes(p, 'egg', 'cream', .02, -1, .024, .088, .0155, E)
bm = bmesh.new(); t = bm.verts.new(G((.104, 0, .056))); b = [bm.verts.new(G((.046, .021 * math.cos(a), .064 + .015 * math.sin(a)))) for a in [2 * math.pi * i / 12 for i in range(12)]]; bm.faces.new(b); [bm.faces.new((b[i], b[(i + 1) % 12], t)) for i in range(12)]; add(p, bm, 'beak', .003, 2, 20)
bm = bmesh.new(); t = bm.verts.new(G((.086, 0, .042))); b = [bm.verts.new(G((.046, .016 * math.cos(a), .048 + .009 * math.sin(a)))) for a in [2 * math.pi * i / 10 for i in range(10)]]; bm.faces.new(b); [bm.faces.new((b[i], b[(i + 1) % 10], t)) for i in range(10)]; add(p, bm, 'beak', .003, 2, 20)
blob(p, 'comb', sym(((.06, .009, .022), (.009, .0085, .02))), (), .0035, .35, 3); blob(p, 'comb', [((.03, 0, .158), (.014, .008, .02)), ((.008, 0, .168), (.016, .008, .027)), ((-.016, 0, .164), (.015, .008, .024)), ((-.036, 0, .15), (.013, .008, .018))], (), .0036, .35, 2)
crown(p, -.003, .134, .043, h=.026)
a = 'egg'; oval(n + '_uparm', UA, a); p = n + '_forearm'; oval(p, FA, a)
for q, pa, zz in ((UA, '_uparm', (-.03, -.07, -.11)), (FA, '_forearm', (-.02, -.055, -.09))):                 # Flügelfedern
    for i, z in enumerate(zz): ell(n + pa, (-.016, .012, z - .012), (.024, .023, .032), 'cream' if i % 2 else 'egg')
band(p, FA, -.13, -.112, 'brass', .004); fist(n + '_hand', 'beak')
p = n + '_thigh'; oval(p, wide(TH, 1.12)[:4] + [(-.15, .002, .03, .03), (-.17, .002, .018, .018)], 'egg'); [ell(p, (.004 + .02 * math.cos(w), .03 * math.sin(w), -.135), (.02, .018, .026), 'cream', seg=12) for w in (0, 1.57, 3.14, 4.71)]; cyl(p, (0, 0, -.14), (0, 0, -.175), .0135, 'beak', 12)
p = n + '_shin'; oval(p, [(.014, 0, .008, .008), (.0, 0, .0175, .0175), (-.03, 0, .0135, .0135), (-.12, 0, .0125, .0125), (-.155, 0, .016, .016)], 'beak'); [torus(p, (0, 0, -.03 - i * .02), .0135, .0028, 'beak', 1, 12) for i in range(6)]
p = n + '_foot'; blob(p, 'beak', (), [([(0, 0, .01), (.0, 0, -.034)], [.015, .017])] + [([(0, 0, -.036), (.05, y * .6, -.034), (.092, y, -.04)], [.015, .0125, .0095]) for y in (-.042, 0, .042)] + [([(0, 0, -.036), (-.045, 0, -.04)], [.014, .009])], .004, .3, 2)
for y in (-.042, 0, .042): lathe(p, (.094, y, -.041), (1, y * 5, -.25), [(0, .007), (.018, .001)], 'black', 8)

# ---- ÜNI: der Photovoltaik-König
n = 'ueni'; s = hips(n, 'navy', 'black'); p = n + '_pelvis'; box(p, (-.026, .083, -.05), (.03, .108, .024), 'white', .005, seg=2); [box(p, (-.014 + i * .01, .1075, -.004), (-.008 + i * .01, .1095, .014), 'green', 0) for i in range(4)]; box(p, (-.016, .1075, -.036), (.02, .1095, -.014), 'hazard', .001)
s = chest(n, 'team', 'skin3'); p = n + '_torso'; band(p, s, .03, .046, 'refl', .003); band(p, s, .1, .116, 'refl', .003)
for y in (.052,): plate(p, s, [(y - .008, .116), (y + .008, .116), (y + .004, .186), (y - .012, .188)], 'refl', .003, my=True); plate(p, s, [(y - .008, .116), (y + .008, .116), (y + .004, .186), (y - .012, .188)], 'refl', .003, -1, True)
disc(p, s, 0, .148, .015, 'brass', .007); [plate(p, s, [(math.cos(a - .16) * .018, .148 + math.sin(a - .16) * .018), (math.cos(a + .16) * .018, .148 + math.sin(a + .16) * .018), (math.cos(a) * .029, .148 + math.sin(a) * .029)], 'brass', .006) for a in [math.pi * i / 5 for i in range(10)]]
def solar(p, M, w, h, nx, nz):                                      # Solarmodul: Rahmen, Zellen, Leiterbahnen; M: (u, v, Dicke) -> Spiel
    def q(a, b, mat, bev):
        bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1)
        for v in bm.verts: v.co = G(M(*[(a[i] + b[i]) / 2 + v.co[i] * (b[i] - a[i]) for i in range(3)]))
        add(p, bm, mat, bev, 1)
    q((-w, -h, 0), (w, h, .008), 'armor', .0015); [q((a, -h, .0), (a + .005, h, .0095), 'alu', 0) for a in (-w, w - .005)]; [q((-w, a, .0), (w, a + .005, .0095), 'alu', 0) for a in (-h, h - .005)]; q((-w + .005, -h + .005, .007), (w - .005, h - .005, .0088), 'tooth', 0); cw, ch = (2 * w - .012) / nx, (2 * h - .012) / nz
    for i in range(nx):
        for k in range(nz):
            u, v = -w + .006 + i * cw, -h + .006 + k * ch; q((u + .0007, v + .0007, .008), (u + cw - .0007, v + ch - .0007, .0102), 'pv', 0); [q((u + cw * f - .0003, v + .001, .0098), (u + cw * f + .0003, v + ch - .001, .0106), 'steel', 0) for f in (.33, .67)]
solar(p, lambda u, v, t: (-.1 - t * .96 - v * .28, u, .13 + v * .96 - t * .28), .125, .105, 6, 5)
for y in (-.05, .05): tube(p, [(-.05, y, .16), (-.085, y, .165), (-.118, y, .19)], .0045, 'alu'); tube(p, [(-.045, y, .05), (-.07, y, .05), (-.085, y, .07)], .0045, 'alu')
tube(p, [(-.07, .03, .06), (-.09, .06, .02), (-.05, .095, -.005), (.0, .1, -.02)], .0038, 'cable')
p = n + '_head'; head(p, 'skin3', 'hair2', mood=1, nose=1.1); blob(p, 'hair2', [((-.018, 0, .1), (.066, .066, .058)), ((-.034, 0, .07), (.042, .061, .045))], (), .0045, .25); blob(p, 'hair2', sym(((.066, .012, .045), (.008, .014, .0055))), (), .003, .5, 2)
crown(p, -.012, .132, .055, h=.034, gem='pv'); lathe(p, (.05, 0, .152), (1, 0, .1), [(0, .013), (.004, .012), (.006, .006)], 'sun', 18)
arm(n, 'team', 'team', 'glove', cuff='refl'); p = n + '_uparm'; band(p, UA, -.09, -.075, 'refl', .003); solar(p, lambda u, v, t: (u, .024 + v * .75 + t * .66, .022 - v * .66 + t * .75), .032, .03, 3, 3)
leg(n, 'navy', 'navy'); band(n + '_shin', SH, -.095, -.08, 'refl', .003); shoe(n, 'leather', top='leather')

# ---- ROSI: von Kopf bis Fuß rosa
n = 'rosi'; p = n + '_pelvis'; s = [(-.07, 0, .092, .122), (-.045, 0, .08, .11), (-.01, 0, .066, .099), (.018, 0, .052, .078), (.034, 0, .045, .067), (.05, 0, .041, .062)]; oval(p, s, 'team', 28); band(p, s, -.074, -.06, 'pink2', .003, 28); band(p, s, .02, .036, 'pink2', .004); x = fr(s, 0, .028); torus(p, (x + .006, 0, .028), .0105, .0028, 'brass')
s = chest(n, 'team', 'pink', 1, W); p = n + '_torso'
heart = [(.0165 * math.sin(a) ** 3 * 1.5, .128 + (13 * math.cos(a) - 5 * math.cos(2 * a) - 2 * math.cos(3 * a) - math.cos(4 * a)) * .00145) for a in [2 * math.pi * i / 28 for i in range(28)]]; plate(p, s, heart, 'pink3', .005)
oval(p, [(.205, -.005, .034, .04), (.212, -.005, .036, .042), (.22, -.005, .031, .035)], 'pink2'); [ball(p, (-.004 + .038 * math.cos(a), .046 * math.sin(a), .206 - .008 * math.cos(a)), .0052, 'tooth', 10) for a in [2 * math.pi * i / 18 for i in range(18)]]
p = n + '_head'; head(p, 'pink', 'pink2', 'pink2', 0, 1, .8)
for q in (1, -1): ell(p, (fx(.034, .05) - .002, q * .035, .052), (.004, .009, .006), 'pink2', seg=12); [tube(p, [(fx(y, .09) + .004, q * y, .091), (fx(y, .09) + .012, q * (y + .004), .098)], .0014, 'black', 2) for y in (.016, .024, .032)]
blob(p, 'pink3', [((-.018, 0, .104), (.067, .068, .06)), ((-.036, 0, .07), (.042, .062, .05))] + sym(((-.02, .088, .1), (.028, .028, .028)), ((-.026, .1, .062), (.022, .021, .036)), ((-.028, .104, .022), (.014, .013, .026))), [([(.036, -.034, .128), (.05, 0, .135), (.05, .034, .115)], [.014, .013, .006])], .0045, .22, 4)
for q in (1, -1): torus(p, (-.018, q * .068, .1), .013, .005, 'team', 0, 12)
for q in (1, -1): prof(p, [(.012, .16), (-.0, .158), (-.03, .184), (-.004, .196), (.03, .19), (.036, .17)], q * .006, q * .042, 'team', .008, 3)
ball(p, (.006, 0, .172), .0125, 'pink2', 12)
arm(n, 'pink', 'pink', 'pink', .84, cuff='team'); oval(n + '_uparm', [(.03, 0, .02, .02), (.012, 0, .04, .04), (-.02, 0, .045, .045), (-.045, 0, .032, .032)], 'team'); leg(n, 'pink', 'pink', .86); shoe(n, 'pink2', 'tooth', 'team', .92); band(n + '_shin', wide(SH, .86), -.15, -.07, 'pink2', .004)

# ---- RUDI: der Anwalt mit Aktenkoffer
n = 'rudi'; hips(n, 'team', 'black'); p = n + '_pelvis'
bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1); bmesh.ops.subdivide_edges(bm, edges=bm.edges, cuts=7, use_grid_fill=True)
for v in bm.verts: v.co = G((v.co.x * .19, .128 + v.co.y * .04, -.1025 + v.co.z * .125))
add(p, bm, 'case'); box(p, (-.097, .1255, -.167), (.097, .1305, -.038), 'brass', .002)      # Aktenkoffer an der Hüfte
for x in (-.09, .09):
    for z in (-.16, -.045): box(p, (x - .011, .106, z - .011), (x + .011, .15, z + .011), 'brass', .004, seg=2)
for x in (-.05, .05): box(p, (x - .011, .147, -.062), (x + .011, .152, -.046), 'brass', .0015); tube(p, [(x * .56, .128, -.04), (x * .56, .128, -.026)], .004, 'brass')
tube(p, [(-.03, .128, -.026), (-.024, .128, -.014), (0, .128, -.011), (.024, .128, -.014), (.03, .128, -.026)], .0055, 'leather'); tube(p, [(-.06, .125, -.04), (-.056, .108, .0), (-.03, .088, .03)], .004, 'leather'); tube(p, [(.06, .125, -.04), (.054, .108, .0), (.03, .088, .03)], .004, 'leather')
s = chest(n, 'team', 'skin'); p = n + '_torso'; plate(p, s, [(-.034, .198), (.034, .198), (.026, .15), (.006, .07), (-.006, .07), (-.026, .15)], 'shirt', .004); plate(p, s, [(-.007, .193), (.007, .193), (.0055, .182), (.0125, .1), (0, .08), (-.0125, .1), (-.0055, .182)], 'red', .009)
plate(p, s, [(.03, .2), (.05, .19), (.058, .155), (.045, .152), (.047, .142), (.008, .066), (.004, .072), (.022, .14)], 'lapel', .008, my=True); [disc(p, s, .0, z, .0052, 'brass', .006) for z in (.05, .026)]
plate(p, s, [(.056, .13), (.082, .134), (.08, .15), (.072, .143), (.066, .152), (.06, .142)], 'shirt', .006); plate(p, s, [(.04, .03), (.07, .034), (.07, .044), (.04, .04)], 'lapel', .005, my=True)
oval(p, [(.2, -.005, .034, .04), (.212, -.004, .033, .036), (.228, -.004, .0305, .031)], 'shirt')
p = n + '_head'; head(p, 'skin', 'grey', mood=-1); glasses(p, 'brass'); blob(p, 'grey', [((-.02, 0, .1), (.066, .066, .06)), ((-.034, 0, .07), (.042, .062, .045))], [([(.034, .03, .138), (.052, .0, .142), (.046, -.036, .128), (.01, -.06, .112)], [.012, .015, .014, .01]), ([(.0, .03, .15), (.01, -.01, .16), (-.01, -.045, .142)], .012)], .0042, .25, 3)
arm(n, 'team', 'team', 'skin', cuff='shirt'); [ball(n + '_forearm', (-.012 - i * .001, .022, -.108 + i * .011), .0028, 'brass', 8) for i in range(3)]; leg(n, 'team', 'team'); shoe(n, 'polish', 'black')

# ---- SCHNECKCHEN: immer entspannt
n = 'schneck'; s = hips(n, 'olive', 'hemp', buckle=None); p = n + '_pelvis'; tube(p, [(.06, .004, .026), (.066, .012, .0), (.062, .016, -.03)], .003, 'hemp'); tube(p, [(.06, -.004, .026), (.066, -.01, .004), (.062, -.012, -.022)], .003, 'hemp')
s = chest(n, 'team', 'skin2'); p = n + '_torso'
for z0, z1, m in ((-.01, .012, 'rgreen'), (.024, .044, 'ryel'), (.056, .074, 'rred')): band(p, s, z0, z1, m, .002)
leaf = []                                                           # Hanfblatt auf der Brust
for a, l in ((-125, .016), (-75, .028), (-38, .036), (0, .043), (38, .036), (75, .028), (125, .016)): r = math.radians(a); leaf.append(((math.sin(r - .16) * l * .5, math.cos(r - .16) * l * .5), (math.sin(r) * l, math.cos(r) * l), (math.sin(r + .16) * l * .5, math.cos(r + .16) * l * .5)))
for i, q in enumerate(leaf): plate(p, s, [(0, .118)] + [(y, .118 + z) for y, z in q], 'leaf', .0035 + .0003 * i)
plate(p, s, [(-.0014, .118), (.0014, .118), (.0014, .1), (-.0014, .1)], 'leaf', .005)
q = [(-.1 - .012 * math.sin(i * .2), (.066 - .0036 * i) * math.cos(i * .52), .105 + (.066 - .0036 * i) * math.sin(i * .52)) for i in range(18)]; blob(p, 'shell', [((-.087, 0, .105), (.034, .058, .058))], [(q, [.027 - .0008 * i for i in range(18)])], .0048, .3, 2)        # Schneckenhaus als Rucksack
tube(p, [(a - .0235, b * 1.02, .105 + (c - .105) * 1.02) for a, b, c in q], .0042, 'shell2', 3); tube(p, [(.02, .07, .19), (.066, .066, .14), (.056, .078, .05), (-.02, .09, .03), (-.08, .05, .05)], .0058, 'hemp', my=True)
p = n + '_head'; head(p, 'skin2', 'hair1', lid=.5, mood=1, white='pinkw')
C = [(.108, -.012, .067, .064), (.124, -.016, .072, .069), (.148, -.024, .07, .066), (.17, -.034, .052, .049), (.184, -.04, .022, .021)]; oval(p, C, 'rgreen', 24); band(p, C, .108, .12, 'rred', .003); band(p, C, .124, .134, 'ryel', .0015); band(p, C, .15, .16, 'rred', .0015)
for i in range(11): a = math.radians(70 + i * 22); y, x = math.sin(a), math.cos(a); l = (.1, .125, .11, .135)[i % 4]; blob(p, 'hair1' if i % 3 else 'dread', (), [([(-.012 + x * .055, y * .056, .105), (-.016 + x * .068, y * .069, .06), (-.018 + x * .072, y * .074, .11 - l * .8), (-.016 + x * .075, y * .076, .11 - l * 1.1)], [.01, .0105, .0098, .0065])], .004, .3, 1)
x = fx(.012, .03) + .004; cyl(p, (x - .004, .012, .031), (x + .036, .022, .036), .0032, 'shirt', 10, 0, False, .0046); cyl(p, (x + .036, .022, .036), (x + .041, .0233, .0365), .0047, 'orange', 10); blob(p, 'hair1', [((fx(0, .012) - .006, 0, .008), (.01, .012, .014))], (), .003, .5, 2)
arm(n, 'team', 'skin2', 'skin2', .92, True); [band(n + '_forearm', wide(FA, .92), -.128 + i * .009, -.121 + i * .009, m, .003) for i, m in enumerate(('rred', 'ryel', 'rgreen'))]; leg(n, 'olive', 'olive', .98, bare='skin2')
p = n + '_foot'; blob(p, 'skin2', [((.03, 0, -.022), (.048, .029, .015)), ((-.02, 0, -.018), (.03, .025, .02))] + [((.078, -.02 + i * .0105, -.027), (.012, .0062, .0075)) for i in range(5)], [([(-.004, 0, .012), (-.004, 0, -.018)], .0225)], .0036, .3, 3); loft(p, [(-.05, -.052, .096, .035), (-.036, -.054, .098, .037)], 'hemp', .003, 1, .75); tube(p, [(.034, -.034, -.036), (.036, -.024, -.012), (.038, 0, -.004), (.036, .024, -.012), (.034, .034, -.036)], .0065, 'leather')

# ---- JOHNNY: Herr der Dinge
n = 'johnny'; s = hips(n, 'dark2', 'leather', 1.02); p = n + '_pelvis'
oval(p, [(-.085, 0, .078, .113), (-.04, 0, .071, .108), (-.01, 0, .065, .1), (.02, 0, .056, .082)], 'dark2', 24); band(p, [(-.085, 0, .078, .113), (-.04, 0, .071, .108)], -.085, -.076, 'brass', .002)
x = .073; torus(p, (x, .045, -.004), .0105, .003, 'brass'); tube(p, [(x, .045, -.014), (x + .003, .045, -.048)], .0028, 'brass'); [box(p, (x, .046, z - .003), (x + .006, .056, z + .001), 'brass', .001) for z in (-.036, -.046)]           # Dinge am Gürtel: Schlüssel, Zahnrad, Trank
lathe(p, (.069, -.045, -.012), (1, 0, 0), [(0, .016), (.006, .016)], 'steel', 16); [box(p, (.069, -.045 + .017 * math.cos(a) - .003, -.012 + .017 * math.sin(a) - .003), (.075, -.045 + .017 * math.cos(a) + .003, -.012 + .017 * math.sin(a) + .003), 'steel', .001) for a in [math.pi * i / 4 for i in range(8)]]; lathe(p, (.074, -.045, -.012), (1, 0, 0), [(0, .006), (.002, .005)], 'black', 12)
lathe(p, (.01, .114, -.035), (0, 0, 1), [(0, .012), (.004, .016), (.02, .015), (.028, .007), (.04, .007), (.042, .0085), (.046, .0085)], 'green', 16); lathe(p, (.01, .114, .008), (0, 0, 1), [(0, .0078), (.01, .007)], 'wood', 12); tube(p, [(.01, .092, .024), (.01, .114, .006)], .003, 'leather')
s = chest(n, 'dark2', 'skin'); p = n + '_torso'; plate(p, s, [(-.006, .0), (.006, .0), (.006, .19), (-.006, .19)], 'brass', .003); band(p, s, -.004, .006, 'brass', .003)
torus(p, (fr(s, 0, .13) + .013, 0, .125), .027, .0075, 'gold', 0, 24); [box(p, (fr(s, 0, .13) + .0195, .027 * math.cos(a) - .0018, .125 + .027 * math.sin(a) - .0035), (fr(s, 0, .13) + .0215, .027 * math.cos(a) + .0018, .125 + .027 * math.sin(a) + .0035), 'orange', 0) for a in [math.pi * i / 6 for i in range(12)]]      # der Ring
tube(p, [(.066, .018, .148), (.056, .036, .172), (.026, .046, .198)], .0028, 'gold', my=True)
cape(p, [(.2, -.004, .048, .062), (.172, -.004, .074, .115), (.08, -.01, .09, .124), (-.05, -.02, .106, .132), (-.27, -.035, .135, .15)], 'team', 1.4, zig=.0); cape(p, [(-.262, -.035, .1365, .1515), (-.278, -.035, .138, .153)], 'brass', 1.4, .006)
blob(p, 'team', [((-.052, 0, .196), (.034, .056, .024)), ((-.078, 0, .176), (.024, .04, .026))], [([(.034, .048, .18), (.012, .064, .196), (-.03, .058, .206)], [.012, .016, .018]), ([(.034, -.048, .18), (.012, -.064, .196), (-.03, -.058, .206)], [.012, .016, .018])], .005, .3, 4)        # Kapuze
for q in (1, -1): lathe(p, (fr(s, .046, .176) + .006, q * .046, .178), (1, 0, .3), [(0, .0105), (.005, .009), (.007, .004)], 'gold', 14)
p = n + '_head'; head(p, 'skin', 'hair4', mood=-1, nose=1.1)
blob(p, 'hair4', [((-.02, 0, .1), (.067, .068, .062)), ((-.042, 0, .056), (.04, .062, .062)), ((-.04, 0, .01), (.03, .054, .03))], [([(.02, q * .052, .128), (.022, q * .065, .09), (.004, q * .066, .04), (-.004, q * .06, -.006)], [.013, .012, .013, .008]) for q in (1, -1)], .0044, .24, 3)
blob(p, 'hair4', [((.03, 0, .016), (.036, .041, .017)), ((.046, 0, .008), (.018, .022, .017))] + sym(((.066, .012, .044), (.007, .0135, .0048)), ((.018, .046, .034), (.02, .007, .022)), ((.057, .025, .032), (.007, .006, .012))), (), .0035, .3, 2)
torus(p, (-.01, 0, .118), .0685, .0036, 'gold', 1, 28); lathe(p, (.057, 0, .119), (1, 0, 0), [(0, .009), (.004, .0085), (.0065, .004)], 'eye', 14)
arm(n, 'dark2', 'leather', 'skin', 1.0, cuff='gold'); p = n + '_uparm'; oval(p, [(.04, .0, .018, .018), (.026, .002, .04, .042), (.0, .002, .046, .049), (-.022, .002, .045, .048)], 'gold'); band(p, [(-.03, .002, .045, .048), (-.02, .002, .045, .048)], -.028, -.019, 'team', .002); band(n + '_forearm', FA, -.03, -.018, 'gold', .003); ring(n + '_hand', (.012, .0065, -.191), (.5, 0, 1), .0095, .002, 'gold', 14)
leg(n, 'dark2', 'leather'); band(n + '_shin', SH, -.02, -.006, 'gold', .003); shoe(n, 'leather', 'black', 'leather')

# ------------------------------------------------------------------ Auswerten: gewichtete Normalen, Umgebungsverdeckung, Export
bpy.context.view_layer.update(); dg = bpy.context.evaluated_depsgraph_get()
GROUP = {n: n.split('_')[0] for n in PARTS if n.split('_')[0] in ('rifle', 'pistol', 'smg', 'shotgun', 'sniper')}
tri = {}
for n, obs in PARTS.items():
    if n == '_cut': continue
    L = tri[n] = []
    for o in obs:
        e = o.evaluated_get(dg); me = e.to_mesh(); me.calc_loop_triangles(); names = [s.material.name if s.material else None for s in o.material_slots]
        nf = [None] * len(me.polygons); vf = [[] for _ in me.vertices]
        for q in me.polygons:
            nf[q.index] = (q.normal.copy(), q.area)
            for v in q.vertices: vf[v].append(q.index)
        cache = {}
        for t in me.loop_triangles:
            f = t.polygon_index; N = nf[f][0]; vs = []
            for v in t.vertices:
                k = (v, f)
                if k not in cache:
                    a = Vector((0, 0, 0))
                    for g in vf[v]:
                        if nf[g][0].dot(N) > .62: a += nf[g][0] * nf[g][1]
                    cache[k] = a.normalized() if a.length > 1e-12 else N
                vs.append((me.vertices[v].co.copy(), cache[k]))
            L.append((vs, names[min(me.polygons[f].material_index, len(names) - 1)] or names[0]))
        e.to_mesh_clear()
import random; random.seed(1)
DIRS = []
for i in range(40): z = 1 - (i + .5) / 40; a = i * 2.39996; r = math.sqrt(1 - z * z); DIRS.append(Vector((r * math.cos(a), r * math.sin(a), z)))
out = []; total = 0
for n in tri:
    g = GROUP.get(n, n); vv = []; ff = []
    for m in tri:
        if GROUP.get(m, m) == g:
            for vs, _ in tri[m]: ff.append((len(vv), len(vv) + 1, len(vv) + 2)); vv += [q[0] for q in vs]
    bvh = BVHTree.FromPolygons(vv, ff); rad = .06; index = {}; verts = []; idx = []
    for vs, mat in tri[n]:
        base = mat[:-5] if mat.endswith('_edge') else mat; col, art, edge = MATS[base]; c = edge if mat.endswith('_edge') else col
        for co, no in vs:
            k = (*[round(x * 1e5) for x in co], *[round(x * 60) for x in no], mat)
            if k not in index:
                T = no.orthogonal().normalized(); B = no.cross(T); s = co + no * .0008; hit = 0; w = 0
                for d in DIRS:
                    h = bvh.ray_cast(s, T * d.x + B * d.y + no * d.z, rad); w += d.z
                    if h[0] is not None: hit += d.z * (1 - h[3] / rad)
                ao = 1 if art in (4, 5) else max(.15, 1 - 1.25 * hit / w)
                index[k] = len(verts); verts.append(struct.pack('<3f3bB4B', co.x, -co.y, co.z, *[max(-127, min(127, round(x * 127))) for x in (no.x, -no.y, no.z)], art, *[round(255 * x) for x in c], round(255 * ao)))
            idx.append(index[k])
    # Drehsinn: Spiegelung y -> -y ausgleichen
    idx = [q for i in range(0, len(idx), 3) for q in (idx[i], idx[i + 2], idx[i + 1])]
    out.append((n, verts, idx)); total += len(idx) // 3; print(f'{n:14s} {len(verts):6d} Punkte {len(idx)//3:6d} Dreiecke')
with open(os.path.join(HERE, 'models.bin'), 'wb') as f:
    f.write(struct.pack('<4sI', b'JSM1', len(out)))
    for n, v, i in out: f.write(struct.pack('<16sII', n.encode(), len(v), len(i))); f.write(b''.join(v)); f.write(struct.pack(f'<{len(i)}I', *i))
print('Gesamt', total, 'Dreiecke')

# ------------------------------------------------------------------ Übersicht in der .blend-Datei: Waffen nebeneinander, Figuren zusammengesetzt
def place(n, M, copy=False):
    e = bpy.data.objects.new('Halter_' + n, None); scene.collection.objects.link(e); e.matrix_world = M; e.empty_display_size = .02
    for o in PARTS[n]:
        if copy: q = o.copy(); bpy.data.collections[n].objects.link(q); q.parent = e
        else: o.parent = e
rows = {'rifle': 1.15, 'pistol': .92, 'smg': .68, 'shotgun': .42, 'sniper': .16}
for n in list(PARTS):
    g = GROUP.get(n, n)
    if g in rows: place(n, Matrix.Translation((.35, .0, rows[g])))
place('nade', Matrix.Translation((1.2, 0, .9))); place('c4', Matrix.Translation((1.2, 0, .66)) @ Matrix.Rotation(1.2, 4, 'X'))
place('hand_r', Matrix.Translation((1.5, 0, 1.15))); place('hand_l', Matrix.Translation((1.75, 0, .75)))
for k, (r, sy, hy) in enumerate((('chris', .128, .056), ('fred', .118, .052), ('elfi', .11, .05), ('claudia', .102, .046), ('eiermann', .112, .055), ('ueni', .118, .052), ('rosi', .102, .047), ('rudi', .118, .052), ('schneck', .114, .052), ('johnny', .118, .052))):
    X = Matrix.Translation((-1.75 + k * .5, 0, -1.05)) @ Matrix.Rotation(-1.1, 4, 'Z')
    for n, z in (('pelvis', .38), ('torso', .425), ('head', .675)): place(f'{r}_{n}', X @ Matrix.Translation((0, 0, z)))
    for n, y, z in (('uparm', sy, .597), ('forearm', sy, .447), ('hand', sy, .447), ('thigh', hy, .375), ('shin', hy, .2), ('foot', hy, .05)):
        place(f'{r}_{n}', X @ Matrix.Translation((0, -y, z))); place(f'{r}_{n}', X @ Matrix.Translation((0, y, z)) @ Matrix.Scale(-1, 4, (0, 1, 0)), True)
c = bpy.data.collections.get('_cut')
if c: c.hide_viewport = False; c.hide_render = True
cam = bpy.data.objects.new('Kamera', bpy.data.cameras.new('Kamera')); scene.collection.objects.link(cam); cam.location = (.45, -4.3, .15); cam.rotation_euler = (math.pi / 2, 0, 0); cam.data.lens = 42; scene.camera = cam
for loc, en, sz in (((1.5, -2, 2.5), 60, 1.5), ((-2, -1.5, 1), 25, 1), ((0, 1.5, 2), 40, 1)):
    l = bpy.data.objects.new('Licht', bpy.data.lights.new('Licht', 'AREA')); l.data.energy = en; l.data.size = sz; l.location = loc; scene.collection.objects.link(l); l.rotation_euler = (Vector((.2, 0, .4)) - l.location).to_track_quat('-Z', 'Y').to_euler()
w = bpy.data.worlds.new('Welt'); scene.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (.05, .06, .08, 1)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, 'johnnys_shooter.blend'))
if '--bild' in sys.argv:
    scene.render.engine = 'CYCLES'; scene.cycles.samples = 24; scene.cycles.use_denoising = True; scene.render.resolution_x = 1800; scene.render.resolution_y = 1350; scene.render.filepath = sys.argv[-1]; bpy.ops.render.render(write_still=True)
