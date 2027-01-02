# Die Modelle von Johnnys Shooter

<!-- Erzeugt von models/build_docs.py (make modellbilder). Texte dort ändern. -->

Alle Figuren, Waffen und Landschaftsteile des Spiels. Die Bilder zeichnet der Renderer des Spiels selbst, Farben, Materialien und Schriftzüge sehen also aus wie in der Runde.

Maße stehen als Länge × Breite × Höhe in Kartenfeldern, bei Landschaft und Häusern zählt die Höhe ab dem Boden. Eine Figur ist rund 0,9 Felder hoch. Waffen sind in der Hand einer Figur halb so groß wie angegeben.

[Figuren](#figuren) · [Waffen](#waffen) · [Zubehör](#zubehör) · [Felsen](#felsen) · [Pflanzen](#pflanzen) · [Häuser](#häuser) · [Deckung und Kleinteile](#deckung-und-kleinteile) · [Schriftzüge und Blätter](#schriftzüge-und-blätter) · [Dateien](#dateien)

## Figuren

Ansicht von vorn, von der Seite und von hinten. Die Augenfarbe zeigt im Spiel, was die KI gerade tut, und die Kleidung färbt sich im Team- und Netzwerkspiel um.

### Chris – Der bärtige Bombenleger

Karohemd, Schal, Dutt und langer Bart. Am Dynamitgürtel hängen Bierdosenbombe und Handy, auf dem Rücken prangt ein Smiley.

![Chris von vorn, von der Seite und von hinten](bilder/chris.jpg)

`chris_*` · 77.640 Dreiecke ohne Waffe

### Fred – KI PromtMaster

Cowboy mit Headset und Laptop. Er geht gebückt, weil er einen mannshohen Serverschrank mit Antenne auf dem Rücken trägt.

![Fred von vorn, von der Seite und von hinten](bilder/fred.jpg)

`fred_*` · 40.186 Dreiecke ohne Waffe

### Elfi – Das Haustier

Getigerte Katze auf zwei Beinen, mit blauem Halstuch und langem Schwanz.

![Elfi von vorn, von der Seite und von hinten](bilder/elfi.jpg)

`elfi_*` · 27.232 Dreiecke ohne Waffe

### Claudia – Der Zombie

Grüne Haut, zerrissenes lila Kleid, Verbände und der Schriftzug „JohnDEAD“ auf dem Rücken.

![Claudia von vorn, von der Seite und von hinten](bilder/claudia.jpg)

`claudia_*` · 29.506 Dreiecke ohne Waffe

### EierMann – Der Hühnerkönig

Huhn mit Krone, Federn und rotem Königsumhang.

![EierMann von vorn, von der Seite und von hinten](bilder/eiermann.jpg)

`eiermann_*` · 33.458 Dreiecke ohne Waffe

### Üni – Der Photovoltaik-König

Krone, Arbeitskleidung mit Reflexstreifen, auf dem Rücken ein Solarmodul mit Kabel zum Akku am Gürtel.

![Üni von vorn, von der Seite und von hinten](bilder/ueni.jpg)

`ueni_*` · 28.902 Dreiecke ohne Waffe

### Rosi – Ganz in Rosa

Zöpfe mit Schleife, Kleid und Stiefel, alles in Rosa. Hinten steht „Johnnys Killa“.

![Rosi von vorn, von der Seite und von hinten](bilder/rosi.jpg)

`rosi_*` · 28.660 Dreiecke ohne Waffe

### Rudi – Der Anwalt mit Aktenkoffer

Anzug, Krawatte, goldene Brille und ein Aktenkoffer der „Krämer inc“.

![Rudi von vorn, von der Seite und von hinten](bilder/rudi.jpg)

`rudi_*` · 28.420 Dreiecke ohne Waffe

### Schneckchen – Lebt das Kiffer-Dasein

Dreadlocks unter der Strickmütze, kurze Hose, Sandalen und ein Schneckenhaus als Rucksack.

![Schneckchen von vorn, von der Seite und von hinten](bilder/schneck.jpg)

`schneck_*` · 31.358 Dreiecke ohne Waffe

### Johnny – Herr der Dinge

Stirnreif, Schulterpanzer, ein Ring an der Kette, Schlüssel und Trank am Gürtel. Auf dem grünen Umhang steht „Killa Johnny“.

![Johnny von vorn, von der Seite und von hinten](bilder/johnny.jpg)

`johnny_*` · 33.950 Dreiecke ohne Waffe

### Aufbau einer Figur

Jede Figur besteht aus neun Teilen: Becken, Rumpf, Kopf, Oberarm, Unterarm, Hand, Oberschenkel, Unterschenkel und Fuß. Arme und Beine gibt es nur einmal, das Spiel spiegelt sie für die andere Seite und bewegt alle Teile selbst.

![Die neun Teile von Johnny](bilder/glieder.jpg)

## Waffen

### Sturmgewehr

Holovisier, leuchtende Streifen am Handschutz. Magazin einzeln beweglich.

![Sturmgewehr von der Seite und schräg](bilder/rifle.jpg)

`rifle` · 0,99 × 0,07 × 0,31 · 8.394 Dreiecke

### Pistole

Schlitten und Magazin sind eigene Teile und bewegen sich beim Schießen und Nachladen.

![Pistole von der Seite und schräg](bilder/pistol.jpg)

`pistol` · 0,32 × 0,04 × 0,22 · 5.092 Dreiecke

### Maschinenpistole

Schalldämpfer, Drahtschulterstütze und langes Stangenmagazin.

![Maschinenpistole von der Seite und schräg](bilder/smg.jpg)

`smg` · 0,68 × 0,06 × 0,32 · 6.964 Dreiecke

### Schrotflinte

Holzschaft, der Vorderschaft bewegt sich beim Durchladen.

![Schrotflinte von der Seite und schräg](bilder/shotgun.jpg)

`shotgun` · 1,06 × 0,07 × 0,17 · 5.880 Dreiecke

### Scharfschützengewehr

Zielfernrohr und Zweibein. Verschluss und Magazin sind eigene Teile.

![Scharfschützengewehr von der Seite und schräg](bilder/sniper.jpg)

`sniper` · 1,36 × 0,11 × 0,29 · 11.072 Dreiecke

## Zubehör

|   |   |
|:---:|:---:|
| ![Granate](bilder/nade.jpg)<br>**Granate** · `nade`<br>0,09 × 0,08 × 0,11<br>2.188 Dreiecke | ![C4-Bombe](bilder/c4.jpg)<br>**C4-Bombe** · `c4`<br>Ziffernfeld und Zünddrähte<br>0,15 × 0,23 × 0,07<br>2.672 Dreiecke |
| ![Rechte Hand](bilder/hand_r.jpg)<br>**Rechte Hand** · `hand_r`<br>hält die Waffe in der Ich-Ansicht<br>0,21 × 0,10 × 0,12<br>3.298 Dreiecke | ![Linke Hand](bilder/hand_l.jpg)<br>**Linke Hand** · `hand_l`<br>stützt die Waffe<br>0,16 × 0,11 × 0,12<br>3.040 Dreiecke |

## Felsen

|   |   |   |
|:---:|:---:|:---:|
| ![Fels A](bilder/rock_a.jpg)<br>**Fels A** · `rock_a`<br>mit Moos<br>1,04 × 0,74 × 0,96<br>320 Dreiecke | ![Fels B](bilder/rock_b.jpg)<br>**Fels B** · `rock_b`<br>mit Moos<br>1,02 × 0,84 × 0,82<br>320 Dreiecke | ![Fels C](bilder/rock_c.jpg)<br>**Fels C** · `rock_c`<br>mit Moos<br>0,89 × 0,86 × 1,19<br>320 Dreiecke |
| ![Sandstein A](bilder/sandrock_a.jpg)<br>**Sandstein A** · `sandrock_a`<br>Wüste und Insel<br>0,94 × 0,93 × 0,97<br>320 Dreiecke | ![Sandstein B](bilder/sandrock_b.jpg)<br>**Sandstein B** · `sandrock_b`<br>Wüste und Insel<br>1,03 × 0,81 × 0,81<br>320 Dreiecke | ![Sandstein C](bilder/sandrock_c.jpg)<br>**Sandstein C** · `sandrock_c`<br>Wüste und Insel<br>0,82 × 0,95 × 1,22<br>320 Dreiecke |
| ![Felswand A](bilder/cliff_a.jpg)<br>**Felswand A** · `cliff_a`<br>Kartenrand der Berge<br>1,52 × 1,31 × 2,39<br>320 Dreiecke | ![Felswand B](bilder/cliff_b.jpg)<br>**Felswand B** · `cliff_b`<br>Kartenrand der Berge<br>1,68 × 1,58 × 1,61<br>320 Dreiecke | ![Sandsteinwand A](bilder/sandcliff_a.jpg)<br>**Sandsteinwand A** · `sandcliff_a`<br>Kartenrand der Wüste<br>1,68 × 1,32 × 2,32<br>320 Dreiecke |
| ![Sandsteinwand B](bilder/sandcliff_b.jpg)<br>**Sandsteinwand B** · `sandcliff_b`<br>Kartenrand der Wüste<br>1,11 × 1,43 × 1,83<br>320 Dreiecke | ![Steinchen](bilder/stones.jpg)<br>**Steinchen** · `stones`<br>nur Zierde<br>0,48 × 0,49 × 0,12<br>240 Dreiecke |   |

## Pflanzen

|   |   |   |
|:---:|:---:|:---:|
| ![Tanne A](bilder/fir_a.jpg)<br>**Tanne A** · `fir_a`<br>2,50 × 2,34 × 4,59<br>369 Dreiecke | ![Tanne B](bilder/fir_b.jpg)<br>**Tanne B** · `fir_b`<br>1,86 × 1,93 × 3,60<br>277 Dreiecke | ![Tanne, einfach](bilder/fir_far.jpg)<br>**Tanne, einfach** · `fir_far`<br>ersetzt Tannen in der Ferne<br>1,98 × 2,37 × 4,27<br>157 Dreiecke |
| ![Palme A](bilder/palm_a.jpg)<br>**Palme A** · `palm_a`<br>2,70 × 2,62 × 3,23<br>831 Dreiecke | ![Palme B](bilder/palm_b.jpg)<br>**Palme B** · `palm_b`<br>2,56 × 2,60 × 2,55<br>831 Dreiecke | ![Kaktus A](bilder/cactus_a.jpg)<br>**Kaktus A** · `cactus_a`<br>0,75 × 0,34 × 1,87<br>890 Dreiecke |
| ![Kaktus B](bilder/cactus_b.jpg)<br>**Kaktus B** · `cactus_b`<br>0,31 × 0,43 × 1,22<br>534 Dreiecke | ![Gras A](bilder/grass.jpg)<br>**Gras A** · `grass`<br>nur Zierde<br>0,36 × 0,30 × 0,24<br>6 Dreiecke | ![Gras B](bilder/grass_b.jpg)<br>**Gras B** · `grass_b`<br>nur Zierde<br>0,51 × 0,57 × 0,36<br>8 Dreiecke |
| ![Busch](bilder/bush.jpg)<br>**Busch** · `bush`<br>nur Zierde<br>0,72 × 0,70 × 0,44<br>10 Dreiecke |   |   |

## Häuser

|   |   |   |
|:---:|:---:|:---:|
| ![Blockhütte](bilder/cabin.jpg)<br>**Blockhütte** · `cabin`<br>Berge<br>3,72 × 3,84 × 2,50<br>3.252 Dreiecke | ![Lehmhaus](bilder/adobe.jpg)<br>**Lehmhaus** · `adobe`<br>Wüste<br>3,28 × 3,56 × 2,30<br>2.796 Dreiecke | ![Strohhütte](bilder/hut.jpg)<br>**Strohhütte** · `hut`<br>Insel<br>4,30 × 4,30 × 2,62<br>3.936 Dreiecke |

## Deckung und Kleinteile

|   |   |   |
|:---:|:---:|:---:|
| ![Große Kiste](bilder/crate.jpg)<br>**Große Kiste** · `crate`<br>0,81 × 0,81 × 0,76<br>572 Dreiecke | ![Kleine Kiste](bilder/crate_s.jpg)<br>**Kleine Kiste** · `crate_s`<br>0,61 × 0,61 × 0,36<br>572 Dreiecke | ![Fass](bilder/barrel.jpg)<br>**Fass** · `barrel`<br>0,43 × 0,43 × 0,36<br>448 Dreiecke |
| ![Holzstapel](bilder/woodpile.jpg)<br>**Holzstapel** · `woodpile`<br>0,83 × 0,82 × 0,78<br>2.592 Dreiecke | ![Umgestürzter Stamm](bilder/fallen.jpg)<br>**Umgestürzter Stamm** · `fallen`<br>0,95 × 0,36 × 0,43<br>156 Dreiecke | ![Baumstumpf](bilder/stump.jpg)<br>**Baumstumpf** · `stump`<br>0,56 × 0,56 × 0,34<br>110 Dreiecke |
| ![Mauerrest](bilder/ruin.jpg)<br>**Mauerrest** · `ruin`<br>1,00 × 1,00 × 1,32<br>1.080 Dreiecke | ![Tonkrug](bilder/jar.jpg)<br>**Tonkrug** · `jar`<br>0,35 × 0,35 × 0,36<br>284 Dreiecke | ![Ruderboot](bilder/boat.jpg)<br>**Ruderboot** · `boat`<br>1,24 × 0,52 × 0,34<br>264 Dreiecke |

## Schriftzüge und Blätter

Die Airbrush-Schriftzüge aus `labels.png` liegen auf Kleidung und Zubehör der Figuren.

![Alle Schriftzüge](bilder/schriftzuege.jpg)

Tannenzweig, Palmwedel, Laub und Gras aus `leaves.png` bilden die Blätter der Pflanzen.

![Die vier Blattbilder](bilder/blaetter.jpg)

## Dateien

| Datei | Inhalt |
|---|---|
| `build_models.py` → `models.bin`, `johnnys_shooter.blend` | Figuren, Waffen und Zubehör |
| `build_nature.py` → `nature.bin`, `landschaft.blend` | Landschaft, Häuser und Deckung |
| `build_labels.py` → `labels.png` | Schriftzüge |
| `build_leaves.py` → `leaves.png` | Blätter |
| `build_docs.py` → `README.md`, `bilder/` | diese Übersicht |

Nach Änderungen: `make models` oder `make labels`, dann `make` und `make modellbilder`.
