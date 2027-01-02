"""Malt die Schriftzüge für Fred: Serverschild FredFlix und Hosenbein Knuddels -> models/labels.png (wird ins Spiel eingebettet).
Aufruf: python3 models/build_labels.py    Braucht: python3-pil, python3-numpy, python3-scipy"""
import os, numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import distance_transform_edt as edt
HERE = os.path.dirname(os.path.abspath(__file__)); W = 1024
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
if __name__ == '__main__':                                          # untereinander, je 320 hoch, Reihenfolge wie im enum in main.c
    out = Image.new('RGBA', (W, 640)); out.paste(balken('FredFlix', (232, 18, 28)), (0, 0)); out.paste(balken('Knuddels', (255, 214, 0), (12, 14, 34)), (0, 320))
    out.save(f'{HERE}/labels.png', optimize=True)
