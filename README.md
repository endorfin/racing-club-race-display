# Renndisplay

Ein kleines Display für den [Carrera Hybrid Racing Club](https://carrera-hybrid-racing-club.de): Es zeigt an der Bahn Startaufstellung, Ampel, Rangliste, Ergebnis und Rundenzeiten. Der Racing Club steuert es per Bluetooth.

![Startampel, Rangliste und Bestzeit im Querformat, Startaufstellung, gelbe Flagge, Ergebnis und Leerlauf im Hochformat](docs/screens.png)

## Was du brauchst

- einen ESP32 mit 2,8"-Display (240 × 320, ST7789 oder ILI9341) und 4 MB Speicher, zum Beispiel den ESP32-2432S028R ([Amazon](https://www.amazon.de/dp/B0G1N16Q16))
- ein USB-Kabel, das auch Daten überträgt
- einen Computer mit Chrome oder Edge, nur zum Aufspielen
- für eigene Leerlaufbilder eine SD-Karte, FAT32 formatiert
- für das Gehäuse mit 18650-Shield das Battery Shield V3 mit Micro-USB ([Amazon](https://www.amazon.de/dp/B0BZ4FFWFR)) und eine 18650-Zelle

Zum ersten Aufspielen öffnest du die [Flash-Seite](https://endorfin.github.io/racing-club-race-display/) in Chrome oder Edge. Danach bekommt das Display Updates über seine Seite im WLAN. Es sucht kurz nach dem Start und danach täglich nach einer neuen Version und zeigt sie unter dem Logo an. Ein Tipp darauf installiert sie.

## Gehäuse zum Selberdrucken

Ein Race Monitor im Maßstab 1:50, geschraubt oder gesteckt, mit 18650-Shield oder LiPo.

[![Gehäuse von vorn mit Rangliste, von hinten mit 18650-Shield, in Einzelteilen und von hinten mit LiPo in der Plattform](docs/case.webp)](https://endorfin.github.io/racing-club-race-display/case/)

- [In 3D ansehen und Druckdateien laden](https://endorfin.github.io/racing-club-race-display/case/)
- [Druckanleitung](https://endorfin.github.io/racing-club-race-display/case/print/)

> [!WARNING]
> **Das Gehäuse ist noch nicht testgedruckt, druck deshalb zuerst den Testrahmen.**

Die Dateien entstehen aus `case/`: `uv run --no-project --python 3.12 --with build123d python case/model.py`.

## Leerlaufbilder

Im Leerlauf wechseln sich die Bilder aus dem Ordner `sponsor/` der SD-Karte ab, höchstens 64. Wie viele Sekunden jedes stehen bleibt, stellst du ein (3 bis 300, sonst 10). Ideal sind 320 × 240, damit füllen sie den Bildschirm im Querformat; andere Größen werden eingepasst. Steht deine Bestzeit darunter, fallen davon oben und unten je 30 Pixel weg, lass dort also nur Hintergrund. Ohne Karte oder ohne Bilder erscheint das Logo des Racing Club.

Speichere sie als JPEG, nicht „progressiv“ und höchstens 2000 Pixel breit und hoch. PNG braucht zu viel Speicher und erscheint meist nur, wenn das Display nicht im WLAN ist. Liegen noch PNG-Bilder einer älteren Version auf der Karte, ersetze sie durch die neuen.

## Die Seite des Renndisplays

Die Adresse steht im Router unter `Race-Display`. Dort stellst du Ausrichtung, Helligkeit und Bestzeit im Leerlauf ein und testest die Anzeige. Bleibt der Bildschirm weiß, ist das Bild gespiegelt oder sind die Farben falsch, hilft „Bild stimmt nicht?“.

Liegt kein Update vor, öffnet ein Tipp auf das Logo im Leerlauf Helligkeit, Ausrichtung und Bestzeit direkt am Display. Laufen gerade Bilder, führt der erste Tipp zum Logo; nach 20 Sekunden ohne Eingabe geht es mit den Bildern weiter. Dort stehen auch Version und Adresse.

Die BOOT-Taste schaltet die Helligkeit in 10-%-Schritten weiter.

Das WLAN ist nur für diese Seite und für Updates nötig. Ohne WLAN öffnet das Display ein eigenes zur Einrichtung, bis sich der Racing Club per Bluetooth verbindet.

## Bluetooth

Gerätename `Race-Display`, höchstens 244 Byte je Paket.

|                  | UUID                                   |
| ---------------- | -------------------------------------- |
| Service          | `6E400001-B5A3-F393-E0A9-E50E24DCCA9D` |
| RX (Write)       | `6E400002-B5A3-F393-E0A9-E50E24DCCA9D` |
| TX (Read/Notify) | `6E400003-B5A3-F393-E0A9-E50E24DCCA9D` |

### Rennen, Protokoll 1

Die App schickt Felder und Zeilen und schließt mit `CMD_COMMIT` ab. Erst dann erscheint der neue Stand, nie ein halber. Es genügt, was sich geändert hat.

| Kommando                                     | Wirkung                                                                             |
| -------------------------------------------- | ----------------------------------------------------------------------------------- |
| `CMD_CLEAR`                                  | verwirft den gesammelten Stand, vor dem ersten nach dem Verbinden                    |
| `CMD_STATE:<feld>=<wert>⇥<feld>=<wert>`      | setzt Felder, unbekannte werden übergangen                                          |
| `CMD_ROWS:<platz>⇥<name>⇥<abstand>⇥<zeichen>` | setzt Zeilen 1–24, mehrere durch `0x1E` getrennt; Zeichen `o` = eigene, `f` = schnellste Runde |
| `CMD_COMMIT:<n>`                             | zeigt den Stand; `n` zählt die `CMD_STATE` und `CMD_ROWS` seit dem letzten          |

Antwortet das Display mit `MSG_COMMIT:RESEND`, ging ein Paket verloren: `CMD_CLEAR` und den ganzen Stand schicken. Sonst kommt `MSG_COMMIT:OK`.

| Feld                    | Wert                                                                |
| ----------------------- | ------------------------------------------------------------------- |
| `phase`                 | `idle`, `lobby`, `start`, `race`, `ended`, `training`               |
| `rows`                  | Anzahl der Zeilen                                                   |
| `round`, `rounds`       | Runde und Rundenzahl                                                |
| `left`, `clock`         | Restzeit in ms, `run` oder `hold`; das Display zählt selbst weiter  |
| `wait`                  | Vorlauf vor der Ampel in ms, `0` = keiner; das Display zählt selbst herunter |
| `flag`                  | `none`, `yellow`, `red`                                             |
| `false`                 | `1` = Frühstart                                                     |
| `lamps`                 | `4` = Ampel des CHOST: Rot, Rot, Gelb, Grün, jede bleibt an; sonst fünf Lampen in einer Farbe |
| `track`                 | Name der Strecke                                                    |
| `best`, `bestTrack`     | eigene Bestzeit für den Leerlauf und ihre Strecke                   |
| `lap`, `time`, `note`   | `training`: Rundennummer, Zeit, Zeile darunter                      |
| `top`                   | `training`: `1` = Bestzeit, grüner Grund                            |
| `place`                 | `training`: eigener Platz, erscheint 2 s nach jeder neuen `lap`; `0` = keiner, die Runde bleibt stehen |
| `placeTrend`            | `up` oder `down`: Plätze gewonnen oder verloren, grünes oder rotes Dreieck; leer = keins |
| `placeFinal`            | `1` = im Ziel                                                       |

`training` gilt auch für ein Rennen, das man allein fährt.

Reißt die Verbindung ab, bleibt der letzte Stand stehen und unten rechts erscheint ein rotes Bluetooth-Symbol, nach zehn Minuten folgt der Leerlauf.

### Gerät

| Kommando                         | Wirkung                                                                    |
| -------------------------------- | -------------------------------------------------------------------------- |
| `CMD_COUNTDOWN_SET:<pattern>`    | Lampen wie bei der Startampel, z. B. `1111100`                             |
| `CMD_SET_IDLE`                   | Lampen aus                                                                 |
| `CMD_SET_ROTATION:<0–3>`         | quer, hochkant, quer gedreht, hochkant gedreht                             |
| `CMD_SET_BRIGHTNESS:<10–100>`    | Helligkeit in Prozent                                                      |
| `CMD_SET_BEST:<0\|1>`            | Bestzeit im Leerlauf zeigen; ohne sie steht das Bild in der Mitte          |
| `CMD_SET_INTERVAL:<3–300>`      | Sekunden bis zum nächsten Bild im Leerlauf                                 |
| `CMD_GET_CONFIG`                 | WLAN, Version, Protokoll, Bluetooth-Adresse, Ausrichtung, Helligkeit, Bestzeit abfragen |
| `CMD_SET_WIFI:<ssid>,<password>` | WLAN setzen                                                                |
| `CMD_SAVE_SETTINGS`              | Einstellungen speichern                                                    |
| `CMD_DEMO`                       | alle Bildschirme einmal zeigen                                             |
| `CMD_REBOOT`                     | neu starten                                                                |

## Entwickeln

```bash
./build.sh   # Firmware nach dist/, braucht arduino-cli
./test.sh    # Protokoll prüfen und alle Bildschirme nach build/screens.png zeichnen (Auswahl für diese Seite: docs/screens.png), ohne Board, braucht SDL2 und uv
uv run --no-project --with bleak tools/ble.py   # Rennen per Bluetooth zeigen und messen
node firmware/preview.mjs   # Geräteseite ohne Gerät, http://127.0.0.1:4752/?state=wifi
```

Per USB aufspielen:

```bash
esptool --chip esp32 --baud 115200 write-flash 0x0 dist/race-display-setup.bin
```

| Datei                                                    | Aufgabe                                                                |
| -------------------------------------------------------- | ---------------------------------------------------------------------- |
| `src/race.*`                                             | Stand des Rennens und Protokoll                                        |
| `src/screens.*`                                          | Bildschirme                                                            |
| `src/display.*`, `src/pictures.*`, `src/image.*`         | Displaychip, Zeichnen in Streifen, Bilder der SD-Karte                 |
| `src/touch.*`                                            | Tippen auf den Bildschirm                                              |
| `src/bluetooth.*`, `src/network.*`, `src/web.*`, `src/update.*` | Verbindungen, Geräteseite, signierte Updates mit Rückfall        |
| `src/fonts.h`, `src/logo.h`, `sdcard/`                   | erzeugt von `tools/assets.py`                                          |

`partitions.csv`, die Dateinamen im Release und der Signierschlüssel sind nach dem ersten Release endgültig. Der Schlüssel liegt nur unter `~/.config/racing-club-race-display/signing-key.pem`. **Geht er verloren, muss jedes Display für ein Update ans USB-Kabel.** Eine Kopie gehört in den Passwortmanager.

## Herkunft

Netzwerk, Geräteseite und Updates stammen aus der [Startampel](https://github.com/endorfin/racing-club-starting-light) und stehen wie dort unter der [MIT-Lizenz](LICENSE).
