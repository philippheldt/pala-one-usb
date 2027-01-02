# PALA One E-Reader — Custom-Firmware (Heltec Wireless Paper V1.2)

Angepasstes Build der PALA-One-Firmware für den **Heltec Wireless Paper (V1.2)** mit einem
sauberen, soliden **„PALA"-Screensaver** und einigen Verbesserungen gegenüber der Stock-Firmware.

## Dateien

| Datei | Zweck |
|-------|-------|
| `src/HeltecV1_2_Pala_One_2_0.ino` | Haupt-Firmware (Arduino-Sketch) |
| `boards/heltec_wireless_paper.json` | PlatformIO-Boarddefinition |
| `lib/heltec-eink-modules/` | E-Ink-Treiberbibliothek (notwendig zum Bauen) |
| `include/pala_one_sleep_black_icon_v4.h` | Optionales Schlafbild-Bitmap (standardmäßig *nicht* verwendet) |
| `platformio.ini` | PlatformIO-Konfiguration |
| `partitions.csv` | Partitionstabelle |

## Screensaver

Der Standardschlafbildschirm zeigt den **„PALA"-Schriftzug in großen, klaren Buchstaben**
(logisoso 58, zentriert) und darunter den **Akku-Stand** als Balken mit Prozentanzeige.

Unterschreitet der Akku **10 %**, erscheint stattdessen ein **Warn-Dreieck mit „Please charge!"**.

Optional kannst du ein eigenes, vollflächiges Bild (`/sleep.bin`, 250×122, XBM, 3904 Bytes)
hochladen — existiert es, wird es statt des Schriftzugs angezeigt.

## Änderungen gegenüber der Stock-Firmware

- **Akku-Prozent in der Statusleiste** (6x10-Font) neben dem Akku-Symbol.
- **Akku-Anzeige im Screensaver** mit Prozent und „Please charge!"-Warnung unter 10 %.
- **Eigenes Screensaver-Bild** über `/sleep.bin` (statt festem Standard-Logo).
- **Automatische Kapitelerkennung und -navigation** (siehe unten).
- **Bibliothek**:
  - 12×12-Buch-Icon in der Buchliste.
  - Virtueller **„Books"-Ordner**, der alle `.epub`/`.txt`/`.bin`-Bücher bündelt.
  - Lange Titel **laufen (Marquee)**, damit sie komplett lesbar sind.
- **Upload über USB (seriell)**: Bücher werden direkt über die USB-Serial-Verbindung übertragen;
  das Gerät wartet **nicht** auf einen Bestätigungsbutton. Fehler beim Upload erscheinen nur im PC-Terminal.
- **Upload auch über WiFi (Web-App)**: Der Reader stellt eine Webseite auf seinem AP bereit;
  dort lässt sich per Drag & Drop ein Buch (oder ein Schlafbild) hochladen.
- **Englische Gerätetexte** (einheitlich).
- **Schnellerer Boot** (CPU 240 MHz, wird im Idle gedrosselt).
- **Seriell auf 115200 Baud** (passend zum Upload-Tool).
- Deep Sleep bleibt aktiv.

## Bücher per USB/Serial hochladen

Das PC-Tool `pala_upload.py` (dieses Paket → `tools/`) spricht über die USB-Serialschnittstelle
mit dem Reader, erkennt den Port automatisch und weckt das Gerät aus dem Deep-Sleep auf.

```bash
# Buch hochladen (EPUB wird automatisch in Text umgewandelt)
python pala_upload.py book.epub
python pala_upload.py book.txt

# Bücher auflisten (nummeriert)
python pala_upload.py list

# Buch löschen (per Nummer aus "list" oder per Name/Teilname)
python pala_upload.py del 3
python pala_upload.py del "mybook.txt"

# Firmware-Version, Akku, Sleep-Timeout, Bücherzahl anzeigen
python pala_upload.py info
```

Es gibt **keine Bestätigungsabfrage** am Gerät; der Fortschritt läuft im CLI-Tool.
Benötigt Python 3 (ggf. `~/platformio/penv/bin/python pala_upload.py …`).

## Automatische Kapitel

Beim Öffnen scannt der Reader jedes Buch nach Kapitelüberschriften und legt das Ergebnis
als Cache ab — beim nächsten Öffnen ist die Navigation sofort da.

**Erkennung:** Eine Zeile gilt als Kapitelüberschrift, wenn sie kurz ist (≤ 60 Zeichen) und:

- eine reine **Zahl** ist, z. B. `12` oder `12:` (angezeigt als „Kapitel 12")
- eine **römische Zahl**, z. B. `III` oder `IV.`
- ein Präfix hat: `Kapitel`, `Chapter`, `Teil`, `Part`, `Abschnitt`, `Akt`, `Stück`, `Prolog`, `Epilog`, `Einleitung`, `Vorspiel`/`Proem`
- aus **Trennzeichen** besteht: `***`, `---`, `===`, `___` oder `~~~` (≥ 3 Zeichen)
- eine kurze **GROSSGESCHRIEBENE** Zeile ist (z. B. `THE HUNT BEGINS`)

Die erste Zeile der Datei (meist Titel/Autor) wird nie als Kapitel gewertet.
Hat ein Buch keine erkannten Überschriften, zeigt die Kapitelansicht „No chapters".

> Hinweis: Die Kapitelliste ist aus dem Lesemodus derzeit **nicht erreichbar** (Triple-Klick öffnet jetzt die Bücherliste, siehe *Bedienung*). Erkennung und Cache laufen weiterhin.

**Nutzung der Kapitelliste** (wenn geöffnet):

- **kurzer Klick** – nächstes Kapitel
- **Doppelklick** – vorheriges Kapitel
- **langer Klick** – zum markierten Kapitel springen

## Bedienung

Auf dem Display stehen Punkte für Klicks und ein Balken fürs Halten: ● = 1x, ●● = 2x, ●●● = 3x, ▬ = lang drücken.

| Wo | Kurzer Klick | Doppelklick | Langer Klick | Triple-Klick |
|---|---|---|---|---|
| Lesemodus | nächste Seite | vorherige Seite | Seite als Zitat speichern (Zeichen ❞ unten) | → Bücherliste (aktuelles Buch markiert) |
| Lesemodus, 4 Klicks | Leseplanet ansehen (siehe unten) | | | |
| Bücherliste | nächster Eintrag | Buch öffnen | Buch löschen (mit Rückfrage) | → Startseite |
| Startseite | nächster Eintrag | Eintrag öffnen | – | – |
| Apps | nächster Eintrag | App öffnen | – | → Startseite |
| Bibelleseplan | nächster Eintrag | Tag lesen | im Monat: eine Woche weiter | zurück |
| Leseplanet | nächste Seite / drehen | näher ansehen / zurück | Lockscreen: Planet/Standard | → Apps |
| Pig: im Spiel | würfeln | Topf sichern | neues Spiel (mit Rückfrage) | Spiel bleibt erhalten → Apps |
| Rückfrage-Dialog | Option wechseln | markierte Option wählen | abbrechen | abbrechen |

Eine gespeicherte Seite erkennst du am Anführungszeichen links neben dem Fortschrittsbalken. Es bleibt auch nach dem Sync dort und wandert bei anderer Schriftgröße mit der Textstelle mit.

Wer über die letzte Seite hinaus weiterblättert, wird gefragt, ob das fertig gelesene Buch gelöscht werden soll („Behalten“ ist vorausgewählt). Ohne Eingabe bricht der Dialog nach 30 s ab. Löschanfragen vom PC (`pala_upload.py del`, Sync) werden ohne Rückfrage sofort ausgeführt.

### Bibelleseplan

Eine Textdatei mit dem Namen `Bibelleseplan <Jahr>.txt`, z. B. `Bibelleseplan 2027.txt`, steht in der Bücherliste immer ganz oben und hat ein eigenes Symbol. Ist der heutige Tag noch nicht gelesen, steht rechts „offen“ (ab dem ersten Öffnen). Jeder Tag beginnt mit seinem Datum in einer eigenen Zeile, darunter die Bibelstelle und der Text:

```
Donnerstag, 14. Januar
Psalm 23

1 Der HERR ist mein Hirte ...
```

- **Öffnen** zeigt den heutigen Tag und darunter die offenen Tage der letzten Woche. „Alle Tage“ führt über die Monate zu jedem anderen Tag; dort springt **Halten** eine Woche weiter.
- **Abhaken:** Nach der letzten Seite eines Tages erscheint ein Kästchen, ein Klick hakt ihn ab. Dreifachklick führt beim Lesen zurück zur Liste.
- **Bauplatz:** Der Plan hat einen eigenen Bauplatz, der mit den abgehakten Tagen wächst. Jeder siebte abgehakte Tag bringt ein Fundstück.
- **Verfall:** Ab 1, 3 und 7 vergessenen Tagen wird das Gebäude baufälliger. Jeder abgehakte Tag repariert einen vergessenen, egal welcher; mehr als 7 sind nie nötig. Es zählen nur Tage ab dem ersten Öffnen. Die Regeln für Bücher gelten hier nicht.
- **Datum:** Es kommt bei jedem Sync vom Mac (`PALA:DATE`), danach zählt der Pala selbst weiter. War der Akku leer oder wurde die Firmware neu aufgespielt, steht statt „Heute“ der Tag nach dem zuletzt abgehakten, und bis zum nächsten Sync verfällt nichts.

### Leseplanet

Startseite → **Apps** → **Leseplanet**. Motive und Idee stammen aus [feedbackplanet](https://github.com/philippheldt/feedbackplanet). **Jedes Buch ist ein Bauplatz** auf deinem Planeten, und sechs Bücher füllen eine Welt.

- **Neues Buch:** Nach etwa fünf Seiten schlägt der Pala drei von 60 Gebäuden und Sehenswürdigkeiten vor. Gebäude, die du noch nicht hast, kommen zuerst.
- **Wachsen:** Der Bauplatz wächst mit dem Fortschritt im Buch, in neun Schritten: fünf Baustufen, drei Bäume und ein Busch. Ist eine Pflanze dran, kannst du sie aus drei Vorschlägen aussuchen.
- **Lesen wird nie unterbrochen:** Neues steht nur für eine Seite als kurze Zeile anstelle des Fortschrittsbalkens. Danach erinnert ein winziges Haus neben dem Balken daran. **Vier schnelle Klicks** zeigen alles Neue, wann immer du magst; gibt es nichts Neues, zeigen sie den Bauplatz. Schaust du nie nach, wächst der Planet trotzdem: Was beim nächsten Schritt noch offen ist, bekommt den ersten Vorschlag. Nur nach der letzten Seite eines Buchs erscheint der Planet von selbst.
- **Neue Welten:** Mit dem siebten Buch öffnet sich die nächste Welt, und du wählst, welche: Grüne Welt, Winter-, Wüsten-, Meeres-, Mond- oder Nachtwelt. Nach jedem beendeten Buch siehst du den ganzen Planeten.
- **Fundstücke:** Alle 80 bis 120 Seiten taucht eine Überraschung auf, von der Katze bis zum Storch. Es gibt 24 (12 häufige, 8 seltene, 4 ganz seltene), gesammelt in einem Album; bis zu drei bleiben auf dem Bauplatz des Buchs stehen.
- **Tagesziel:** Die ersten 10 Seiten am Tag verlängern deine Serie. Jeder siebte Tag in Folge bringt ein Extra-Fundstück, mindestens ein seltenes. Der Pala hat keinen Kalender: Ein neuer Tag beginnt 18 Stunden nach dem ersten Lesen des letzten, nach 48 Stunden beginnt die Serie von vorn.
- **Tasten bei der Auswahl:** kurzer Klick = weiter, Doppelklick = nehmen, Dreifachklick = später (in der App, bis zum nächsten Schritt). **Halten** auf einem Bauplatz beim Lesen schließt den Text dauerhaft aus (löschen und neu hochladen setzt das zurück).
- **Verfall:** Liest du 3, 6 oder 10 Tage gar nichts, verfallen nicht fertige Gebäude Schritt für Schritt. 8 gelesene Seiten in irgendeinem Buch renovieren alle Gebäude um eine Stufe; bis ein Gebäude heil ist, wächst es nicht weiter. Mehrere Bücher parallel sind kein Problem: Solange du in einem davon liest, verfällt keines. Fertige Gebäude verfallen nie. Der Lockscreen wacht kurz auf, um jede neue Stufe zu zeigen. Nach leerem Akku beginnt die Zählung der Tage von vorn.
- **Artikel zählen nicht:** Texte unter 60.000 Zeichen bekommen keinen Bauplatz und zählen nicht als beendetes Buch (`PLANET_MIN_BOOK_BYTES`).
- **In der App:** Kurzer Klick führt durch deine Welten, das Album und die Zahlen (Fortschritt, Lesezeit, geschätzte Restzeit, Gesamtwerte). Doppelklick auf eine Welt zeigt ihre Bauplätze aus der Nähe (kurzer Klick dreht, Doppelklick zurück), Halten wechselt zwischen Planet und Standard-Lockscreen.
- **Lockscreen:** Der Planet ist von Anfang an der Lockscreen. Wer das nicht möchte, holt mit Halten in der App den Standard zurück (eigenes `/sleep.bin` oder das Logo). Er zeigt den Bauplatz des zuletzt gelesenen Buchs, den Titel und einen feinen Fortschrittsbalken (dazu einen Hinweis bei Akku unter 10 %). Ein eigenes Sperrbild erscheint nur, wenn der Planet ausgeschaltet ist.
- Der Himmel füllt sich mit allem, was du baust, mit einem Stern pro beendetem Buch der Welt. Fertige Gebäude bleiben, auch wenn ihr Buch gelöscht wird; mit einem angefangenen Buch verschwindet auch sein Bauplatz, und der Platz wird frei. Platz ist für 100 Bücher; nur ein Factory Reset löscht die Planeten.
- Lesezeit: Eine Seite zählt, wenn nach mindestens 3 s weitergeblättert wird; pro Seite zählen höchstens 5 Min. Die Restzeit beruht auf deinem eigenen Tempo in diesem Buch und erscheint nach 3 Min. Lesezeit.
- Die Motive in `include/pala_planet_assets.h` erzeugt `tools/planet_assets.py` aus dem verknüpften Repository `tools/feedbackplanet` (vorher `git submodule update --init`). Die 20 zusätzlichen Sehenswürdigkeiten zeichnet `tools/planet_landmarks.py`, 20 weitere Gebäude und die Fundstücke `tools/planet_fantasy.py` (für beides `planet_landmarks.py` starten). Gespeicherte Planeten merken sich Gebäude und Fundstücke nach Position, neue also nur anhängen; die Bilder in `tools/planet_landmarks/` passen auch in feedbackplanet selbst.

### Pig

Startseite → **Apps** → **Pig**. Würfelspiel für 2–4 Personen zum Herumreichen oder allein gegen den Pala. Man würfelt, so oft man will, sammelt Punkte im Topf und sichert sie dann. Eine 1 leert den Topf und beendet den Zug; wer zuerst 100 hat, gewinnt. Oben steht immer, wer dran ist – einfach weitergeben. Ein laufendes Spiel bleibt beim Verlassen der App und im Deep Sleep erhalten.

## Bauen & Flashen

```bash
cd "HeltecV1_2_Pala_One_Screensaver_Solid"
pio run -t upload
```

- Boarddefinition liegt lokal in `boards/` → kein Custom-Board-Install nötig.
- `upload_port`/`monitor_port` stehen auf `/dev/ttyUSB0`; ggf. in `platformio.ini` anpassen.

## Hinweise

- Der `.pio`-Ordner ist Build-Ausgabe und kann gelöscht werden (wird neu erzeugt).
- `include/pala_one_sleep_black_icon_v4.h` ist nur Referenzmaterial — standardmäßig wird der
  textbasierte Schriftzug verwendet.