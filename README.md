# Johnnys Shooter

Ein Ego-Shooter für Linux, geschrieben in C mit GTK 3. Du kämpfst gegen bis zu sieben KI-Gegner, allein oder mit Freunden im LAN, zusammen höchstens acht Spieler. Das 3D-Bild berechnet die Grafikkarte mit OpenGL 3.3. Ohne passenden Treiber rechnet automatisch der Prozessor.

![Spiel einrichten: Plätze, Figuren und Teams](docs/auswahl.jpg)

| | |
|---|---|
| ![Kampf in der Halle](docs/kampf.jpg) | ![Wüste](docs/wueste.jpg) |
| ![Berge](docs/berge.jpg) | ![Insel](docs/insel.jpg) |
| ![Team Rot gegen Team Blau](docs/teams.jpg) | ![Einstellungen mit fünf Reitern](docs/einstellungen.jpg) |

## Was drin ist

- **Vier Karten:** Halle, Wüste (Ruinen und Oase), Berge (Blockhütten zwischen Felsen und Tannen) und Insel (Palmenstrand mit Lagune), dazu „Zufall“. Die Häuser sind begehbar, durch die Fenster kann man schießen und Granaten werfen.
- **Wind** auf den Außenkarten: Bäume, Büsche und Gras schwanken in Böen, Rauch treibt ab.
- **Waldboden und Kleintiere**: Erde mit Nadeln, Zweigen und Laub unter den Bäumen, Erdbeerpflanzen mit Früchten und Blüten, Schmetterlinge, die umherfliegen und auf den Pflanzen rasten, dazu vereinzelt Würmer und Maden an den Bäumen.
- **Erdbeeren stärken**: Wer über eine Pflanze mit Früchten läuft, isst sie und hat 5 Sekunden lang 50 % mehr Angriff und Schutz und springt doppelt so hoch. Die Früchte wachsen nach 3 Minuten nach. Das gilt auch für KI-Gegner und im LAN.
- **KI-Gegner** in drei Stufen (Leicht, Normal, Schwer): Er patrouilliert, sucht dich, holt sich Medikits, wirft Granaten und legt oder entschärft Bomben.
- **Zehn Figuren** zur Auswahl. Sie unterscheiden sich nur im Aussehen:
  - Chris, der bärtige Bombenleger
  - Fred, der KI PromtMaster
  - Elfi, das Haustier
  - Claudia, der Zombie
  - EierMann, der Hühnerkönig
  - Üni, der Photovoltaik-König
  - Rosi, ganz in Rosa
  - Rudi, der Anwalt mit Aktenkoffer
  - Schneckchen, lebt das Kiffer-Dasein
  - Johnny, Herr der Dinge
- **Fünf Waffen:** Sturmgewehr und Pistole hast du von Anfang an. Maschinenpistole, Schrotflinte und Scharfschützengewehr liegen auf der Karte.
- **Granaten und Bomben** mit zwei Bombenplätzen, A und B.
- **Acht Plätze je Karte:** In einer Tabelle legst du für jeden Platz fest, ob dort die KI oder ein Netzwerkspieler spielt oder ob er geschlossen bleibt, dazu Figur und Team.
- **Teams:** Rot, Blau oder kein Team, auch gemischt und ohne LAN.
- **Ton** in Stereo, Mono, Kopfhörer 3D, Surround 5.1 und 7.1 oder als Dolby Digital.
- **Informationen** im Hauptmenü: Programmversion und Hersteller.
- **Einstellungen** in fünf Reitern: Audio, Grafik, Tasten-Steuerung, Maus und Netzwerk.

## Installieren und starten

Du brauchst einen 64-Bit-PC mit AVX2 (Intel ab etwa 2013, AMD ab etwa 2015) und PulseAudio oder PipeWire mit PulseAudio-Unterstützung. Unter Ubuntu, Debian oder Linux Mint:

```sh
sudo apt install build-essential pkg-config libgtk-3-dev libpulse-dev libepoxy-dev
make
./johnnys-shooter
```

Entwickelt und getestet wurde unter X11. Unter Wayland kann die Maussteuerung haken. Dann hilft es, das Spiel über XWayland zu starten:

```sh
GDK_BACKEND=x11 ./johnnys-shooter
```

## Steuerung

Das ist die Standardbelegung. Die Tasten änderst du unter **Einstellungen → Tasten-Steuerung**. Fest bleiben Maus, Pfeiltasten, 1–5 und Esc.

| Taste | Aktion |
|---|---|
| W A S D | Bewegen |
| Maus oder Pfeiltasten | Umsehen |
| Linksklick oder Strg | Schießen |
| Rechtsklick | Zielfernrohr (Scharfschützengewehr) |
| R | Nachladen |
| 1–5, Mausrad, Q | Waffe wechseln |
| G oder Mittelklick | Granate werfen |
| E halten | Bombe legen oder entschärfen |
| Umschalt | Rennen (der Gegner hört dich) |
| Leertaste | Springen |
| F11 | Vollbild |
| M | Ton an/aus |
| Esc | Menü |

## Regeln

Wer zuerst **10 Punkte** hat, gewinnt. Ein Team braucht gemeinsam **20 Punkte**.

- Ein Abschuss bringt 1 Punkt.
- Schüsse hinterlassen Einschusslöcher. Die ältesten verschwinden nach 400 Löchern, alle zu Beginn einer neuen Runde.
- Medikits, Munition, Granaten und Waffen auf der Karte gehen kaputt, wenn jemand darauf schießt. Nach 15 Sekunden sind sie wieder da, Waffen nach 25.
- Die Bombe liegt auf der Karte. Sammle sie ein, bring sie zu A oder B und halte dort 3 Sekunden E.
- Nach 35 Sekunden explodiert sie und bringt dir 2 Punkte.
- Wer sie vorher entschärft (5 Sekunden E halten), bekommt stattdessen 2 Punkte.

## Spiel einrichten

**Spielen** öffnet die Tabelle mit acht Plätzen. Platz 1 bist du.

- **Spieler:** KI-Gegner, Netzwerk (der Platz bleibt für einen Mitspieler frei) oder Geschlossen.
- **Figur:** bei dir und der KI wählbar, bei der KI auch „Zufall“. Netzwerkspieler bringen ihre Figur mit.
- **Team:** Wer im selben Team ist, kann sich nicht verletzen und sammelt gemeinsam Punkte. Ohne Team kämpft jeder für sich.
- **Karte und Stärke der KI** stehen darunter. Die Karte wächst mit: bis 3 Plätze 32 × 25 Felder, bis 5 sind es 42 × 33, ab 6 sind es 52 × 41.

Änderungen während einer Runde gelten ab der nächsten. Ist der Platz eines Mitspielers dann nicht mehr da, wird er getrennt.

## Im LAN spielen

1. Alle starten das Spiel in derselben Version. Zum Weitergeben reicht die eine Datei `johnnys-shooter`. Der andere PC braucht ebenfalls AVX2 sowie GTK 3, PulseAudio und `libgomp1`.
2. Einer öffnet **Spielen**, stellt für jeden Mitspieler einen Platz auf **Netzwerk** und klickt auf **Spiel starten**.
3. Die anderen öffnen **LAN-Spiel**, wählen ihre Figur und klicken auf das gefundene Spiel oder geben die IP-Adresse ein. Platz und Team gibt der Gastgeber vor.

Findet ihr euch nicht, blockiert meist die Firewall. Auf dem PC des Gastgebers freigeben:

```sh
sudo ufw allow 45454/tcp
sudo ufw allow 45454/udp
```

Den Port änderst du unter **Einstellungen → Netzwerk**. Er gilt sofort und muss bei allen Mitspielern gleich sein, sonst findet ihr euch nicht. Das Spiel nutzt nur diesen einen Port und weicht nicht aus: Ist er belegt, meldet es das, und du wählst einen anderen. Zwei Spiele auf demselben PC können deshalb nicht miteinander spielen.

Das Spiel ist für das Heimnetz gedacht. Die Verbindung ist nicht verschlüsselt und hat kein Passwort, gib den Port also nicht ins Internet frei.

## Einstellungen

| Reiter | Was du einstellst |
|---|---|
| Audio | Ton an/aus, Tonmodus, Gesamtlautstärke, dazu Laufgeräusche, Schussgeräusche und übrige Geräusche einzeln von 0 bis 200 %, Hörprobe |
| Grafik | Berechnung (Grafikkarte oder Prozessor), Auflösung, Kantenglättung, Texturen, Sichtfeld, Helligkeit, Vollbild, Bildrate anzeigen |
| Tasten-Steuerung | 13 Aktionen frei belegen: Aktion anklicken, neue Taste drücken. Esc bricht ab. Ist die Taste schon vergeben, tauschen beide Aktionen. |
| Maus | Mausgeschwindigkeit von 10 bis 300 %, gilt auch im Zielfernrohr |
| Netzwerk | Port für das LAN-Spiel, normal 45454 |

„Standardwerte“ setzt nur den offenen Reiter zurück. Gespeichert wird alles in `~/.config/johnnys-shooter/einstellungen.ini`.

## Ton und Surround

Unter **Einstellungen → Audio → Tonmodus** wählst du Automatisch, Stereo, Mono, Kopfhörer 3D, Surround 5.1, Surround 7.1 oder Dolby Digital 5.1. „Automatisch“ richtet sich nach den Kanälen deines Standardausgangs. Die Hörprobe lässt ein Geräusch einmal um dich herum wandern. Hast du den Ausgang gewechselt, während das Spiel läuft, wähle den Tonmodus einmal neu.

Für Dolby Digital kodiert das System, nicht das Spiel: Die Soundkarte braucht einen Digitalausgang mit dem Profil „Digital Surround 5.1 (IEC958/AC3)“. Unter Ubuntu kommt es mit `libasound2-plugins`, auswählen kannst du es in `pavucontrol` unter „Konfiguration“. Fehlt das Profil, läuft normales Surround 5.1. Dolby und Dolby Digital sind Marken von Dolby Laboratories, das Spiel ist kein Produkt von Dolby.

## Wenn es ruckelt

Unter **Einstellungen → Grafik → Berechnung** sollte „Grafikkarte (GPU)“ stehen. Steht dort „CPU (GPU geht nicht)“, fehlt ein Treiber für OpenGL 3.3, der Grund steht unter den Einstellungen. Rechnet der Prozessor, stell zuerst die Kantenglättung auf „Schnell“ oder „Aus“ und verringere dann die Auflösung. Die Außenkarten brauchen mehr Leistung als die Halle. „Bildrate anzeigen“ blendet die Bilder pro Sekunde ein.

## Selbst weiterbauen

Aufbau, Netzwerkprotokoll, Ton und Tests beschreibt [docs/ENTWICKLUNG.md](docs/ENTWICKLUNG.md).

| Datei | Inhalt |
|---|---|
| `version.txt` | Programmversion, jeder Bau mit `make` erhöht die letzte Zahl |
| `main.c` | das Spiel: KI, Netzwerk, Ton, Menüs, CPU-Renderer, Tests |
| `gpu.c`, `shaders.glsl` | GPU-Renderer mit OpenGL und seine Shader |
| `models/build_models.py` | baut alle 3D-Modelle in Blender |
| `models/build_nature.py` | baut Felsen, Bäume, Häuser und Kisten in Blender |
| [`models/README.md`](models/README.md) | Bilder und Maße aller Modelle, erzeugt von `models/build_docs.py` |
| `models/build_labels.py`, `models/build_leaves.py` | malen Freds Schriftzüge und die Blätter |
| `models/*.bin`, `models/labels.png`, `models/leaves.png` | fertige Ergebnisse, werden ins Programm eingebettet |
| `models/johnnys_shooter.blend`, `models/landschaft.blend` | alle Modelle zum Anschauen in Blender |

```sh
make test      # automatische Tests
make bilder    # Bilder in docs/ neu aufnehmen (OpenGL 3.3, python3-pil)
make modellbilder  # Bilder und Tabellen in models/README.md neu erzeugen (python3-pil)
make models    # Modelle neu bauen (Blender, getestet mit 5.3, und zstd)
make labels    # Freds Schriftzüge und Blätter neu malen (python3-pil, python3-numpy, python3-scipy)
make           # danach das Spiel neu bauen
```

Zum normalen Bauen brauchst du weder Blender noch Python. Änderungen direkt in der `.blend`-Datei landen nicht im Spiel, und `make models` überschreibt sie.

`make test` misst auch die Geschwindigkeit und kann deshalb auf langsameren PCs an der Bildzeit scheitern, obwohl das Spiel funktioniert.

## Lizenz

Johnnys Shooter steht unter der [MIT-Lizenz](LICENSE): Du darfst das Spiel nutzen, verändern und weitergeben, solange der Lizenztext dabeibleibt.
