# Entwicklung

Für alle, die am Quelltext arbeiten. Bedienung und Installation stehen in der [README](../README.md).

## Aufbau

Alles wird als eine Datei übersetzt: `main.c` bindet `gpu.c` ein, Shader, Modelle und Bilder landen per `.incbin` im Programm. `main.c` ist durch Kommentarbalken gegliedert: Karten, Audio, Spielzustand, KI, Granaten und Bombe, Spieler, LAN, Texturen, Renderer, 3D-Modelle, Außenwelt, HUD, Menü, GTK, Tests.

Jedes Bild läuft über `tick()`: Maus auswerten, `step()` (Netz und Spiel), neu zeichnen. Zeichnet GTK nicht, etwa bei minimiertem Fenster, ruft `background()` weiter `step()` auf, damit ein Server erreichbar bleibt.

Teilnehmer haben feste Nummern: 0 bis 7 sind Menschen (`pl[]`, 0 ist der Gastgeber), ab `KI` (240) sind es Bots (`bots[]`). `ent()` liefert beide in derselben Form. `P` ist der eigene Spieler, `E` der Bot `eb`. In `EACH_BOT` sind `break` und `return` verboten, weil das Makro `eb` am Ende zurückstellt.

## Plätze und Teams

`slot[8]` ist die Tabelle im Menü, `live[8]` die laufende Runde. `new_game()` übernimmt `slot` über `take_slots()` nach `live`. Solange nichts läuft und niemand verbunden ist, gilt eine Änderung sofort.

- Platz 0 ist immer der Gastgeber. Ein Netzwerkspieler bekommt die Nummer seines Platzes, also auch dessen Team.
- `team[]`: 0 = keins, 1 = Rot, 2 = Blau. `friends()` entscheidet über Schaden, Zielwahl und Sichtbarkeit auf der Minikarte.
- Gewonnen ist mit 10 Punkten, im Team mit 20 (`win_at()`).
- `slots_ok()` verhindert Runden ohne Gegner.
- `lan()` heißt: Netzwerkspiel, Pause hält nichts an. `many()` heißt: mehr als ein Zweikampf, also Rangliste und Namen zeigen.

## Netzwerk

Jede Instanz lauscht nur auf `port_base` (Einstellung „Port“, normal 45454; TCP für das Spiel, UDP für die Suche). Suchanfragen und Antworten gehen von diesem Port an denselben Port. Beim Beitreten ist er der Zielport, den Absenderport der TCP-Verbindung vergibt das System. Auf Suchanfragen antwortet sie nur, wenn die Runde einen Netzwerk-Platz hat.

- Rahmen: `u16` Länge, `u8` Typ, Nutzdaten fester Größe.
- Der Server entscheidet über Treffer, Leben, Gegenstände, KI und Punkte. Clients bewegen sich selbst; der Server prüft nur, ob die Position frei ist.
- Alles Empfangene wird auf Länge, Bereich und NaN geprüft. `isfinite()` wirkt unter `-ffast-math` nicht, dafür gibt es `fin()`.
- **Ändert sich eine Nachricht oder ihre Bedeutung, muss `PROTO` hochgezählt werden.** Aktuell ist es 11.

## Ton

Alle Geräusche berechnet `synth()` beim Start. `play()` spielt ohne Richtung, `play_at()` mit Ort in der Welt. Der Tonthread mischt in `mix()` je nach Modus:

| Modus | Mischung |
|---|---|
| Stereo, Mono | Verteilung auf links und rechts, bei Mono beide gleich |
| Kopfhörer 3D | Laufzeit bis 0,66 ms, das abgewandte Ohr leiser und dumpfer, von hinten dumpfer |
| 5.1, 7.1 | gleiche Leistung auf die zwei benachbarten Lautsprecher, LFE mit Tiefpass bei etwa 120 Hz |
| Dolby Digital | wie 5.1, aber gezielt an einen Ausgang mit dem Profil `iec958-ac3-surround-51` |

Das Spiel enthält keinen AC-3-Encoder, das Kodieren übernimmt das ALSA-Modul a52. Direktes Durchreichen fertiger AC-3-Daten, etwa über HDMI, gibt es nicht.

`find_sinks()` fragt die Ausgänge beim Öffnen ab. `voices`, `cfg_snd`, `cfg_vol`, `cfg_smode`, `muted` und `snd_info` schützt `amx`.

## Renderer

Dieselben Zeichenaufrufe gehen an OpenGL 3.3 oder den CPU-Renderer. Optische Änderungen müssen deshalb meist an zwei Stellen gemacht werden, in `main.c` und in `shaders.glsl`. Der Test `gpu` vergleicht beide Bilder. Die Lage des Drehtellers im Menü steht doppelt: `SEL_X` und `SEL_Y` in `main.c` und die Zahlen in `select_fs`.

Einschusslöcher (`marks[]`) rechnet jeder Rechner selbst aus `EV_SHOT`: `bullet_mark()` schneidet den Schuss mit den Dreiecken der Modelle, `draw_marks()` zeichnet. Das Muster steht doppelt, in `mark_at()` und `mark_fs`. Ob ein Gegenstand zerbricht, entscheidet der Server in `break_items()` und meldet es mit `EV_BREAK`.

## Menü und Tasten

`page` ist die Seite (0 Hauptmenü, 1 Einstellungen, 2 LAN, 3 Spiel einrichten, 4 Informationen), `tab` der Reiter. Was anklickbar ist, trägt sich beim Zeichnen in `hits[]` ein. Eine neue Einstellung braucht eine Kennung im `enum` sowie Einträge in `change()` oder `slider()`, `row_value()`, `cfg_save()`, `cfg_load()` und `cfg_reset()`.

`keymap[]` ordnet den Aktionen Tasten zu. `base_key()` liefert den Tastenwert ohne Umschalt, sonst bliebe beim Rennen eine Taste hängen.

`einstellungen.ini` hat die Gruppen `Sound`, `Grafik`, `Maus`, `Spiel`, `LAN`, `Plaetze` (je acht Zahlen für Typ, Figur, Team) und `Tasten`. Ungültige Werte werden begrenzt oder durch den Standard ersetzt.

## Tests

`make test` führt alles aus. Einzeln geht es mit `./johnnys-shooter --selftest <Ordner> <Teil>`, Bilder landen als `test_*.png` im Ordner.

| Teil | Prüft |
|---|---|
| `basis` | Menüs, Einstellungen, Steuerung, Waffen, Bombe, Erdbeeren |
| `ton` | Richtung je Tonmodus, öffnet jeden Modus mit Stille am echten Tonserver |
| `ki0` bis `ki2` | KI je Stärke |
| `karte1` bis `karte3` | Außenkarten: begehbar, Kollision, KI |
| `bots0` bis `bots3` | sieben Bots je Karte mit und ohne Teams, Plätze |
| `einschuss` | Löcher liegen auf sichtbaren Flächen und sehen auf beiden Zeichenwegen gleich aus, Gegenstände zerbrechen und kommen wieder |
| `netz`, `netzbombe`, `netzgruppen`, `ausfall` | echte Verbindungen zwischen mehreren Prozessen |
| `karten`, `tempo`, `gpu` | Aussehen und Bildzeit; laufen einzeln, damit die Messung stimmt |

Die Bilder der README stellt `bilder()` in `main.c` nach. Nach sichtbaren Änderungen `make bilder` ausführen; steht hinter einer Figur „VERDECKT“, passt ihr Platz in der Szene nicht mehr.

Nach Änderungen an Modellen oder Schriftzügen `make modellbilder` ausführen: `modellbilder()` in `main.c` fotografiert jedes Modell mit dem CPU-Renderer, `models/build_docs.py` schreibt daraus `models/README.md` und `models/bilder/`. Ein neues Modell braucht dort eine Beschreibung, sonst bricht das Skript ab.

Ohne Tonserver oder Grafikkarte werden die betroffenen Prüfungen übersprungen. Jeder Netzwerktest nutzt eigene Ports und gibt seinen Instanzen über `bind_ip` eigene Adressen (127.0.0.2 bis 127.0.0.4), derselbe Test darf aber nicht zweimal gleichzeitig laufen.
