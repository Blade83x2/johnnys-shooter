"""Schreibt models/README.md und models/bilder/ aus den Aufnahmen des Spiels.
Aufruf: make modellbilder    Braucht: python3-pil
Texte hier ändern, nicht in der README: sie wird jedes Mal neu erzeugt."""
import os, sys
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); SRC = sys.argv[1]; OUT = os.path.join(HERE, 'bilder')
FIGUREN = {
    'chris': 'Karohemd, Schal, Dutt und langer Bart. Am Dynamitgürtel hängen Bierdosenbombe und Handy, auf dem Rücken prangt ein Smiley.',
    'fred': 'Cowboy mit Headset und Laptop. Er geht gebückt, weil er einen mannshohen Serverschrank mit Antenne auf dem Rücken trägt.',
    'elfi': 'Getigerte Katze auf zwei Beinen, mit blauem Halstuch und langem Schwanz.',
    'claudia': 'Grüne Haut, zerrissenes lila Kleid, Verbände und der Schriftzug „JohnDEAD“ auf dem Rücken.',
    'eiermann': 'Huhn mit Krone, Federn und rotem Königsumhang.',
    'ueni': 'Krone, Arbeitskleidung mit Reflexstreifen, auf dem Rücken ein Solarmodul mit Kabel zum Akku am Gürtel.',
    'rosi': 'Zöpfe mit Schleife, Kleid und Stiefel, alles in Rosa. Hinten steht „Johnnys Killa“.',
    'rudi': 'Anzug, Krawatte, goldene Brille und ein Aktenkoffer der „Krämer inc“.',
    'schneck': 'Dreadlocks unter der Strickmütze, kurze Hose, Sandalen und ein Schneckenhaus als Rucksack.',
    'johnny': 'Stirnreif, Schulterpanzer, ein Ring an der Kette, Schlüssel und Trank am Gürtel. Auf dem grünen Umhang steht „Killa Johnny“.'}
WAFFEN = {
    'rifle': ('Sturmgewehr', 'Holovisier, leuchtende Streifen am Handschutz. Magazin einzeln beweglich.'),
    'pistol': ('Pistole', 'Schlitten und Magazin sind eigene Teile und bewegen sich beim Schießen und Nachladen.'),
    'smg': ('Maschinenpistole', 'Schalldämpfer, Drahtschulterstütze und langes Stangenmagazin.'),
    'shotgun': ('Schrotflinte', 'Holzschaft, der Vorderschaft bewegt sich beim Durchladen.'),
    'sniper': ('Scharfschützengewehr', 'Zielfernrohr und Zweibein. Verschluss und Magazin sind eigene Teile.')}
ZUBEHOER = {'nade': ('Granate', ''), 'c4': ('C4-Bombe', 'Ziffernfeld und Zünddrähte'), 'hand_r': ('Rechte Hand', 'hält die Waffe in der Ich-Ansicht'), 'hand_l': ('Linke Hand', 'stützt die Waffe')}
NATUR = [
    ('Felsen', {'rock_a': ('Fels A', 'mit Moos'), 'rock_b': ('Fels B', 'mit Moos'), 'rock_c': ('Fels C', 'mit Moos'), 'sandrock_a': ('Sandstein A', 'Wüste und Insel'), 'sandrock_b': ('Sandstein B', 'Wüste und Insel'), 'sandrock_c': ('Sandstein C', 'Wüste und Insel'),
                'cliff_a': ('Felswand A', 'Kartenrand der Berge'), 'cliff_b': ('Felswand B', 'Kartenrand der Berge'), 'sandcliff_a': ('Sandsteinwand A', 'Kartenrand der Wüste'), 'sandcliff_b': ('Sandsteinwand B', 'Kartenrand der Wüste'), 'stones': ('Steinchen', 'nur Zierde')}),
    ('Pflanzen', {'fir_a': ('Tanne A', ''), 'fir_b': ('Tanne B', ''), 'fir_far': ('Tanne, einfach', 'ersetzt Tannen in der Ferne'), 'palm_a': ('Palme A', ''), 'palm_b': ('Palme B', ''), 'cactus_a': ('Kaktus A', ''), 'cactus_b': ('Kaktus B', ''),
                  'grass': ('Gras A', 'nur Zierde'), 'grass_b': ('Gras B', 'nur Zierde'), 'bush': ('Busch', 'nur Zierde')}),
    ('Häuser', {'cabin': ('Blockhütte', 'Berge'), 'adobe': ('Lehmhaus', 'Wüste'), 'hut': ('Strohhütte', 'Insel')}),
    ('Deckung und Kleinteile', {'crate': ('Große Kiste', ''), 'crate_s': ('Kleine Kiste', ''), 'barrel': ('Fass', ''), 'woodpile': ('Holzstapel', ''), 'fallen': ('Umgestürzter Stamm', ''), 'stump': ('Baumstumpf', ''), 'ruin': ('Mauerrest', ''), 'jar': ('Tonkrug', ''), 'boat': ('Ruderboot', '')})]

zahl = lambda n: f'{int(n):,}'.replace(',', '.')
komma = lambda s: s.replace('.', ',')
with open(os.path.join(SRC, 'liste.tsv'), encoding='utf-8') as f: L = {z[1]: z for z in (l.rstrip('\n').split('\t') for l in f) if len(z) > 3}
NAMEN = [*FIGUREN, 'glieder', *WAFFEN, *ZUBEHOER, *(n for _, g in NATUR for n in g)]
if set(NAMEN) != set(L): sys.exit('Beschreibung und Modelle passen nicht zusammen: ' + ', '.join(sorted(set(NAMEN) ^ set(L))))
os.makedirs(OUT, exist_ok=True)
def jpg(im, n): im.convert('RGB').save(os.path.join(OUT, n + '.jpg'), quality=88, optimize=True)
for n in NAMEN:
    with Image.open(os.path.join(SRC, f'modell_{n}.png')) as im: jpg(im, n)
def grund(im):                                                      # Transparenz sichtbar machen
    b = Image.new('RGBA', im.size, (74, 84, 98, 255)); b.alpha_composite(im.convert('RGBA')); return b
with Image.open(os.path.join(HERE, 'labels.png')) as im:            # 4 einzeilige, 4 zweizeilige, 3 Marken: oben einzeilig, darunter zweizeilig
    a = grund(im); y = [0, 320, 640, 960, 1280, 2048, 2816, 3584, 4352, 4672, 4992]; h = [320] * 4 + [768] * 4 + [320] * 3
    t = [a.crop((0, y[i], 1024, y[i] + h[i])) for i in range(11)]; s = Image.new('RGBA', (4096, 1408), (74, 84, 98, 255))
    for i in range(4): s.paste(t[i], (i * 1024, 0)); s.paste(t[4 + i], (i * 1024, 320))
    for i in range(3): s.paste(t[8 + i], (512 + i * 1024, 1088))
    jpg(s.resize((1280, 440), Image.LANCZOS), 'schriftzuege')
with Image.open(os.path.join(HERE, 'leaves.png')) as im: jpg(grund(im).resize((1280, 320), Image.LANCZOS), 'blaetter')

mass = lambda n: ' × '.join(komma(v) for v in L[n][3:6])
def raster(g, sp=3):
    o = ['| ' + ' | '.join([' '] * sp) + ' |', '|' + ':---:|' * sp]; k = list(g)
    for i in range(0, len(k), sp):
        z = [f'![{g[n][0]}](bilder/{n}.jpg)<br>**{g[n][0]}** · `{n}`<br>' + (g[n][1] + '<br>' if g[n][1] else '') + f'{mass(n)}<br>{zahl(L[n][2])} Dreiecke' for n in k[i:i + sp]]
        o.append('| ' + ' | '.join(z + [' '] * (sp - len(z))) + ' |')
    return o
o = ['# Die Modelle von Johnnys Shooter', '', '<!-- Erzeugt von models/build_docs.py (make modellbilder). Texte dort ändern. -->', '',
     'Alle Figuren, Waffen und Landschaftsteile des Spiels. Die Bilder zeichnet der Renderer des Spiels selbst, Farben, Materialien und Schriftzüge sehen also aus wie in der Runde.', '',
     'Maße stehen als Länge × Breite × Höhe in Kartenfeldern, bei Landschaft und Häusern zählt die Höhe ab dem Boden. Eine Figur ist rund 0,9 Felder hoch. Waffen sind in der Hand einer Figur halb so groß wie angegeben.', '',
     '[Figuren](#figuren) · [Waffen](#waffen) · [Zubehör](#zubehör) · ' + ' · '.join(f'[{t}](#{t.lower().replace(" ", "-")})' for t, _ in NATUR) + ' · [Schriftzüge und Blätter](#schriftzüge-und-blätter) · [Dateien](#dateien)', '',
     '## Figuren', '', 'Ansicht von vorn, von der Seite und von hinten. Die Augenfarbe zeigt im Spiel, was die KI gerade tut, und die Kleidung färbt sich im Team- und Netzwerkspiel um.', '']
for n, t in FIGUREN.items(): o += [f'### {L[n][3]} – {L[n][4]}', '', t, '', f'![{L[n][3]} von vorn, von der Seite und von hinten](bilder/{n}.jpg)', '', f'`{n}_*` · {zahl(L[n][2])} Dreiecke ohne Waffe', '']
o += ['### Aufbau einer Figur', '', 'Jede Figur besteht aus neun Teilen: Becken, Rumpf, Kopf, Oberarm, Unterarm, Hand, Oberschenkel, Unterschenkel und Fuß. Arme und Beine gibt es nur einmal, das Spiel spiegelt sie für die andere Seite und bewegt alle Teile selbst.', '',
      '![Die neun Teile von Johnny](bilder/glieder.jpg)', '', '## Waffen', '']
for n, (a, t) in WAFFEN.items(): o += [f'### {a}', '', t, '', f'![{a} von der Seite und schräg](bilder/{n}.jpg)', '', f'`{n}` · {mass(n)} · {zahl(L[n][2])} Dreiecke', '']
o += ['## Zubehör', ''] + raster(ZUBEHOER, 2) + ['']
for t, g in NATUR: o += [f'## {t}', ''] + raster(g) + ['']
o += ['## Schriftzüge und Blätter', '', 'Die Airbrush-Schriftzüge aus `labels.png` liegen auf Kleidung und Zubehör der Figuren.', '', '![Alle Schriftzüge](bilder/schriftzuege.jpg)', '',
      'Tannenzweig, Palmwedel, Laub und Gras aus `leaves.png` bilden die Blätter der Pflanzen.', '', '![Die vier Blattbilder](bilder/blaetter.jpg)', '',
      '## Dateien', '', '| Datei | Inhalt |', '|---|---|', '| `build_models.py` → `models.bin`, `johnnys_shooter.blend` | Figuren, Waffen und Zubehör |', '| `build_nature.py` → `nature.bin`, `landschaft.blend` | Landschaft, Häuser und Deckung |',
      '| `build_labels.py` → `labels.png` | Schriftzüge |', '| `build_leaves.py` → `leaves.png` | Blätter |', '| `build_docs.py` → `README.md`, `bilder/` | diese Übersicht |', '',
      'Nach Änderungen: `make models` oder `make labels`, dann `make` und `make modellbilder`.', '']
with open(os.path.join(HERE, 'README.md'), 'w', encoding='utf-8') as f: f.write('\n'.join(o))
