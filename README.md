# Johnnys Shooter

Ein Ego-Shooter für Linux, geschrieben in C mit GTK 3. Du kämpfst gegen einen KI-Gegner oder im LAN mit bis zu acht Teilnehmern, Menschen und Bots gemischt. Das 3D-Bild berechnet die Grafikkarte mit OpenGL 3.3. Ohne passenden Treiber rechnet automatisch der Prozessor.

![Figurenauswahl](docs/auswahl.jpg)

| | |
|---|---|
| ![Kampf in der Halle](docs/kampf.jpg) | ![Wüste](docs/wueste.jpg) |
| ![Berge](docs/berge.jpg) | ![Insel](docs/insel.jpg) |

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
- **LAN-Spiel:** Jedes gestartete Spiel ist automatisch auch ein Server. Du legst 1 bis 7 weitere Plätze fest und besetzt jeden einzeln mit der KI oder einem LAN-Spieler.
- **Gruppen:** im LAN jeder gegen jeden oder Rot gegen Blau.
- **Einstellungen** für Ton, Berechnung (GPU oder CPU), Auflösung, Kantenglättung, Texturen, Sichtfeld und Helligkeit.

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

Wer zuerst **10 Punkte** hat, gewinnt.

- Ein Abschuss bringt 1 Punkt.
- Die Bombe liegt auf der Karte. Sammle sie ein, bring sie zu A oder B und halte dort 3 Sekunden E.
- Nach 35 Sekunden explodiert sie und bringt dir 2 Punkte.
- Wer sie vorher entschärft (5 Sekunden E halten), bekommt stattdessen 2 Punkte.

## Im LAN spielen

1. Alle starten das Spiel in derselben Version. Zum Weitergeben reicht die eine Datei `johnnys-shooter`. Auf dem anderen PC müssen nur GTK 3 und PulseAudio installiert sein.
2. Einer öffnet **LAN-Spiel → Eigenes Spiel**, stellt die Runde ein und klickt auf **Spiel starten**:
   - **Plätze neben dir:** 1 bis 7.
   - **Kacheln darunter:** Ein Klick schaltet den Platz zwischen **KI** und **LAN** um.
   - Die Karte wächst mit: bis 3 Teilnehmer 24 × 19 Felder, bis 5 sind es 32 × 25, ab 6 sind es 40 × 31.
   - **Spielart:** „Jeder gegen jeden“ (bis 10 Punkte) oder „Rot gegen Blau“ (bis 20 Punkte je Gruppe).
   - **Gruppe der Bots:** ausgeglichen verteilt, alle Rot oder alle Blau.
   - Karte und Stärke der Bots gelten für alle.
3. Die anderen öffnen **LAN-Spiel**, wählen Figur und Gruppe und klicken auf das gefundene Spiel oder geben die IP-Adresse ein.

In einer Gruppe könnt ihr euch nicht gegenseitig verletzen, eure Punkte zählen zusammen. Wer die Gruppe wechselt, ist ab dem nächsten Einstieg in der neuen.

Findet ihr euch nicht, blockiert meist die Firewall. Auf dem PC des Gastgebers freigeben:

```sh
sudo ufw allow 45454:45457/tcp
sudo ufw allow 45454:45457/udp
```

Das Spiel ist für das Heimnetz gedacht. Die Verbindung ist nicht verschlüsselt und hat kein Passwort, gib die Ports also nicht ins Internet frei.

## Wenn es ruckelt

Unter **Einstellungen → Grafik → Berechnung** sollte „Grafikkarte (GPU)“ stehen. Steht dort „CPU (GPU geht nicht)“, fehlt ein Treiber für OpenGL 3.3, der Grund steht unter den Einstellungen. Rechnet der Prozessor, stell zuerst die Kantenglättung auf „Schnell“ oder „Aus“ und verringere dann die Auflösung. Die Außenkarten brauchen mehr Leistung als die Halle. „Bildrate anzeigen“ blendet die Bilder pro Sekunde ein. Gespeichert wird alles in `~/.config/johnnys-shooter/einstellungen.ini`.

## Selbst weiterbauen

| Datei | Inhalt |
|---|---|
| `main.c` | das Spiel: KI, Netzwerk, Ton, Menüs, CPU-Renderer, Tests |
| `gpu.c`, `shaders.glsl` | GPU-Renderer mit OpenGL und seine Shader |
| `models/build_models.py` | baut alle 3D-Modelle in Blender |
| `models/build_nature.py` | baut Felsen, Bäume, Häuser und Kisten in Blender |
| `models/build_labels.py`, `models/build_leaves.py` | malen die Airbrush-Schriftzüge und die Blätter |
| `models/*.bin`, `models/labels.png`, `models/leaves.png` | fertige Ergebnisse, werden ins Programm eingebettet |
| `models/johnnys_shooter.blend`, `models/landschaft.blend` | alle Modelle zum Anschauen in Blender |

```sh
make test      # automatische Tests
make models    # Modelle neu bauen (Blender, getestet mit 5.3, und zstd)
make labels    # Schriftzüge und Blätter neu malen (python3-pil, python3-numpy, python3-scipy)
make           # danach das Spiel neu bauen
```

Zum normalen Bauen brauchst du weder Blender noch Python. Änderungen direkt in der `.blend`-Datei landen nicht im Spiel, und `make models` überschreibt sie.

`make test` misst auch die Geschwindigkeit und kann deshalb auf langsameren PCs an der Bildzeit scheitern, obwohl das Spiel funktioniert.

## Lizenz

Johnnys Shooter steht unter der [MIT-Lizenz](LICENSE): Du darfst das Spiel nutzen, verändern und weitergeben, solange der Lizenztext dabeibleibt.

Ausgenommen sind die Schriftdateien in `models/fonts/`. Lobster, Rubik Wet Paint, Knewave und Sedgwick Ave Display stehen unter der SIL Open Font License, die Lizenztexte liegen im selben Ordner.
